// Full native function and binding validation, including repeated installed guards.
#pragma once
#include <XianSubmitData.hpp>
#include <UserSubmitGuardData.hpp>

namespace XianSubmitResolver
{
    inline bool resolve(UserSharedCache::Reader reader, UInt64 base, UInt64& offset, UInt32* diagnostic=nullptr)
    {
        using namespace UserCacheResolver;
        using namespace XianSubmitData;
        Input input{reader, {}};
        if(diagnostic) { *diagnostic=0; }
        const auto reject=[&](UInt32 code) { if(diagnostic) { *diagnostic=code; } return false; };
        constexpr UInt32 ImageCount = sizeof(ResolverImages) / sizeof(ResolverImages[0]);
        ImageBounds images[ImageCount]{};
        input.imageRefs = ResolverImages;
        input.imageCount = ImageCount;
        for (UInt32 i = 0; i < ImageCount; ++i) {
            UserSharedCache::Image image;
            if (!UserSharedCache::imageForCache(input, base, image, ResolverImages[i].path,
                                                ResolverImages[i].size) || image.segmentCount > 8) {
                return reject(1+i);
            }
            images[i].address = image.address;
            images[i].text = image.text;
            images[i].segmentCount = image.segmentCount;
            memcpy(images[i].segments, image.segments, image.segmentCount * sizeof(UserSharedCache::Range));
        }
        UInt8 member[4];
        if (!images[0].contains(images[0].address + MembersOffsetRVA, sizeof(member))
            || !input.read(images[0].address + MembersOffsetRVA, member, sizeof(member))
            || UserSharedCache::word(member) != MembersOffset) { return reject(20); }
        constexpr UInt32 FunctionCount=sizeof(ResolverFunctions)/sizeof(ResolverFunctions[0]);
        UInt64 addresses[FunctionCount]{};
        for (UInt32 f=0;f<FunctionCount;++f) {
            const auto& function=ResolverFunctions[f];
            if (function.image>=ImageCount || function.size<32) { return false; }
            const auto prefix=[&](const UInt8* bytes) {
                const bool installed=f==0 && memcmp(bytes,"\xff\x25\0\0\0\0",6)==0 && bytes[14]==0x90;
                for(UInt32 i=0;i<32;++i) {
                    if ((installed && i<15) || skipped(i,function.originalRefs,function.originalCount)) { continue; }
                    if(bytes[i]!=function.original[i]) { return false; }
                }
                return true;
            };
            const auto candidate=[&](UInt64 address) {
                UInt8 entry[32];
                if(!input.read(address,entry,sizeof(entry)) || !prefix(entry)) { return false; }
                const bool installed=f==0 && memcmp(entry,function.original,15)!=0;
                if(!matchBytes(input,address,function.size,[&](UInt32 i,UInt8 byte) {
                    return (installed && i<15) || skipped(i,function.originalRefs,function.originalCount)
                        || byte==function.original[i];
                })) { return false; }
                UInt64 candidateAddresses[FunctionCount];
                memcpy(candidateAddresses,addresses,sizeof(addresses));candidateAddresses[f]=address;
                for(UInt32 i=0;i<function.originalCount;++i) {
                    const auto& ref=function.originalRefs[i];bool pending=false;
                    for(UInt32 j=f+1;j<FunctionCount;++j) {
                        if(ResolverFunctions[j].image==ref.image && ref.rva>=ResolverFunctions[j].rva
                            && ref.rva-ResolverFunctions[j].rva<ResolverFunctions[j].size) { pending=true; }
                    }
                    if(pending) { continue; }
                    UInt8 field[4];UInt64 actual{0},expected{0};
                    if(!input.read(address+ref.offset,field,4)
                        || !UserSharedCache::relativeTarget(address+ref.offset,0,field,actual)
                        || !target(ref,images,ImageCount,ResolverFunctions,candidateAddresses,FunctionCount,expected)
                        || (ref.indirect ? !binding(input,actual,ref.indirect,expected) : actual!=expected)) { return false; }
                }
                return true;
            };
            if(!scanFunction(input,images[function.image].text,function.size,32,prefix,candidate,addresses[f])) {
                return reject(30+f);
            }
            for(UInt32 j=0;j<f;++j) {
                if(UserSharedCache::Range{addresses[j],ResolverFunctions[j].size}.contains(addresses[f],1)
                    || UserSharedCache::Range{addresses[f],function.size}.contains(addresses[j],1)) { return false; }
            }
        }
        for(UInt32 f=0;f<FunctionCount;++f) {
            const auto& function=ResolverFunctions[f];
            for (UInt32 i = 0; i < function.originalCount; ++i) {
                const auto& ref = function.originalRefs[i];
                UInt8 field[4];
                UInt64 actual{0}, expected{0};
                if ((f==0 && ref.offset<15) || ref.offset > function.size || function.size - ref.offset < 4
                    || !input.read(addresses[f] + ref.offset, field, 4)
                    || !UserSharedCache::relativeTarget(addresses[f] + ref.offset, 0, field, actual)
                    || !target(ref, images, ImageCount, ResolverFunctions, addresses, FunctionCount, expected)
                    || (ref.indirect ? !binding(input, actual, ref.indirect, expected) : actual != expected)) {
                    return reject(40+f);
                }
            }
        }
        offset = addresses[0] - base;
        return true;
    }
}
