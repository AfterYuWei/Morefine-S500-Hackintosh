// Global GL + Metal repair: original signed-page validation, then exact-page edits.
// No application-name filter, cs_allow_invalid, private process-page writes or disk edits.
#include <Headers/kern_api.hpp>
#include <Headers/kern_util.hpp>
#include <Headers/kern_devinfo.hpp>
#include <Headers/plugin_start.hpp>
#include <IOKit/pci/IOPCIDevice.h>
#include <sys/vnode.h>
#include <IOKit/IOLocks.h>
#include <libkern/c++/OSNumber.h>
#include "submit_data.hpp"
#include "runtime_cache.hpp"
#include "trial_page_guard.hpp"


namespace {
using ValidatePage = void (*)(vnode_t,memory_object_t,memory_object_offset_t,const void*,int*,int*,int*);
mach_vm_address_t originalValidatePage{0};
UInt32 appliedPages[GlobalPageData::Count]{};
UInt32 appliedVideoPages[VCNPageData::Count]{};
bool metalEnabled{false};
bool vcnEnabled{false};
IOSimpleLock* submitLock{nullptr};
RuntimeCache::State runtimeState{};
OSNumber* proofNumber{nullptr};OSNumber* metalNumber{nullptr};OSNumber* videoNumber{nullptr};
UInt32 proofMask{0},metalMask{0},videoMask{0};
static const char* off="-glquadfixoff";
static const char* debug="-glquadfixdbg";
bool runtimeCandidate(vnode_t vnode,memory_object_offset_t offset){
    if(!submitLock || !vnode)return false;
    const auto generation=vnode_vid(vnode);
    IOSimpleLockLock(submitLock);
    const bool candidate=runtimeState.candidate(reinterpret_cast<uintptr_t>(vnode),generation,offset,metalEnabled,vcnEnabled);
    IOSimpleLockUnlock(submitLock);return candidate;
}
void observeRuntime(vnode_t vnode,memory_object_offset_t offset,const void* data){
    if(!submitLock || !vnode || !data)return;
    if(RuntimeCache::word(static_cast<const unsigned char*>(data))!=0xfeedfacf && !runtimeCandidate(vnode,offset))return;
    char path[1024]{};int length=sizeof(path);
    if(vn_getpath(vnode,path,&length)!=0 || length<=0 || length>static_cast<int>(sizeof(path)))return;
    path[sizeof(path)-1]='\0';const auto generation=vnode_vid(vnode);
    IOSimpleLockLock(submitLock);
    const auto seen=runtimeState.observe(reinterpret_cast<uintptr_t>(vnode),generation,path,offset,data);
    if(seen){proofMask|=seen;if(proofNumber)proofNumber->setValue(proofMask);}
    IOSimpleLockUnlock(submitLock);
    for(unsigned image=0;image<RuntimeCacheData::ImageCount;++image)if(seen&(1U<<image))
        SYSLOG("GLQuadFix","RuntimeCache-v1 image-proof=%u offset=0x%llX generation=%u",image,static_cast<unsigned long long>(offset),generation);
}
void applyPage(vnode_t vnode,memory_object_offset_t offset,const void* data){
    char path[1024]{};int length=sizeof(path);
    if(vn_getpath(vnode,path,&length)!=0 || length<=0 || length>static_cast<int>(sizeof(path)))return;
    path[sizeof(path)-1]='\0';const auto generation=vnode_vid(vnode);
    RuntimeCache::Match match{};
    if(submitLock){
        IOSimpleLockLock(submitLock);
        match=runtimeState.match(reinterpret_cast<uintptr_t>(vnode),generation,path,offset,data,metalEnabled,vcnEnabled);
        IOSimpleLockUnlock(submitLock);
    }
    bool video=match.video;const auto* entry=match.entry;
    if(!entry){
        // Independent GL stays exact. Allocation failure retains the old render/video baseline.
        entry=GlobalPageGuard::find(path,offset,data,false);
        if(!entry && !submitLock){
            entry=TrialPageGuard::find(path,offset,data,metalEnabled,vcnEnabled,video);
            if(entry && !video && entry->metal && static_cast<unsigned>(entry-GlobalPageData::Entries)>=SubmitData::MethodIndex)return;
        }
    }
    if(!entry)return;
    if(MachInfo::setKernelWriting(true,KernelPatcher::kernelWriteLock)!=KERN_SUCCESS){
        SYSLOG("GLQuadFix","global page write lock unavailable; native page retained");return;
    }
    bool wrote=false;
    const bool matches=match.entry?(RuntimeCache::pageMatches(match.group,*entry,data)
        && (entry->sharedOffset!=RuntimeCacheData::Images[match.group].sharedOffset || RuntimeCache::headerMatches(match.group,offset,data)))
        :memcmp(data,entry->original,GlobalPageData::PageSize)==0;
    if(matches){
        RuntimeCache::replaceChanges(*entry,const_cast<void*>(data),[](void* d,const void* s,size_t n){lilu_os_memcpy(d,s,n);});
        wrote=true;
    }
    const auto restored=MachInfo::setKernelWriting(false,KernelPatcher::kernelWriteLock);
    if(restored!=KERN_SUCCESS)SYSLOG("GLQuadFix","write protection restore returned 0x%X",restored);
    if(wrote && restored==KERN_SUCCESS && match.entry){
        IOSimpleLockLock(submitLock);
        runtimeState.wrote(reinterpret_cast<uintptr_t>(vnode),generation,match);
        if(match.group){videoMask|=1U<<match.index;if(videoNumber)videoNumber->setValue(videoMask);}
        else{metalMask|=1U<<match.index;if(metalNumber)metalNumber->setValue(metalMask);}
        IOSimpleLockUnlock(submitLock);
    }
    if(wrote){
        const auto index=static_cast<unsigned>(entry-(video?VCNPageData::Entries:GlobalPageData::Entries));
        auto* counts=video?appliedVideoPages:appliedPages;
        const auto count=__atomic_add_fetch(&counts[index],1U,__ATOMIC_RELAXED);
        if(count<=8){
            if(match.entry)SYSLOG("GLQuadFix","RuntimeCache-v1 dynamic-page=%u image=%u count=%u offset=0x%llX",index,match.group,count,static_cast<unsigned long long>(offset));
            else SYSLOG("GLQuadFix","RuntimeCache-v1 static-page=%u video=%u count=%u offset=0x%llX",index,video?1U:0U,count,static_cast<unsigned long long>(offset));
        }
    }
}
void validatePage(vnode_t vnode,memory_object_t pager,memory_object_offset_t offset,const void* data,
                  int* validated,int* tainted,int* nx){
    reinterpret_cast<ValidatePage>(originalValidatePage)(vnode,pager,offset,data,validated,tainted,nx);
    if(!vnode || !data || !validated || !tainted || !nx)return;
    if(!(*validated&1) || *tainted!=0){
        if(submitLock){const auto generation=vnode_vid(vnode);IOSimpleLockLock(submitLock);
            runtimeState.rejectHeader(reinterpret_cast<uintptr_t>(vnode),generation,offset);IOSimpleLockUnlock(submitLock);}
        return;
    }
    // Metadata observation does not require executable permission or change native outputs.
    observeRuntime(vnode,offset,data);
    if(*nx==0 && (runtimeCandidate(vnode,offset) || GlobalPageGuard::candidateOffset(offset)
        || (vcnEnabled && VCNPageGuard::candidateOffset(offset))))applyPage(vnode,offset,data);
}
void start() {
    if (getKernelVersion()!=KernelVersion::Tahoe || getKernelMinorVersion()!=6) return;
    const auto error=lilu.onPatcherLoad([](void*,KernelPatcher& patcher) {
        const auto info=DeviceInfo::create();
        if (!info) return;
        const auto gpu=OSDynamicCast(IOPCIDevice,info->videoBuiltin);
        const bool target=gpu && info->videoExternal.size()==0
            && WIOKit::readPCIConfigValue(gpu,WIOKit::kIOPCIConfigVendorID)==0x1002
            && WIOKit::readPCIConfigValue(gpu,WIOKit::kIOPCIConfigDeviceID)==0x15e7;
        if (target) gpu->retain();
        DeviceInfo::deleter(info);
        if (!target) { SYSLOG("GLQuadFix","Global-v1 refused: requires single 1002:15e7 GPU"); return; }
        vcnEnabled=checkKernelArgument("-XianVCNEncodeTrial");
        gpu->setProperty("XianVCNPageHookReady",false);
        metalEnabled=!(checkKernelArgument("-NRedLegacyBlend") || checkKernelArgument("-NRedImmediateSync")
            || checkKernelArgument("-NRedSrdShared") || checkKernelArgument("-NRedComputeScratch")
            || checkKernelArgument("-NRedTransfer1x1"));
        if (!metalEnabled) SYSLOG("GLQuadFix","Global-v1 Metal refused: old per-process patch arguments still present");
        if(metalEnabled)submitLock=IOSimpleLockAlloc();
        if(submitLock){
            proofNumber=OSNumber::withNumber(0ULL,32);metalNumber=OSNumber::withNumber(0ULL,32);videoNumber=OSNumber::withNumber(0ULL,32);
        }
        // Allocation failure retains the exact static baseline and disables SubmitGuard/adaptation.
        KernelPatcher::RouteRequest requests[]={{"_cs_validate_page",validatePage,originalValidatePage}};
        if (!patcher.routeMultipleLong(KernelPatcher::KernelID,requests,arrsize(requests))) {
            if(submitLock){IOSimpleLockFree(submitLock);submitLock=nullptr;}
            if(proofNumber){proofNumber->release();proofNumber=nullptr;} if(metalNumber){metalNumber->release();metalNumber=nullptr;} if(videoNumber){videoNumber->release();videoNumber=nullptr;}
            patcher.clearError(); SYSLOG("GLQuadFix","Global-v1 page hook unavailable"); gpu->release(); return;
        }
        gpu->setProperty("XianVCNPageHookReady",vcnEnabled);
        gpu->setProperty("XianRuntimeCacheAdapterReady",submitLock && proofNumber && metalNumber && videoNumber);
        gpu->setProperty("XianRuntimeCacheAdapterRevision",static_cast<UInt32>(1),32);
        if(proofNumber)gpu->setProperty("XianRuntimeCacheImageProofs",proofNumber);
        if(metalNumber)gpu->setProperty("XianRuntimeCacheMetalApplied",metalNumber);
        if(videoNumber)gpu->setProperty("XianRuntimeCacheVideoApplied",videoNumber);
        gpu->release();
        SYSLOG("GLQuadFix","RuntimeCache-v1 registered; Metal=%u VCN-trial=%u; native validation outputs preserved",metalEnabled?1U:0U,vcnEnabled?1U:0U);
    });
    if (error!=LiluAPI::Error::NoError) SYSLOG("GLQuadFix","Global-v1 registration error %u",static_cast<unsigned>(error));
}
}
PluginConfiguration ADDPR(config){
    xStringify(PRODUCT_NAME),parseModuleVersion(xStringify(MODULE_VERSION)),
    LiluAPI::AllowNormal,&off,1,&debug,1,nullptr,0,
    KernelVersion::Tahoe,KernelVersion::Tahoe,[](){start();},
};
