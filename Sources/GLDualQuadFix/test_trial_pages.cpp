#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include "trial_page_guard.hpp"
static unsigned calls,offers,applied;
static int nativeV,nativeT,nativeN;
static bool videoEnabled,metalEnabled;
static const char* path;
static void original(void*,void*,uint64_t,const void*,int* v,int* t,int* n) {
    ++calls;if(v)*v=nativeV;if(t)*t=nativeT;if(n)*n=nativeN;
}
static void apply(void*,uint64_t offset,const void* data) {
    ++offers;bool video=false;
    if(TrialPageGuard::find(path,offset,data,metalEnabled,videoEnabled,video))++applied;
}
int main() {
    unsigned mutations=0,bridges=0;
    unsigned char page[4096];int object=1;
    const GlobalPageData::Entry* sets[]={GlobalPageData::Entries,VCNPageData::Entries};
    unsigned counts[]={GlobalPageData::Count,VCNPageData::Count};
    for(unsigned set=0;set<2;++set)for(unsigned index=0;index<counts[set];++index) {
        const auto& e=sets[set][index];bool video=false;
        memcpy(page,e.original,4096);
        for(unsigned p=0;p<e.pathCount;++p) {
            assert(TrialPageGuard::find(e.paths[p],e.fileOffset,page,true,true,video)==&e);
            assert(video==(set==1));
        }
        assert(!TrialPageGuard::find(nullptr,e.fileOffset,page,true,true,video));
        assert(!TrialPageGuard::find("/wrong/path",e.fileOffset,page,true,true,video));
        assert(!TrialPageGuard::find(e.paths[0],e.fileOffset+4096,page,true,true,video));
        assert(!TrialPageGuard::find(e.paths[0],e.fileOffset,nullptr,true,true,video));
        assert((TrialPageGuard::find(e.paths[0],e.fileOffset,page,true,false,video)!=nullptr)==(set==0));
        for(unsigned i=0;i<4096;++i) {
            page[i]^=1;assert(!TrialPageGuard::find(e.paths[0],e.fileOffset,page,true,true,video));
            page[i]^=1;++mutations;
        }
        memcpy(page,e.patched,4096);if(memcmp(e.original,e.patched,4096)!=0)assert(!TrialPageGuard::find(e.paths[0],e.fileOffset,page,true,true,video));
        memcpy(page,e.original,4096);
        for(int v=0;v<16;++v)for(int t=0;t<16;++t)for(int n=0;n<16;++n)for(unsigned variant=0;variant<12;++variant) {
            int valid=-1,tainted=-1,nx=-1;
            auto* vnode=variant==1?nullptr:&object;
            const void* data=variant==2?nullptr:page;
            uint64_t offset=variant==3?0:e.fileOffset;
            auto *pv=variant==4?nullptr:&valid,*pt=variant==5?nullptr:&tainted,*pn=variant==6?nullptr:&nx;
            path=variant==8?"/wrong/path":e.paths[0];metalEnabled=variant!=9;videoEnabled=variant!=10;
            if(variant==7)page[100]^=1;
            nativeV=v;nativeT=t;nativeN=n;
            auto previous=applied,previousCalls=calls;
            TrialPageGuard::validate(original,vnode,&object,offset,data,pv,pt,pn,videoEnabled,apply);
            bool modeAllowed=variant==0||variant==11||(variant==9&&(set==1||!e.metal))||(variant==10&&set==0);
            bool allowed=modeAllowed&&(v&1)&&t==0&&n==0;
            assert(applied-previous==static_cast<unsigned>(allowed));assert(calls==previousCalls+1);
            if(pv)assert(valid==v);if(pt)assert(tainted==t);if(pn)assert(nx==n);
            if(variant==7)page[100]^=1;++bridges;
        }
    }
    printf("PASS %u page mutations; %u native validation bridge cases; disabled trial rejects all VA pages and preserves GL/Metal.\n",mutations,bridges);
}
