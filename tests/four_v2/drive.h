#pragma once
#include "cases.h"
#include "FourV2/engine.h"
#ifdef FOUR_MODULE
#include "FourV2/FourV2.cpp"
#include <memory>
Plugin* pluginInstance = nullptr;
#endif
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
    unsigned destinations = 0, folds = 0, stages = 0;
    float lastPhase = 0, lastFeedback = 0;
#ifdef FOUR_MODULE
    std::unique_ptr<FourV2> module{static_cast<FourV2*>(modelFourV2->createModule())};
#else
    four_v2::EngineState states[16];
#endif
    explicit Driver(const Case& spec) : c(spec) {
        inputs.add(c.rate); inputs.add(c.voices); inputs.add(c.frames);
        inputs.add(c.id);
#ifdef FOUR_MODULE
        module->setModulationMode(c.legacy ? four_v2::LEGACY_MODULATION : four_v2::ADDITIVE_MODULATION);
        module->outputs[0].channels = 1;
#endif
    }
    void step(int frame, float* outputs) {
        Event e(c, frame);
        stages |= 1u << e.stage;
#ifdef FOUR_MODULE
        using M = FourV2;
        auto& m = *module;
        auto set = [&](int id, float v) { m.params[id].setValue(v); };
        set(M::ALGORITHM_PARAM, c.algorithm+1);
        set(M::TUNE_PARAM, e.changed ? 23.f : 0.f);
        set(M::EXT_PM_ATTEN_PARAM, .34f);
        set(M::PM_DEPTH_PARAM, .8f);
        for (int op=0; op<4; ++op) {
            set(M::OP1_COARSE_PARAM+op, 5+op+int(e.changed));
            set(M::OP1_FINE_PARAM+op, e.changed ? -16.f : 0.f);
            set(M::OP1_FREQ_MODE_PARAM+op, op%2);
            set(M::OP1_OUTPUT_PARAM+op, e.output(c,op));
            set(M::OP1_WARP_PARAM+op, e.warp);
            set(M::OP1_FOLD_PARAM+op, e.fold);
            set(M::OP1_FOLD_TYPE_PARAM+op, (c.algorithm+op)%3);
            set(M::OP1_FEEDBACK_PARAM+op, e.history ? .97f : .38f);
            folds |= 1u << int(m.params[M::OP1_FOLD_TYPE_PARAM+op].getValue());
        }
        for (int i=0; i<M::INPUTS_LEN; ++i) {
            auto& port = m.inputs[i];
            bool pitch = i==M::VOCT_INPUT;
            bool ext = i==M::EXT_PM_INPUT;
            int channels = pitch || e.stage>=2 ? c.voices : e.stage;
            port.channels = channels;
            if (!pitch && !ext) {
                int d = i==M::PM_DEPTH_CV_INPUT ? 0 : i-2;
                float depth = e.stage==1 && d%3==0 ? 0.f : (d%2 ? -.85f : .85f);
                set(d ? M::OP1_OUTPUT_CV_ATTEN_PARAM+d-1 : M::PM_DEPTH_CV_ATTEN_PARAM, depth);
                if (channels && depth!=0.f) destinations |= 1u<<d;
            }
            inputs.add(channels);
            for (int l=0; l<channels; ++l) {
                float v = pitch ? -.3f+.04f*l+(e.changed ? .25f*e.signal(l,0) : 0.f)
                    : e.stage==1 && i%3==1 ? 0.f : (ext ? 2.f : 8.f)*e.signal(l,i);
                port.setVoltage(v,l);
                inputs.add(port.getVoltage(l));
            }
        }
        for (auto& p : m.params) inputs.add(p.getValue());
        M::ProcessArgs args = {};
        args.sampleRate = c.rate; args.sampleTime = 1.f/c.rate; args.frame = frame;
        m.process(args);
        if (m.outputs[0].getChannels()!=c.voices) std::exit(3);
        for (int l=0; l<c.voices; ++l) outputs[l] = m.outputs[0].getVoltage(l);
        auto& states = m.engineStates;
#else
        for (int l=0; l<c.voices; ++l) {
            four_v2::EngineParams p;
            p.algorithm = c.algorithm;
            p.baseFreq = (220.f+17.f*l)*(e.changed ? 1.02f+.1f*e.signal(l,0) : 1.f);
            p.pmDepth = .8f;
            for (int op=0; op<4; ++op) {
                p.opCoarse[op] = 5+op+int(e.changed);
                p.opFine[op] = e.changed ? .99f : 1.f;
                p.opFreqMode[op] = op%2;
                p.opOutput[op] = e.output(c,op);
                p.opWarp[op] = e.stage==2 ? .5f+.5f*e.signal(l,op) : e.warp;
                p.opFold[op] = e.fold;
                p.opFoldType[op] = (c.algorithm+op)%3;
                folds |= 1u << p.opFoldType[op];
                p.opFeedback[op] = e.history ? .97f : .38f;
            }
            float external = e.stage ? .1f*e.signal(l,2) : 0.f;
            inputs.engine(p, external);
            outputs[l] = four_v2::engine_process(states[l], p, 1.f/c.rate, external);
        }
#endif
        if (e.history && frame<2*c.rate && frame%(c.rate/4)==0) {
            const auto& op = states[0].ops[c.muted];
            if (frame && (op.phase==lastPhase || op.prevOutput==lastFeedback)) std::exit(4);
            lastPhase = op.phase; lastFeedback = op.prevOutput;
        }
    }
};
