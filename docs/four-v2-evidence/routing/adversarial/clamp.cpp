// Check the source-level identity over every binary32 encoding in [-1,1].
// Build the real helper and the integer checker separately, without LTO.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

#ifdef CALLEE
#include "FourV2/engine.h"
extern "C" float scalar(float x) { return four_v2::engine_signal(x); }
extern "C" void four(float* x) {
    for (int i=0; i<4; ++i) x[i]=four_v2::engine_signal(x[i]);
}
#else
extern "C" float scalar(float);
extern "C" void four(float*);
int main() {
    static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559,"binary32");
    uint64_t checked=0;
    for (uint32_t sign=0; sign<2; ++sign) {
        for (uint32_t start=0; start<=0x3f800000u; start+=4) {
            uint32_t original[4];
            float x[4];
            for (unsigned i=0; i<4; ++i) {
                // Pad the last group with the endpoint itself.
                original[i]=(sign<<31) | (start==0x3f800000u ? start : start+i);
                std::memcpy(&x[i],&original[i],4);
                float result=scalar(x[i]);
                if (std::memcmp(&result,&original[i],4)) {
                    std::printf("scalar mismatch %08x\n",original[i]); return 1;
                }
            }
            four(x);
            if (std::memcmp(x,original,16)) {
                std::printf("four mismatch starting at %08x\n",original[0]); return 1;
            }
            checked+=start==0x3f800000u ? 1 : 4;
        }
    }
    std::printf("%llu distinct encodings per shape, unchanged\n",(unsigned long long)checked);
    return checked!=2130706434ULL;
}
#endif
