#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "UserSurfaceSyncResolver.hpp"
#include "UserVideoDecodeResolver.hpp"
#include "XianSubmitResolver.hpp"
#include "cache-fixture.hpp"

int main(){unsigned cases=0;
    using namespace UserCacheResolver;
    // A valid old hint must not conceal a second complete function.
    blocks.clear();blocks[base].resize(4096);unsigned char expected[48];memset(expected,0xa6,sizeof(expected));put(base+80,expected,sizeof(expected));
    auto scan=[&](){UserSharedCache::Input input{reader,{base,4096}};uint64_t found=0;
        return scanFunction(input,{base,4096},sizeof(expected),32,
            [&](const auto* bytes){return !memcmp(bytes,expected,32);},
            [&](auto address){unsigned char out[48];return input.read(address,out,48) && !memcmp(out,expected,48);},found,base+80);};
    assert(scan());++cases;put(base+512,expected,48);assert(!scan());++cases;
    blocks[base][512+47]^=1;assert(scan());++cases;
    auto video=[](){cache(UserVideoDecodeData::ResolverImages,UserVideoDecodeData::ResolverFunctions);};
    auto resolveVideo=[](){UserVideoDecodeResolver::Plan plan{};return UserVideoDecodeResolver::resolve(reader,base,UserVideoDecodeData::findDevice(0x15e7),plan);};
    video();auto initial=blocks;assert(resolveVideo() && blocks==initial);++cases;
    // Every function is checked past its prefix, and every reference retains its binding.
    for(unsigned f=0;f<std::size(UserVideoDecodeData::ResolverFunctions);++f){
        video();const auto& fn=UserVideoDecodeData::ResolverFunctions[f];unsigned at=fn.size-1;
        while(skipped(at,fn.originalRefs,fn.originalCount))--at;
        unsigned char byte;assert(!reader(functionAddresses[f]+at,&byte,1));byte^=1;put(functionAddresses[f]+at,&byte,1);
        assert(!resolveVideo());++cases;
        for(unsigned r=0;r<fn.originalCount;++r){video();rel(functionAddresses[f],fn.originalRefs[r].offset,imageAddresses[0]+0x2222);assert(!resolveVideo());++cases;}
    }
    for(unsigned kind=0;kind<8;++kind){video();switch(kind){
        case 0:word32(base+452,8193);break;
        case 1:word32(base+448,0xfffffff0);break;
        case 2:word32(imageAddresses[0],0);break;
        case 3:word32(imageAddresses[0]+36,7);break;
        case 4:word64(base+232,~uint64_t(0));break;
        case 5:failedRead=functionAddresses[0];break;
        case 6:put(base,"invalid",7);break;
        case 7:word64(base+0x1000,base-0x400000);break;
    }assert(!resolveVideo());++cases;}
    // Relocated scratch with an unknown UUID and rebuilt GOT references.
    using namespace UserSurfaceSyncData;
    auto scratch=[](){cache(ScratchResolverData::ResolverImages,ScratchResolverData::ResolverFunctions);};
    auto resolveScratch=[](){UserSharedCache::Input input{reader,{}};Patch out[1]{};unsigned char original[512]{},patched[512]{};
        return UserCacheResolver::resolve(input,base,ScratchResolverData::ResolverImages,ScratchResolverData::ResolverFunctions,findDevice(0x15e7)->scratch+3,ScratchResolverData::ResolverLocations,out,original,patched,512);};
    scratch();initial=blocks;assert(resolveScratch() && blocks==initial);++cases;
    for(unsigned f=0;f<std::size(ScratchResolverData::ResolverFunctions);++f){scratch();const auto& fn=ScratchResolverData::ResolverFunctions[f];unsigned char byte;assert(!reader(functionAddresses[f]+fn.size-1,&byte,1));byte^=1;put(functionAddresses[f]+fn.size-1,&byte,1);assert(!resolveScratch());++cases;}
    auto submit=[](){using namespace XianSubmitData;cache(ResolverImages,ResolverFunctions);auto a=imageAddresses[0]+MembersOffsetRVA;blocks[a&~uint64_t(4095)].resize(4096);word32(a,MembersOffset);};
    auto resolveSubmit=[](){uint64_t offset=0;return XianSubmitResolver::resolve(reader,base,offset);};
    submit();initial=blocks;assert(resolveSubmit() && blocks==initial);++cases;
    for(unsigned f=0;f<std::size(XianSubmitData::ResolverFunctions);++f){submit();auto& fn=XianSubmitData::ResolverFunctions[f];unsigned char byte;assert(!reader(functionAddresses[f]+fn.size-1,&byte,1));byte^=1;put(functionAddresses[f]+fn.size-1,&byte,1);assert(!resolveSubmit());++cases;}
    submit();word32(imageAddresses[0]+XianSubmitData::MembersOffsetRVA,XianSubmitData::MembersOffset+8);assert(!resolveSubmit());++cases;
    // Duplicate a full method and rebuild its references to the same destinations.
    submit();const auto& fn=XianSubmitData::ResolverFunctions[0];std::vector<unsigned char> duplicate(fn.size);assert(!reader(functionAddresses[0],duplicate.data(),duplicate.size()));
    const auto second=imageAddresses[0]+0x60000;put(second,duplicate.data(),duplicate.size());
    for(unsigned r=0;r<fn.originalCount;++r)rel(second,fn.originalRefs[r].offset,destination(fn.originalRefs[r],XianSubmitData::ResolverFunctions,std::size(XianSubmitData::ResolverFunctions)));
    assert(!resolveSubmit());++cases;
    // Budget guards reject without overflow or reading outside the supplied mapping.
    UserSharedCache::Input limited{reader,{base,4096}};limited.bytes=128*1024*1024;unsigned char byte;assert(!limited.read(base,&byte,1));++cases;
    limited={reader,{base,4096}};limited.reads=262144;assert(!limited.read(base,&byte,1));++cases;
    limited={reader,{base,4096}};assert(!limited.read(base+4096,&byte,1));++cases;
    assert(writes==0 && protects==0);
    printf("{\"passed\":true,\"cases\":%u,\"memory_writes\":0,\"scope\":\"read-only resolvers: relocated images and functions, unknown UUID, GOT/direct references, complete-tail mutations, duplicate old hint, ABI and metadata refusal, read budgets\"}\n",cases);
}
