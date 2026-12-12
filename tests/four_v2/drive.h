#pragma once
#include "cases.h"
#include "FourV2/engine.h"
#include <cstdint>
#include <cstring>

// Hash only explicit scalar fields, in processing order, never structure padding.
struct Inputs {
    uint64_t hash = 14695981039346656037ULL;
    void add(int x) { hash = (hash ^ uint32_t(x)) * 1099511628211ULL; }
    void add(float x) {
        int bits;
        static_assert(sizeof bits == sizeof x && sizeof x == 4, "32-bit scalars required");
        std::memcpy(&bits, &x, 4);
        add(bits);
    }
    void engine(const four_v2::EngineParams& p, float external) {
        add(p.algorithm); add(p.pmDepth); add(p.master); add(p.baseFreq); add(external);
        for (int i = 0; i < 4; ++i) {
            add(p.opCoarse[i]); add(p.opFine[i]); add(p.opOutput[i]); add(p.opWarp[i]);
            add(p.opFold[i]); add(p.opFeedback[i]); add(p.opFreqMode[i]); add(p.opFoldType[i]);
        }
    }
};

struct Driver {
    Case c;
    Inputs inputs;
    four_v2::EngineState states[16];
    explicit Driver(const Case& spec) : c(spec) {
        inputs.add(c.rate); inputs.add(c.voices); inputs.add(c.frames);
    }
    void step(int frame, float* outputs) {
        for (int lane = 0; lane < c.voices; ++lane) {
            four_v2::EngineParams p;
            p.baseFreq = 220.f + lane * 17.f;
            inputs.engine(p, 0.f);
            outputs[lane] = four_v2::engine_process(states[lane], p, 1.f/c.rate);
        }
    }
};
