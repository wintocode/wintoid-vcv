// Supplemental render: keep the original 54-case driver and fingerprints frozen.
#include "drive.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>

namespace {
constexpr int voices = 4;
constexpr int frames = 65536;
constexpr float rate = 48000.f;

// One-frame pulses in both directions, sustained on/off, then rapid changes.
// Rotate the pattern across operators and lanes, even when Output is muted.
int step(int frame, int op, int lane) {
    return (frame + 31*op + 17*lane) % 256;
}

bool active(int t) {
    return t==32 || (t>=64 && t<160 && t!=96) || (t>=192 && t%2);
}

#ifndef FOUR_MODULE
// With fused accumulation, routed PM can round to -0. Adding a positive
// zero then matters even though the sign may be lost on phase addition.
int pmEdges() {
    // Exercise the general helper, not a specialization for identical sources.
    auto volatile evaluate = &four_v2::prepared_operator_pm_cycles;
    for (const auto& algorithm : four_v2::ALGORITHMS)
        for (float level : {std::numeric_limits<float>::denorm_min(), .125f, 0.f, -0.f})
            for (float signal : {-.125f, .125f, 0.f, -0.f})
                for (float prior : {-.5f, .5f})
                    for (float amount : {0.f, -0.f, 1.e-7f}) {
                        const float out[] = {signal,signal,signal,signal};
                        const float levels[] = {level,level,level,level};
                        const float previous[] = {prior,prior,prior,prior};
                        const float feedback[] = {amount,amount,amount,amount};
                        for (int op=0; op<4; ++op) {
                            const float pm = evaluate(op,out,levels,previous,feedback,1.f,0.f,algorithm);
                            if (std::fwrite(&pm, sizeof pm, 1, stdout)!=1) return 1;
                        }
                    }
    return 0;
}
#endif
}

int main(int argc, char** argv) {
#ifndef FOUR_MODULE
    if (argc==2 && !std::strcmp(argv[1], "--pm")) return pmEdges();
#endif
    if (argc!=3) return 2;
    FILE* file = std::fopen(argv[2], "wb");
    if (!file) return 1;
    Inputs inputs;
#ifdef FOUR_MODULE
    using M = FourV2;
    std::unique_ptr<M> module(static_cast<M*>(modelFourV2->createModule()));
    auto& m = *module;
    const bool legacy = std::atoi(argv[1])!=0;
    inputs.add(int(legacy));
    m.setModulationMode(legacy ? four_v2::LEGACY_MODULATION : four_v2::ADDITIVE_MODULATION);
    m.outputs[0].channels = 1;
    m.inputs[M::VOCT_INPUT].channels = voices;
    inputs.add(m.inputs[M::VOCT_INPUT].getChannels());
    for (int l=0; l<voices; ++l) {
        m.inputs[M::VOCT_INPUT].setVoltage(.04f*l, l);
        inputs.add(m.inputs[M::VOCT_INPUT].getVoltage(l));
    }
    auto& states = m.engineStates;
    M::ProcessArgs args = {};
    args.sampleRate = rate;
    args.sampleTime = 1.f/rate;
#else
    four_v2::EngineState states[voices];
#endif
    for (int f=0; f<frames; ++f) {
        // Switch topology without resetting history, including during the mute.
        const int algorithm = f/4096;
        const bool muted = f%8192>=3072 && f%8192<5120;
        float samples[voices][9] = {};
#ifdef FOUR_MODULE
        m.params[M::ALGORITHM_PARAM].setValue(algorithm+1);
        for (int op=0; op<4; ++op) {
            m.params[M::OP1_COARSE_PARAM+op].setValue(5+op);
            m.params[M::OP1_OUTPUT_PARAM+op].setValue(muted && op==1 ? 0.f : .6f);
            // A zero knob can activate via CV. A nonzero knob can be cancelled
            // exactly by -10 V. Both possibilities occur in both modes.
            const bool cancel = (f/1024+op)%2;
            m.params[M::OP1_FEEDBACK_PARAM+op].setValue(cancel ? .5f : 0.f);
            m.params[M::OP1_FEEDBACK_CV_ATTEN_PARAM+op].setValue(cancel ? .5f : 1.f);
            auto& port = m.inputs[M::OP1_FEEDBACK_CV_INPUT+op];
            port.channels = (f/512)%2 ? voices : 1;
            inputs.add(port.getChannels());
            for (int l=0; l<port.getChannels(); ++l) {
                const int t = step(f, op, l);
                port.setVoltage(active(t) ? 9.f : -10.f, l);
                inputs.add(port.getVoltage(l));
            }
        }
        for (auto& param : m.params) inputs.add(param.getValue());
        args.frame = f;
        m.process(args);
        if (m.outputs[0].getChannels()!=voices) return 3;
#endif
        for (int l=0; l<voices; ++l) {
#ifdef FOUR_MODULE
            samples[l][0] = m.outputs[0].getVoltage(l);
#else
            four_v2::EngineParams p;
            p.algorithm = algorithm;
            p.baseFreq = 220.f+17.f*l;
            for (int op=0; op<4; ++op) {
                p.opCoarse[op] = 5+op;
                p.opOutput[op] = muted && op==1 ? 0.f : .6f;
                const int t = step(f,op,l);
                p.opFeedback[op] = active(t) ? (t==32 ? 1.e-6f : .97f) : (t%2 ? -0.f : 0.f);
            }
            inputs.engine(p, 0.f);
            samples[l][0] = four_v2::engine_process(states[l], p, 1.f/rate);
#endif
            for (int op=0; op<4; ++op) {
                samples[l][1+2*op] = states[l].ops[op].phase;
                samples[l][2+2*op] = states[l].ops[op].prevOutput;
            }
        }
        if (std::fwrite(samples, sizeof samples, 1, file)!=1) return 1;
    }
    if (std::fclose(file)) return 1;
    std::printf("%d %d %016llx\n", frames, voices, (unsigned long long)inputs.hash);
}
