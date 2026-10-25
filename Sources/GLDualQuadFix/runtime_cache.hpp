// Bounded runtime adaptation of the same Apple image implementation to a cache layout.
// Pure parser/state: caller supplies only pages that passed native signature validation.
#pragma once
#include <stdint.h>
#include <string.h>
#include "runtime_cache_data.hpp"
#include "submit_data.hpp"
namespace RuntimeCache {
using U64=uint64_t;
constexpr U64 UserLimit=0x800000000000ULL,FileLimit=0x10000000000ULL;
constexpr unsigned SlotCount=16;
inline uint32_t word(const unsigned char* p){uint32_t n;memcpy(&n,p,4);return n;}
inline U64 wide(const unsigned char* p){U64 n;memcpy(&n,p,8);return n;}
inline bool range(U64 start,U64 length,U64 limit){return start<limit && length<=limit-start;}
inline bool cachePath(const char* path){
    if(!path || strncmp(path,"/System/",8)!=0)return false;
    const char* name=nullptr;unsigned length=0;
    for(;length<1024 && path[length];++length){if(path[length]=='/')name=path+length+1;}
    if(length==1024 || !name)return false;
    constexpr char parent[]="/System/Library/dyld/";
    if(static_cast<unsigned>(name-path)<sizeof(parent)-1 || memcmp(name-(sizeof(parent)-1),parent,sizeof(parent)-1)!=0)return false;
    constexpr char prefix[]="dyld_shared_cache_x86_64h";
    if(strncmp(name,prefix,sizeof(prefix)-1)!=0)return false;
    const auto* suffix=name+sizeof(prefix)-1;
    if(!*suffix)return true;
    if(*suffix++!='.')return false;
    unsigned digits=0;while(*suffix>='0' && *suffix<='9'){++digits;++suffix;}
    return digits>=1 && digits<=3 && (!*suffix || strcmp(suffix,".data")==0);
}
inline bool headerMatches(unsigned group,U64 fileOffset,const void* page){
    if(group>=RuntimeCacheData::ImageCount || !page || (fileOffset&4095) || fileOffset>=FileLimit)return false;
    const auto& p=RuntimeCacheData::Images[group];const auto* data=static_cast<const unsigned char*>(page);
    const auto count=p.headerSize<4096?p.headerSize:4096;
    for(unsigned i=0;i<count;++i)if(!p.mask[i] && data[i]!=p.header[i])return false;
    U64 textVM=0,vmDelta=0;bool textSeen=false;
    for(unsigned i=0;i<p.segmentCount;++i)if(p.segments[i].text){
        const auto off=p.segments[i].offset;textVM=wide(data+off+24);vmDelta=textVM-wide(p.header+off+24);}
    for(unsigned i=0;i<p.segmentCount;++i){
        const auto rule=p.segments[i];const auto* actual=data+rule.offset;const auto* ref=p.header+rule.offset;
        const U64 vm=wide(actual+24),size=wide(actual+32),file=wide(actual+40),fileSize=wide(actual+48);
        if(!range(vm,size,UserLimit) || !range(file,fileSize,FileLimit) || fileSize>size)return false;
        if(vm-wide(ref+24)!=vmDelta)return false;
        if(rule.text){
            if(textSeen || file!=fileOffset || (vm&4095) || size>8*1024*1024 || size<4096)return false;
            textSeen=true;textVM=vm;
        }
        // Segment extents remain canonical except shared LINKEDIT, which is rebuilt per cache.
        if(!rule.link && (size!=wide(ref+32) || fileSize!=wide(ref+48)))return false;
        for(unsigned j=0;j<i;++j){const auto* other=data+p.segments[j].offset;
            const U64 otherVM=wide(other+24),otherSize=wide(other+32);
            if(vm<otherVM+otherSize && otherVM<vm+size)return false;}
    }
    if(!textSeen || !textVM)return false;
    for(unsigned i=0;i<p.sectionCount;++i){
        const auto rule=p.sections[i];const auto* actual=data+rule.offset;const auto* ref=p.header+rule.offset;
        const auto* segment=data+rule.segment;const auto* refSegment=p.header+rule.segment;
        const U64 relative=wide(ref+32)-wide(refSegment+24),size=wide(actual+40),vm=wide(segment+24),extent=wide(segment+32);
        if(relative>extent || size>extent-relative || wide(actual+32)!=vm+relative)return false;
        const auto refOffset=word(ref+48),actualOffset=word(actual+48);
        if(refOffset){
            const U64 refFile=wide(refSegment+40),file=wide(segment+40),fileSize=wide(segment+48);
            if(refOffset<refFile)return false;
            const U64 delta=refOffset-refFile;
            if(delta>fileSize || size>fileSize-delta || file+delta>0xffffffffULL || actualOffset!=file+delta)return false;
        }else if(actualOffset)return false;
    }
    return true;
}
inline bool pageMatches(unsigned group,const GlobalPageData::Entry& e,const void* page){
    if(!page || group>=RuntimeCacheData::ImageCount)return false;
    const auto& p=RuntimeCacheData::Images[group];
    if(e.sharedOffset<p.sharedOffset)return false;
    const U64 delta=e.sharedOffset-p.sharedOffset;const auto* data=static_cast<const unsigned char*>(page);
    for(unsigned i=0;i<4096;++i){
        const U64 at=delta+i;
        if(at<p.headerSize && p.mask[at])continue;
        if(data[i]!=e.original[i])return false;
    }
    return true;
}
// Write only payload bytes; relocated native Mach-O metadata is always preserved.
template<typename Copy>inline void replaceChanges(const GlobalPageData::Entry& e,void* page,Copy copy){
    auto* target=static_cast<unsigned char*>(page);
    for(unsigned i=0;i<4096;){if(e.original[i]==e.patched[i]){++i;continue;}
        const auto begin=i;while(i<4096 && e.original[i]!=e.patched[i])++i;
        copy(target+begin,e.patched+begin,i-begin);}
}
struct ImageState {U64 headerOffset{0};bool valid{false},ambiguous{false},guardReady{false};};
struct FileState {uintptr_t object{0};uint32_t generation{0};U64 age{0};ImageState images[RuntimeCacheData::ImageCount]{};};
struct Match {const GlobalPageData::Entry* entry{nullptr};unsigned group{0},index{0};U64 headerOffset{0};bool video{false};};
struct State {
    FileState slots[SlotCount]{};U64 age{0};
    FileState* find(uintptr_t object,uint32_t generation){
        if(!object || !generation)return nullptr;
        for(auto& f:slots)if(f.object==object && f.generation==generation)return &f;
        return nullptr;
    }
    FileState* create(uintptr_t object,uint32_t generation){
        if(auto* old=find(object,generation))return old;
        FileState* slot=nullptr;
        for(auto& f:slots)if(f.object==object || !f.object){slot=&f;break;}
        if(!slot){slot=&slots[0];for(auto& f:slots)if(f.age<slot->age)slot=&f;}
        *slot={};slot->object=object;slot->generation=generation;slot->age=++age;return slot;
    }
    // Return bitmask of newly recognized image profiles, for bounded runtime evidence.
    unsigned observe(uintptr_t object,uint32_t generation,const char* path,U64 offset,const void* page){
        if(!object || !generation || !cachePath(path) || !page)return 0;
        if(auto* f=find(object,generation))for(unsigned group=0;group<RuntimeCacheData::ImageCount;++group){
            auto& image=f->images[group];
            if(image.valid && image.headerOffset==offset && !headerMatches(group,offset,page)){image.ambiguous=true;image.guardReady=false;}
        }
        if(word(static_cast<const unsigned char*>(page))!=0xfeedfacf)return 0;
        unsigned seen=0;
        for(unsigned group=0;group<RuntimeCacheData::ImageCount;++group){
            if(!headerMatches(group,offset,page))continue;
            auto* f=create(object,generation);auto& image=f->images[group];f->age=++age;
            if(image.valid && image.headerOffset!=offset){image.ambiguous=true;image.guardReady=false;continue;}
            if(!image.valid){image.headerOffset=offset;image.valid=true;seen|=1U<<group;}
        }
        return seen;
    }
    void rejectHeader(uintptr_t object,uint32_t generation,U64 offset){
        if(auto* f=find(object,generation))for(auto& image:f->images)if(image.valid && image.headerOffset==offset){image.ambiguous=true;image.guardReady=false;}
    }
    static bool offsetFor(const ImageState& image,unsigned group,const GlobalPageData::Entry& e,U64& offset){
        if(!image.valid || image.ambiguous || e.sharedOffset<RuntimeCacheData::Images[group].sharedOffset)return false;
        const U64 delta=e.sharedOffset-RuntimeCacheData::Images[group].sharedOffset;
        if(delta>=FileLimit-image.headerOffset)return false;
        offset=image.headerOffset+delta;return offset<FileLimit;
    }
    bool candidate(uintptr_t object,uint32_t generation,U64 offset,bool metal,bool video){
        auto* f=find(object,generation);if(!f)return false;
        if(metal)for(const auto& e:GlobalPageData::Entries)if(e.metal){U64 expected;if(offsetFor(f->images[0],0,e,expected) && offset==expected)return true;}
        if(video)for(const auto& e:VCNPageData::Entries){U64 expected;if(offsetFor(f->images[1],1,e,expected) && offset==expected)return true;}
        return false;
    }
    Match match(uintptr_t object,uint32_t generation,const char* path,U64 offset,const void* page,bool metal,bool video){
        auto* f=find(object,generation);if(!f || !cachePath(path))return {};
        for(unsigned group=0;group<RuntimeCacheData::ImageCount;++group){
            if(group==0?!metal:!video)continue;
            auto& image=f->images[group];const auto* entries=group?VCNPageData::Entries:GlobalPageData::Entries;
            const auto count=group?VCNPageData::Count:GlobalPageData::Count;
            for(unsigned i=0;i<count;++i){const auto& e=entries[i];if(!e.metal || (!group && i==SubmitData::ProfileIndex))continue;
                U64 expected;if(!offsetFor(image,group,e,expected) || offset!=expected || !pageMatches(group,e,page))continue;
                if(e.sharedOffset==RuntimeCacheData::Images[group].sharedOffset && !headerMatches(group,offset,page))continue;
                if(!group && i==SubmitData::MethodIndex && !image.guardReady)continue;
                return {&e,group,i,image.headerOffset,group!=0};
            }
        }
        return {};
    }
    void wrote(uintptr_t object,uint32_t generation,const Match& match){
        if(match.group || match.index!=SubmitData::GuardIndex)return;
        auto* f=find(object,generation);if(!f)return;auto& image=f->images[0];
        if(image.valid && !image.ambiguous && image.headerOffset==match.headerOffset)image.guardReady=true;
    }
};
}
