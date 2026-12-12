// Test only. Compare bytes against a separate executable built from the immutable pin.
#include "FourV2/engine.h"
#include <cstdint>
#include <cstdio>
#include <limits>

static uint32_t seed = 1709;
static float unit() {
    seed = seed * 1664525u + 1013904223u;
    return float(seed >> 8) * (1.f/16777216.f);
}

int main() {
    using namespace four_v2;
    auto volatile evaluate = &prepared_operator_pm_cycles;
    for (const Algorithm& a : ALGORITHMS) {
        for (int j=0; j<1024; ++j) {
            float y[4], gain[4], previous[4], feedback[4];
            for (int i=0; i<4; ++i) {
                y[i] = 2*unit()-1;
                gain[i] = unit();
                previous[i] = 2*unit()-1;
                feedback[i] = j%2 ? unit() : 0.f;
            }
            if (j==0) { // Algorithm 10: (1 - 1) + 2^-26 differs from the reverse sum.
                y[1] = 1.f; y[2] = -1.f; y[3] = 1.f/67108864.f;
                gain[1] = gain[2] = gain[3] = 1.f;
            }
            const float depth = j ? unit() : 1.f, ext = j%3 ? unit()-.5f : 0.f;
            for (int op=0; op<4; ++op) {
                float v = evaluate(op,y,gain,previous,feedback,depth,ext,a);
                if (std::fwrite(&v,sizeof v,1,stdout)!=1) return 1;
            }
        }
    }
    // Never reset across algorithm changes. Include initially invalid histories,
    // different gain and self-feedback per operator, and changing external PM.
    EngineState state;
    state.ops[0].prevOutput = std::numeric_limits<float>::infinity();
    state.ops[1].prevOutput = -2.f;
    state.ops[2].prevOutput = std::numeric_limits<float>::quiet_NaN();
    state.ops[3].prevOutput = .125f;
    for (int j=0; j<32768; ++j) {
        EngineParams p;
        p.algorithm = j%16;
        p.baseFreq = 55.f+unit()*800.f;
        p.pmDepth = unit();
        for (int i=0; i<4; ++i) {
            p.opCoarse[i] = 4.f+i;
            p.opOutput[i] = (j/32+i)%3 ? unit() : 0.f;
            p.opFeedback[i] = j%4==i ? 0.f : .97f;
            p.opWarp[i] = j%3 ? 0.f : unit();
            p.opFold[i] = j%5 ? 0.f : unit();
            p.opFoldType[i] = i%3;
        }
        float row[11];
        row[0] = engine_process(state,p,1.f/48000.f,unit()-.5f);
        for (int i=0; i<4; ++i) {
            row[1+2*i] = state.ops[i].phase;
            row[2+2*i] = state.ops[i].prevOutput;
        }
        row[9] = state.dcBlocker.prevInput;
        row[10] = state.dcBlocker.prevOutput;
        if (std::fwrite(row,sizeof row,1,stdout)!=1) return 1;
    }
}
