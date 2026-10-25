#pragma once
#include "global_page_guard.hpp"
#include "vcn_page_guard.hpp"

namespace TrialPageGuard {
inline const GlobalPageData::Entry* find(const char* path,unsigned long long offset,const void* page,
                                        bool metalEnabled,bool videoEnabled,bool& video) {
    video=false;
    const auto* entry=GlobalPageGuard::find(path,offset,page,metalEnabled);
    if (!entry && videoEnabled) { entry=VCNPageGuard::find(path,offset,page,true);video=entry!=nullptr; }
    return entry;
}
template <typename Vnode,typename Offset,typename Apply>
inline void afterValidation(Vnode vnode,Offset offset,const void* data,
                     int* validated,int* tainted,int* nx,bool videoEnabled,Apply apply) {
    if (!vnode || !data || !validated || !tainted || !nx || (*validated&1)==0 || *tainted!=0 || *nx!=0) return;
    if (GlobalPageGuard::candidateOffset(offset) || (videoEnabled && VCNPageGuard::candidateOffset(offset)))
        apply(vnode,offset,data);
}
template <typename Original,typename Vnode,typename Pager,typename Offset,typename Apply>
inline void validate(Original original,Vnode vnode,Pager pager,Offset offset,const void* data,
                     int* validated,int* tainted,int* nx,bool videoEnabled,Apply apply) {
    original(vnode,pager,offset,data,validated,tainted,nx);
    afterValidation(vnode,offset,data,validated,tainted,nx,videoEnabled,apply);
}
}
