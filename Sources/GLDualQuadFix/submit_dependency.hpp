#pragma once
#include <stdint.h>
namespace SubmitDependency {
enum : unsigned { Profile=1, Guard=2 };
struct State {
    uintptr_t object{0};
    uint32_t generation{0};
    unsigned seen{0};
    void observe(uintptr_t candidate,uint32_t vid,unsigned bit) {
        if(!candidate||!vid||(bit!=Profile&&bit!=Guard))return;
        if(candidate!=object||vid!=generation){object=candidate;generation=vid;seen=0;}
        seen|=bit;
    }
    bool ready(uintptr_t candidate,uint32_t vid) const {
        return candidate && vid && candidate==object && vid==generation && seen==(Profile|Guard);
    }
};
}
