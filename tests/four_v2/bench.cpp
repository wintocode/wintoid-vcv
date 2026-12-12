#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <memory>
#include <vector>
#include <cmath>
#include <string>
#include "FourV2/engine.h"

struct ReplayInput { four_v2::EngineParams p; float external; };
#ifdef FOUR_CAPTURE
namespace four_v2 {
static ReplayInput* next;
inline float capture_engine_process(EngineState& s, const EngineParams& p, float dt, float ext) {
    *next++ = {p, ext};
    return engine_process(s, p, dt, ext);
}
}
#define engine_process capture_engine_process
#endif
#ifdef FOUR_MODULE
#include "FourV2/FourV2.cpp"
Plugin* pluginInstance = nullptr;
#endif
#ifdef FOUR_CAPTURE
#undef engine_process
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

static int workload(int argc, char** argv);

int main(int argc, char** argv) {
    if (argc>1 && !std::strcmp(argv[1], "--case")) return workload(argc, argv);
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

// Display algorithm; bit 0 of the mask is operator 1. SX starts at zero
// and lets the bipolar CV move each effective amount into and out of zero.
struct SinePatch {
    const char* id;
    int algorithm, feedbackMask;
    bool cv;
};
static const SinePatch sinePatches[] = {
    {"S0",1,0,false}, {"S1",1,8,false}, {"SC",1,1,false}, {"S2",1,10,false},
    {"S4",1,15,false}, {"SM",1,15,false}, {"SP",7,0,false}, {"SF",10,0,false},
    {"SA",1,15,true}, {"SL",1,15,true}, {"SX",1,0,true}
};

// A bounded cycle of audio-rate CV. Captures are ephemeral, same-build only.
struct Work {
    int patch, voices, rate, period;
    const SinePatch* sine;
    bool legacy, sweep;
    float fixedWarp;
#ifdef FOUR_MODULE
    std::vector<float> cv;
    void prepare(FourV2& m) const {
        using M = FourV2;
        m.setModulationMode(legacy ? four_v2::LEGACY_MODULATION : four_v2::ADDITIVE_MODULATION);
        m.outputs[0].channels = 1;
        m.inputs[0].channels = voices;
        for (int v=0; v<voices; ++v) m.inputs[0].setVoltage(.04f*v,v);
        if (patch==1) return;
        if (sine) m.params[M::ALGORITHM_PARAM].setValue(sine->algorithm);
        const bool mixed = !sine || !std::strcmp(sine->id, "SM");
        for (int op=0; op<4; ++op) {
            m.params[M::OP1_FREQ_MODE_PARAM+op].setValue(mixed ? op%2 : 0);
            m.params[M::OP1_COARSE_PARAM+op].setValue(5+op);
            m.params[M::OP1_OUTPUT_PARAM+op].setValue(.6f);
            if (!sine) {
                m.params[M::OP1_WARP_PARAM+op].setValue(fixedWarp>=0.f ? fixedWarp : .22f+.2f*op);
                m.params[M::OP1_FOLD_PARAM+op].setValue(.4f);
            }
            m.params[M::OP1_FOLD_TYPE_PARAM+op].setValue(op%3);
            if (!sine || (sine->feedbackMask & (1<<op)))
                m.params[M::OP1_FEEDBACK_PARAM+op].setValue(.35f);
        }
        m.params[M::PM_DEPTH_PARAM].setValue(.65f);
        if (patch==2) return;
        if (sweep) {
            for (int i=0; i<4; ++i) {
                m.params[M::OP1_WARP_CV_ATTEN_PARAM+i].setValue(1.f);
                m.inputs[M::OP1_WARP_CV_INPUT+i].channels = voices;
            }
            return;
        }
        m.params[M::EXT_PM_ATTEN_PARAM].setValue(.4f);
        m.params[M::PM_DEPTH_CV_ATTEN_PARAM].setValue(.5f);
        m.inputs[M::PM_DEPTH_CV_INPUT].channels = voices;
        m.inputs[M::EXT_PM_INPUT].channels = voices;
        for (int i=0;i<16;++i) {
            if (sine && i>=4 && i<12) continue; // Warp and Fold stay disconnected.
            m.params[M::OP1_OUTPUT_CV_ATTEN_PARAM+i].setValue(i%2 ? -.6f : .6f);
            m.inputs[M::OP1_OUTPUT_CV_INPUT+i].channels = voices;
        }
    }
#else
    std::vector<ReplayInput> stream;
#endif
    void init() {
#ifdef FOUR_MODULE
        if (patch==3) {
            for (int f=0; f<period; ++f)
                for (int i=1; i<19; ++i)
                    for (int v=0; v<voices; ++v)
                        cv.push_back((sweep ? 5.f : 3.f)*std::sin(6.28318530718f*((1+i%3)*float(f)/period+.037f*i+.061f*v)));
        }
#else
        stream.resize(period*voices);
        FILE* fp = std::fopen("inputs.bin", "rb");
        if (!fp || std::fread(stream.data(),sizeof(ReplayInput),stream.size(),fp)!=stream.size() ||
            std::fgetc(fp)!=EOF) std::exit(3);
        std::fclose(fp);
#endif
    }
    template<bool control> Result run(int frames, float* render=nullptr) const {
#ifdef FOUR_MODULE
        std::unique_ptr<FourV2> module(static_cast<FourV2*>(modelFourV2->createModule()));
        auto& m = *module;
        prepare(m);
        FourV2::ProcessArgs args = {};
        args.sampleRate = rate; args.sampleTime = 1.f/rate;
#else
        four_v2::EngineState states[16];
#endif
        uint32_t digest = 0;
        int pos = 0;
        auto start = Clock::now();
        for (int f=0; f<frames; ++f) {
#ifdef FOUR_MODULE
            if (patch==3) {
                const float* src = cv.data()+pos*18*voices;
                for (int i=1;i<19;++i)
                    for (int v=0;v<voices;++v) m.inputs[i].setVoltage(*src++,v);
            }
            args.frame = f;
            if (!control) m.process(args);
#endif
            for (int v=0;v<voices;++v) {
#ifdef FOUR_MODULE
                float y = control ? m.inputs[patch==3 ? 1+(f%18) : 0].getVoltage(v) : m.outputs[0].getVoltage(v);
#else
                const auto& in = stream[pos*voices+v];
                float y = control ? in.p.opWarp[f%4]+in.external :
                    5.f*four_v2::engine_process(states[v],in.p,1.f/rate,in.external);
#endif
                if (render) *render++ = y;
                uint32_t bits;
                std::memcpy(&bits,&y,4);
                digest = (digest^bits)*16777619u;
            }
            if (++pos==period) pos=0;
        }
        long long ns = std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
        return {ns,digest};
    }
};

static int workload(int argc, char** argv) {
    if (argc<8 || std::string(argv[3])!="--voices" || std::string(argv[5])!="--rate") return 2;
    Work w{};
    std::string id(argv[2]), action(argv[7]);
    w.legacy = id=="P3L" || id=="SL";
    w.patch = id=="P1" ? 1 : id=="P2" ? 2 : id=="P3" || id=="P3L" ? 3 : 0;
    for (const auto& patch : sinePatches) {
        if (id==patch.id) {
            w.sine = &patch;
            w.patch = patch.cv ? 3 : 2;
            break;
        }
    }
    w.fixedWarp = -1.f;
    const float warps[] = {0.f, .25f, .5f, .9f, 1.f/3.f, 2.f/3.f, 1.f};
    if (id=="WA") {
        w.patch = 3;
        w.sweep = true;
        w.fixedWarp = .5f;
    }
    if (id.size()==2 && id[0]=='W' && id[1]>='0' && id[1]<='6') {
        w.patch = 2;
        w.fixedWarp = warps[id[1]-'0'];
    }
    w.voices = std::atoi(argv[4]); w.rate = std::atoi(argv[6]);
    if (!w.patch || w.voices<1 || w.voices>16 || w.rate<=0) return 2;
    w.period = w.patch==3 ? 256 : 1;
    w.init();
#ifdef FOUR_CAPTURE
    if (action!="--capture") return 2;
    std::vector<ReplayInput> captured(w.period*w.voices);
    four_v2::next = captured.data();
    w.run<false>(w.period);
    if (four_v2::next!=captured.data()+captured.size()) return 3;
    FILE* fp = std::fopen("inputs.bin","wb");
    if (!fp || std::fwrite(captured.data(),sizeof(ReplayInput),captured.size(),fp)!=captured.size()) return 3;
    return std::fclose(fp);
#else
    if (action=="--render") {
        int n = argc==9 ? std::atoi(argv[8]) : 4096;
        if (n<=0 || n>(1<<24)) return 2;
        std::vector<float> audio(n*w.voices);
        w.run<false>(n,audio.data());
        return std::fwrite(audio.data(),4,audio.size(),stdout)==audio.size() ? 0 : 3;
    }
    if (action=="--hold" && argc==9) {
        auto stop = Clock::now()+std::chrono::seconds(std::atoi(argv[8]));
        uint32_t digest = 0;
        while (Clock::now()<stop) digest += w.run<false>(65536).digest;
        std::printf("%08x\n",digest);
        return 0;
    }
    if (action!="--time" || argc!=9) return 2;
    int frames = std::atoi(argv[8]);
    if (frames<1) return 2;
    Result r = w.run<false>(frames), control = w.run<true>(frames);
    std::printf("%lld %08x %lld %08x\n",r.ns,r.digest,control.ns,control.digest);
    return 0;
#endif
}
