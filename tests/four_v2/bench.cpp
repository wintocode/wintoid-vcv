#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <memory>
#ifdef FOUR_MODULE
#include "FourV2/FourV2.cpp"
Plugin* pluginInstance = nullptr;
#else
#include "FourV2/engine.h"
#endif

using Clock = std::chrono::steady_clock;
struct Result { long long ns; uint32_t digest; };

static Result batch(int frames) {
#ifdef FOUR_MODULE
    std::unique_ptr<FourV2> m(static_cast<FourV2*>(modelFourV2->createModule()));
    m->outputs[FourV2::MAIN_OUTPUT].channels = 1;
    FourV2::ProcessArgs args = {};
    args.sampleRate = 48000.f;
    args.sampleTime = 1.f / args.sampleRate;
#else
    four_v2::EngineState state;
    four_v2::EngineParams params;
#endif
    uint32_t digest = 0, invalid = 0, changed = 0, previous = 0;
    auto start = Clock::now();
    for (int i = 0; i < frames; ++i) {
#ifdef FOUR_MODULE
        args.frame = i;
        m->process(args);
        float y = m->outputs[FourV2::MAIN_OUTPUT].getVoltage();
#else
        float y = four_v2::engine_process(state, params, 1.f / 48000.f);
#endif
        uint32_t bits;
        std::memcpy(&bits, &y, sizeof bits);
        invalid |= (bits & 0x7f800000u) == 0x7f800000u;
        if (i) changed |= (bits ^ previous) & 0x7fffffffu;
        previous = bits;
        digest = (digest ^ bits) * 16777619u;
    }
    auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
    if (invalid || !changed || ns <= 0) std::exit(1);
    return {ns, digest};
}

int main(int argc, char** argv) {
    if (argc == 3 && !std::strcmp(argv[1], "--hold")) {
        auto stop = Clock::now() + std::chrono::seconds(std::atoi(argv[2]));
        uint32_t sum = 0;
        while (Clock::now() < stop) sum += batch(65536).digest;
        std::printf("%08x\n", sum);
        return 0;
    }
    if (argc != 2 || std::strcmp(argv[1], "--probe")) return 2;
    auto stop = Clock::now() + std::chrono::seconds(2);
    while (Clock::now() < stop) batch(65536);
    int frames = 65536;
    while (batch(frames).ns < 250000000 && frames < (1<<27)) frames *= 2;
    std::printf("tick_ns=%g frames=%d\n", 1e9*Clock::period::num/Clock::period::den, frames);
    uint32_t first = 0;
    for (int i = 0; i < 9; ++i) {
        Result r = batch(frames);
        if (i && first != r.digest) return 1;
        first = r.digest;
        std::printf("%lld %.3f %08x\n", r.ns, double(r.ns)/frames, r.digest);
    }
}
