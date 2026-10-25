// Verify only this process's mappings and branch chain. No GPU command submission.
#include <mach/mach.h>
#include <mach/mach_vm.h>
#include <mach-o/dyld_images.h>
#include <array>
#include <cstdio>
#include "runtime_cache.hpp"
#include "user_cache_view.hpp"
static int reader(uint64_t address,void* out,size_t size){mach_vm_size_t copied=0;return mach_vm_read_overwrite(mach_task_self(),address,size,reinterpret_cast<mach_vm_address_t>(out),&copied)==KERN_SUCCESS && copied==size?0:1;}
static bool state(unsigned group,const GlobalPageData::Entry& e,const unsigned char* bytes,bool patched){
    const auto& p=RuntimeCacheData::Images[group];const auto delta=e.sharedOffset-p.sharedOffset;
    for(unsigned i=0;i<4096;++i){auto at=delta+i;if(at<p.headerSize && p.mask[at])continue;if(bytes[i]!=(patched?e.patched[i]:e.original[i]))return false;}return true;
}
static bool rx(uint64_t target){mach_vm_address_t address=target;mach_vm_size_t size=0;natural_t depth=0;
    for(unsigned tries=0;tries<8;++tries){vm_region_submap_short_info_data_64_t region{};mach_msg_type_number_t n=VM_REGION_SUBMAP_SHORT_INFO_COUNT_64;
        if(mach_vm_region_recurse(mach_task_self(),&address,&size,&depth,reinterpret_cast<vm_region_recurse_info_t>(&region),&n)!=KERN_SUCCESS)return false;
        if(region.is_submap){++depth;address=target;continue;}
        return address<=target && target-address<size && region.protection==5 && region.max_protection==5;
    }return false;
}
int main(){
    task_dyld_info_data_t task{};mach_msg_type_number_t count=TASK_DYLD_INFO_COUNT;
    if(task_info(mach_task_self(),TASK_DYLD_INFO,reinterpret_cast<task_info_t>(&task),&count)!=KERN_SUCCESS)return 3;
    const auto* info=reinterpret_cast<const dyld_all_image_infos*>(task.all_image_info_addr);
    if(!info || info->version<15 || !info->sharedCacheBaseAddress)return 4;
    const char* paths[]={"/System/Library/Extensions/AMDRadeonX5000MTLDriver.bundle/Contents/MacOS/AMDRadeonX5000MTLDriver","/System/Library/Extensions/AMDRadeonVADriver2.bundle/Contents/MacOS/AMDRadeonVADriver2"};
    bool all=true;uint64_t metalAddress=0;
    for(unsigned group=0;group<2;++group){
        UserSharedCache::Input input{reader,{}};UserSharedCache::Image image;
        if(!UserSharedCache::imageForCache(input,info->sharedCacheBaseAddress,image,paths[group],strlen(paths[group])+1)){puts("UNKNOWN: image metadata or path rejected");return 11;}
        std::array<unsigned char,4096> header{};if(reader(image.address,header.data(),4096))return 5;
        uint64_t fileOffset=0;const auto& profile=RuntimeCacheData::Images[group];
        for(unsigned i=0;i<profile.segmentCount;++i)if(profile.segments[i].text)fileOffset=RuntimeCache::wide(header.data()+profile.segments[i].offset+40);
        if(!RuntimeCache::headerMatches(group,fileOffset,header.data())){puts("UNKNOWN: canonical image identity/ABI rejected");return 11;}
        printf("Image %u: IDENTITY_AND_LAYOUT_MATCHED headerFileOffset=0x%llx\n",group,(unsigned long long)fileOffset);
        if(!group)metalAddress=image.address;
        const auto* entries=group?VCNPageData::Entries:GlobalPageData::Entries;const auto n=group?VCNPageData::Count:GlobalPageData::Count;
        for(unsigned i=0;i<n;++i){const auto& e=entries[i];if(!e.metal)continue;
            const auto address=image.address+e.sharedOffset-profile.sharedOffset;std::array<unsigned char,4096> bytes{};
            if(reader(address,bytes.data(),bytes.size()))return 5;
            const bool patched=state(group,e,bytes.data(),true),native=state(group,e,bytes.data(),false);
            printf("Image %u page %u: %s\n",group,i,(!group && i==SubmitData::ProfileIndex && patched)?"PROFILE_MATCHED":patched?"PATCHED":native?"NATIVE":"UNKNOWN");
            if(patched && memcmp(e.original,e.patched,4096)!=0 && !rx(address)){puts("UNKNOWN: code page permissions differ from RX");return 12;}
            all&=patched;
        }
    }
    const auto method=metalAddress+SubmitData::MethodRVA-RuntimeCacheData::Images[0].sharedOffset;
    const auto guard=metalAddress+SubmitData::GuardRVA-RuntimeCacheData::Images[0].sharedOffset;
    unsigned char first[5],last[5];if(reader(method,first,5) || reader(guard+SubmitData::PayloadSize-5,last,5))return 5;
    int32_t a,b;memcpy(&a,first+1,4);memcpy(&b,last+1,4);
    all&=first[0]==0xe9 && last[0]==0xe9 && method+5+a==guard && guard+SubmitData::PayloadSize+b==method+15;
    puts(all?"PATCHED_RUNTIME_LAYOUT: both images, all 16 cache pages, SubmitGuard branch chain and RX protections match.":"NATIVE_OR_UNKNOWN: do not treat runtime adaptation as active.");
    return all?0:10;
}
