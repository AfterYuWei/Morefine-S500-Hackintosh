// Read-only maintenance resolver. No GPU submissions, VM writes, or kernel entry points.
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach-o/dyld_images.h>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <stdexcept>
#include <vector>
#include "UserSurfaceSyncResolver.hpp"
#include "UserVideoDecodeResolver.hpp"
#include "XianSubmitResolver.hpp"
#include "global_page_data.hpp"
#include "vcn_page_data.hpp"
#include "submit_data.hpp"
#include "pre15_video.hpp"

using U64=uint64_t;
static U64 cacheBase=0,slide=0;
struct Overlay {U64 address;const unsigned char* original;};
static std::vector<Overlay> overlays;
static unsigned rawReads=0;
static U64 rawBytes=0;
static int rawRead(U64 address,void* output,size_t length) {
    if(address>=0x800000000000ULL || length>0x800000000000ULL-address || ++rawReads>300000 || length>256*1024*1024-rawBytes)return 1;
    rawBytes+=length;mach_vm_size_t copied=0;
    return mach_vm_read_overwrite(mach_task_self(),address,length,reinterpret_cast<mach_vm_address_t>(output),&copied)==KERN_SUCCESS && copied==length?0:1;
}
static int nativeRead(U64 address,void* output,size_t length) {
    if(rawRead(address,output,length))return 1;
    // A temporary comparison view only: normalize an exact, known whole-page payload.
    for(const auto& e:overlays) {
        const auto first=std::max(address,e.address),last=std::min(address+length,e.address+4096);
        if(first<last)memcpy(static_cast<unsigned char*>(output)+first-address,e.original+first-e.address,last-first);
    }
    return 0;
}
static void read(U64 address,void* output,size_t length) {if(nativeRead(address,output,length))throw std::runtime_error("read rejected or budget exhausted");}
static uint32_t u32(const unsigned char* p){uint32_t v;memcpy(&v,p,4);return v;}
static U64 u64(const unsigned char* p){U64 v;memcpy(&v,p,8);return v;}
static void hex(const unsigned char* p,size_t n){for(size_t i=0;i<n;++i)printf("%02x",p[i]);}
static void normalizeKnown(const GlobalPageData::Entry& e) {
    if(!e.metal)return;
    std::array<unsigned char,4096> bytes{};
    if(rawRead(cacheBase+e.sharedOffset,bytes.data(),bytes.size()))throw std::runtime_error("known page unreadable");
    if(memcmp(bytes.data(),e.original,4096)==0)return;
    if(memcmp(bytes.data(),e.patched,4096)!=0 && !(&e==&VCNPageData::Entries[4] && memcmp(bytes.data(),Pre15Video::PriorPage,4096)==0))throw std::runtime_error("known cache page has unknown bytes; no normalization");
    overlays.push_back({cacheBase+e.sharedOffset,e.original});
}
struct Page {std::array<unsigned char,4096> original{},patched{};std::array<bool,4096> touched{};};
static std::map<U64,Page> pages;
static Page& pageAt(U64 address) {
    const auto aligned=address&~U64(4095);
    auto [it,inserted]=pages.try_emplace(aligned);
    if(inserted){read(aligned,it->second.original.data(),4096);it->second.patched=it->second.original;}
    return it->second;
}
static void patch(U64 address,const unsigned char* original,const unsigned char* replacement,size_t size) {
    if(!size || size>65536 || address>=0x800000000000ULL-size)throw std::runtime_error("patch bounds");
    for(size_t i=0;i<size;++i){auto& p=pageAt(address+i);auto at=(address+i)&4095;
        if(p.original[at]!=original[i] || (p.touched[at] && p.patched[at]!=replacement[i]))throw std::runtime_error("patch preimage or overlap");
        p.touched[at]=true;p.patched[at]=replacement[i];}
}
static void jump(unsigned char* output,U64 source,U64 target) {
    if(!UserSharedCache::setRelative(output,1,source,target))throw std::runtime_error("rel32 exceeds range");
    output[0]=0xe9;
}
static bool overlap(U64 a,U64 n,U64 b,U64 m){return a<b+m && b<a+n;}
struct Cave {U64 address,image;unsigned functionStarts=0,dataRecords=0,symbols=0;};
static Cave caveFor(const UserSharedCache::Image& image,unsigned size) {
    unsigned char h[32];read(image.address,h,32);
    const auto commandSize=u32(h+20),commandCount=u32(h+16);
    if(!commandCount || commandCount>128 || commandSize>65536)throw std::runtime_error("Mach-O command budget");
    std::vector<unsigned char> commands(commandSize);read(image.address+32,commands.data(),commands.size());
    const U64 begin=image.address+32+commandSize,limit=image.text.address;
    const U64 aligned=(begin+255)&~U64(255);
    if(limit<aligned || limit-aligned<size || limit-begin>65536)throw std::runtime_error("no bounded text padding");
    std::vector<unsigned char> gap(limit-begin);read(begin,gap.data(),gap.size());
    if(std::any_of(gap.begin(),gap.end(),[](auto b){return b!=0;}))throw std::runtime_error("text padding is occupied");
    U64 link=0,linkOffset=0;bool executable=false;unsigned cursor=0;
    for(unsigned i=0;i<commandCount;++i){
        if(cursor>commandSize || commandSize-cursor<8)throw std::runtime_error("command truncated");
        const auto* c=commands.data()+cursor;const auto kind=u32(c),length=u32(c+4);
        if(length<8 || (length&7) || length>commandSize-cursor)throw std::runtime_error("command bounds");
        if(kind==0x19){
            if(length<72 || length!=72+80*U64(u32(c+64)))throw std::runtime_error("section table bounds");
            const U64 start=u64(c+24)+slide,extent=u64(c+32);
            if(!memcmp(c+8,"__TEXT\0",7) && start<=aligned && aligned-start<=extent && size<=extent-(aligned-start) && u32(c+60)==5)executable=true;
            if(!memcmp(c+8,"__LINKEDIT\0",11)){link=start;linkOffset=u64(c+40);}
            for(unsigned s=0;s<u32(c+64);++s){const auto* section=c+72+s*80;
                if(overlap(begin,limit-begin,u64(section+32)+slide,u64(section+40)))throw std::runtime_error("padding overlaps section");}
        }
        cursor+=length;
    }
    if(cursor!=commandSize || !link || !executable)throw std::runtime_error("cave segment rejected");
    Cave result{aligned,image.address};bool startsSeen=false,dataSeen=false,symbolsSeen=false;
    auto linkRead=[&](uint32_t offset,uint32_t length){
        if(length>16*1024*1024 || offset<linkOffset || !image.contains(link+offset-linkOffset,length))throw std::runtime_error("linkedit table bounds");
        std::vector<unsigned char> out(length);read(link+offset-linkOffset,out.data(),length);return out;
    };
    cursor=0;
    for(unsigned i=0;i<commandCount;++i){const auto* c=commands.data()+cursor;const auto kind=u32(c),length=u32(c+4);
        if(kind==0x26){
            if(length!=16 || startsSeen)throw std::runtime_error("function starts metadata");startsSeen=true;
            auto bytes=linkRead(u32(c+8),u32(c+12));U64 address=image.address,value=0;unsigned shift=0;bool terminated=false;
            for(auto b:bytes){if(shift>=64 || ((U64(b&127)<<shift)>>shift)!=(b&127))throw std::runtime_error("ULEB overflow");value|=U64(b&127)<<shift;
                if(b&128){shift+=7;continue;}if(!value){terminated=true;break;}
                if(value>0x800000000000ULL-address)throw std::runtime_error("function start overflow");address+=value;
                if(begin<=address && address<limit)throw std::runtime_error("function in padding");++result.functionStarts;value=0;shift=0;}
            if(!terminated || !result.functionStarts)throw std::runtime_error("function starts incomplete");
        }
        if(kind==0x29){
            if(length!=16 || dataSeen)throw std::runtime_error("data-in-code metadata");dataSeen=true;
            auto bytes=linkRead(u32(c+8),u32(c+12));if(bytes.size()%8)throw std::runtime_error("data-in-code record size");
            for(size_t j=0;j<bytes.size();j+=8){uint16_t n;memcpy(&n,bytes.data()+j+4,2);
                if(overlap(begin,limit-begin,image.address+u32(bytes.data()+j),n))throw std::runtime_error("data in padding");++result.dataRecords;}
        }
        if(kind==2){
            if(length!=24 || symbolsSeen || u32(c+12)>1000000)throw std::runtime_error("symbol metadata");symbolsSeen=true;
            auto bytes=linkRead(u32(c+8),u32(c+12)*16);
            for(size_t j=0;j<bytes.size();j+=16){if((bytes[j+4]&0xe)==0xe){auto address=u64(bytes.data()+j+8)+slide;
                if(begin<=address && address<limit)throw std::runtime_error("symbol in padding");}++result.symbols;}
        }
        cursor+=length;
    }
    if(!startsSeen || !dataSeen || !symbolsSeen)throw std::runtime_error("missing cave metadata proof");
    return result;
}
int main(){try {
    task_dyld_info_data_t task{};mach_msg_type_number_t count=TASK_DYLD_INFO_COUNT;
    if(task_info(mach_task_self(),TASK_DYLD_INFO,reinterpret_cast<task_info_t>(&task),&count)!=KERN_SUCCESS)return 3;
    const auto* info=reinterpret_cast<const dyld_all_image_infos*>(task.all_image_info_addr);
    if(!info || info->version<15 || !info->sharedCacheBaseAddress)return 4;cacheBase=info->sharedCacheBaseAddress;
    unsigned char header[456];read(cacheBase,header,sizeof(header));
    if(memcmp(header,"dyld_v1 x86_64h",16)!=0 || u64(header+224)>cacheBase)throw std::runtime_error("cache metadata");
    slide=cacheBase-u64(header+224);
    if(memcmp(info->sharedCacheUUID,UserSurfaceSyncData::CacheUUID,16)==0){
        for(const auto& e:GlobalPageData::Entries)normalizeKnown(e);
        for(const auto& e:VCNPageData::Entries)normalizeKnown(e);
    }
    auto surface=std::make_unique<UserSurfaceSyncResolver::Plan>();
    const auto* device=UserSurfaceSyncData::findDevice(0x15e7);
    if(!device || !UserSurfaceSyncResolver::resolve(nativeRead,cacheBase,*device,true,true,*surface,true))throw std::runtime_error("render/Scratch full-function or binding mismatch");
    for(const auto& e:surface->patches)patch(cacheBase+e.offset,e.original,e.patched,e.size);
    auto video=std::make_unique<UserVideoDecodeResolver::Plan>();
    if(!UserVideoDecodeResolver::resolve(nativeRead,cacheBase,UserVideoDecodeData::findDevice(0x15e7),*video))throw std::runtime_error("video full-function or binding mismatch");
    unsigned videoCount=0;
    for(unsigned i=0;i<std::size(video->patches);++i){
        if(i==0 || i==5)continue;const auto& e=video->patches[i];
        if(i==11){
            if(e.offset<49 || e.size!=37 || memcmp(e.original,Pre15Video::Original+49,37))throw std::runtime_error("Main10 encoder location differs from verified parameter block");
            std::array<unsigned char,138> native{};read(cacheBase+e.offset-49,native.data(),native.size());
            if(memcmp(native.data(),Pre15Video::Original,native.size()))throw std::runtime_error("Main10 complete encoder function mismatch");
            patch(cacheBase+e.offset-49,Pre15Video::Original,Pre15Video::Patched,native.size());
        }else patch(cacheBase+e.offset,e.original,e.patched,e.size);
        ++videoCount;
    }
    U64 methodOffset=0;uint32_t diagnostic=0;
    if(!XianSubmitResolver::resolve(nativeRead,cacheBase,methodOffset,&diagnostic))throw std::runtime_error("SubmitGuard full-function/ABI/reference mismatch");
    UserSharedCache::Input input{nativeRead,{}};UserSharedCache::Image image;
    if(!UserSharedCache::imageForCache(input,cacheBase,image,UserSurfaceSyncData::DriverPath,sizeof(UserSurfaceSyncData::DriverPath)))throw std::runtime_error("Metal image metadata");
    const auto cave=caveFor(image,SubmitData::PayloadSize);const U64 method=cacheBase+methodOffset;
    unsigned char prologue[15];read(method,prologue,15);
    if(memcmp(prologue,XianSubmitData::ResolverFunctions[0].original,15)!=0)throw std::runtime_error("submit prologue is not native");
    std::vector<unsigned char> payload(SubmitData::PayloadSize);
    // Read the proven guard payload from the compiled reference, not mutable target memory.
    memcpy(payload.data(),GlobalPageData::Entries[SubmitData::GuardIndex].patched+(SubmitData::GuardRVA&4095),payload.size());
    if(memcmp(payload.data()+payload.size()-20,prologue,15)!=0)throw std::runtime_error("guard prologue ABI mismatch");
    jump(payload.data()+payload.size()-5,cave.address+payload.size()-5,method+15);
    std::vector<unsigned char> zeros(payload.size());patch(cave.address,zeros.data(),payload.data(),payload.size());
    unsigned char entry[15];memset(entry,0x90,15);jump(entry,method,cave.address);patch(method,prologue,entry,15);
    pageAt(image.address); // Read-only native ABI proof; no altered bytes.
    bool exact=true;unsigned comparisons=0;
    for(const auto& [address,p]:pages){const GlobalPageData::Entry* found=nullptr;
        for(const auto& e:GlobalPageData::Entries)if(e.metal && cacheBase+e.sharedOffset==address)found=&e;
        for(const auto& e:VCNPageData::Entries)if(cacheBase+e.sharedOffset==address)found=&e;
        const bool same=found && !memcmp(p.original.data(),found->original,4096) && !memcmp(p.patched.data(),found->patched,4096);exact&=same;++comparisons;
    }
    exact&=comparisons==16;
    printf("{\"type\":\"summary\",\"passed\":true,\"cache_uuid\":\"");hex(info->sharedCacheUUID,16);
    printf("\",\"cache_base\":%llu,\"unslid_base\":%llu,\"slide\":%llu,\"metal_image_rva\":%llu,\"method_rva\":%llu,\"guard_rva\":%llu,\"page_count\":%zu,\"video_patch_count\":%u,\"surface_patch_count\":4,\"known_page_overlays\":%zu,\"function_start_records\":%u,\"data_in_code_records\":%u,\"symbol_records\":%u,\"raw_reads\":%u,\"raw_bytes\":%llu,\"identical_to_current_templates\":%s}\n",(unsigned long long)cacheBase,(unsigned long long)u64(header+224),(unsigned long long)slide,(unsigned long long)(image.address-cacheBase),(unsigned long long)methodOffset,(unsigned long long)(cave.address-cacheBase),pages.size(),videoCount,overlays.size(),cave.functionStarts,cave.dataRecords,cave.symbols,rawReads,(unsigned long long)rawBytes,exact?"true":"false");
    for(const auto& [address,p]:pages){printf("{\"type\":\"page\",\"shared_offset\":%llu,\"original\":\"",(unsigned long long)(address-cacheBase));hex(p.original.data(),4096);printf("\",\"patched\":\"");hex(p.patched.data(),4096);puts("\"}");}
    return 0;
}catch(const std::exception& e){fprintf(stderr,"REJECTED: %s\n",e.what());return 10;}}
