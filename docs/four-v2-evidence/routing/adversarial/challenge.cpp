// One-off differential renderer. Each executable includes exactly one source tree.
#include "drive.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#ifdef IMAGE
#include <rack.hpp>
#include <dlfcn.h>
#include "ids.h"
#endif

namespace {
uint32_t seed;
uint32_t word() {
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return seed;
}
float fromBits(uint32_t u) { float x; std::memcpy(&x,&u,4); return x; }
uint32_t bits(float x) { uint32_t u; std::memcpy(&u,&x,4); return u; }
float random01() { return float(word() >> 8) / 16777216.f; }
float bipolar() { return 2.f*random01()-1.f; }
float level() {
    switch (word()%12) {
        case 0: return 0.f;
        case 1: return fromBits(0x80000000);
        case 2: return fromBits(1);
        case 3: return fromBits(0x00800000);
        case 4: return fromBits(0x3f7fffff);
        case 5: case 6: return 1.f;
        default: return random01();
    }
}
float edge(float x) { return fromBits(bits(x)-1+word()%3); }
float warp() {
    switch (word()%4) {
        case 0: return edge(1.f/3.f);
        case 1: return edge(2.f/3.f);
        default: return level();
    }
}
float fold() { return word()%3 ? level() : edge(.02f); }
#if defined(FOUR_MODULE) || defined(IMAGE)
float voltage() {
    switch (word()%8) {
        case 0: return -10.f;
        case 1: return 10.f;
        case 2: return 0.f;
        case 3: return word()%2 ? 24.f : -24.f;
        default: return 16.f*bipolar();
    }
}
#endif
void emit(FILE* file, const float* x, size_t n) {
    for (size_t i=0; i<n; ++i)
        if ((bits(x[i])&0x7fffffffU)>=0x7f800000U) std::exit(10);
    if (std::fwrite(x,4,n,file)!=n) std::exit(11);
}

#if !defined(FOUR_MODULE) && !defined(IMAGE)
// Probe the prepared helper before phase addition can hide low or zero bits.
void pm(FILE* file, unsigned frames, Inputs& inputs) {
    auto volatile eval = &four_v2::prepared_operator_pm_cycles;
    for (unsigned j=0; j<frames; ++j) {
        int a=j%16;
        float y[4],gain[4],prev[4],fb[4],result[4];
        for (int i=0; i<4; ++i) {
            y[i]=bipolar(); gain[i]=level(); prev[i]=bipolar(); fb[i]=level();
        }
        float depth=level(), external=bipolar();
        if ((j/16)%4==0) {
            // Exact and near cancellation; reversed accumulation loses the residual.
            y[1]=1.f; y[2]=-1.f; y[3]=fromBits(1+word()%0x33000000u);
            gain[1]=gain[2]=gain[3]=1.f;
        } else if ((j/16)%4==1) {
            for (int i=0; i<4; ++i) {
                gain[i]=fromBits(word()%0x00800001u);
                y[i]=word()%2 ? -.125f : fromBits(0x80000000u);
            }
        }
        if ((j/16)%4<2) {
            depth=1.f; external=0.f;
            for (float& f : fb) f=fromBits((word()&1u)<<31);
        }
        inputs.add(a); inputs.add(depth); inputs.add(external);
        for (int i=0; i<4; ++i) {
            inputs.add(y[i]); inputs.add(gain[i]); inputs.add(prev[i]); inputs.add(fb[i]);
            result[i]=eval(i,y,gain,prev,fb,depth,external,four_v2::ALGORITHMS[a]);
        }
        emit(file,result,4);
    }
}
#endif
}

int main(int argc, char** argv) {
    // profile: 0 = uninterrupted, 1 = rate/width changes, 2 = prepared PM.
    if (argc!=6) return 2;
    int profile=std::atoi(argv[1]), frames=std::atoi(argv[2]), legacy=std::atoi(argv[4]);
    seed=uint32_t(std::strtoul(argv[3],nullptr,0));
    if (!seed || frames<=0 || profile<0 || profile>2 || (legacy!=0 && legacy!=1)) return 2;
    std::string prefix(argv[5]);
    FILE* audio=std::fopen((prefix+".audio").c_str(),"wb");
    if (!audio) return 3;
    Inputs inputs;
    inputs.add(profile); inputs.add(frames); inputs.add(int(seed)); inputs.add(legacy);
#ifdef IMAGE
    using namespace rack;
    using M=IDs;
    const char* path=std::getenv("FOUR_IMAGE");
    if (!path) return 4;
    void* image=dlopen(path,RTLD_NOW|RTLD_LOCAL);
    if (!image) { std::fprintf(stderr,"%s\n",dlerror()); return 4; }
    auto init=reinterpret_cast<void (*)(Plugin*)>(dlsym(image,"init"));
    if (!init) return 4;
    rack::Context context;
    rack::contextSet(&context);
    context.engine=new rack::engine::Engine;
    Plugin plugin;
    plugin.slug="wintoid"; plugin.version="2.3.3";
    init(&plugin);
    auto* model=plugin.getModel("FourV2");
    if (!model || model->plugin!=&plugin) return 4;
    rack::plugin::plugins.push_back(&plugin);
    std::unique_ptr<Module> module(model->createModule());
    auto& m=*module;
    if (legacy) {
        json_t* old=m.toJson(); json_object_del(old,"data"); m.fromJson(old); json_decref(old);
    }
    json_t* data=m.dataToJson();
    const char* mode=json_string_value(json_object_get(data,"modulationMode"));
    if (!mode || std::strcmp(mode,legacy ? "legacy" : "additive")) return 5;
    json_decref(data);
#elif defined(FOUR_MODULE)
    using M=FourV2;
    std::unique_ptr<M> module(static_cast<M*>(modelFourV2->createModule()));
    auto& m=*module;
    m.setModulationMode(legacy ? four_v2::LEGACY_MODULATION : four_v2::ADDITIVE_MODULATION);
    auto& states=m.engineStates;
#else
    if (profile==2) {
        pm(audio,frames,inputs);
        std::printf("pm=%d input=%016llx\n",4*frames,(unsigned long long)inputs.hash);
        return std::fclose(audio)!=0;
    }
    four_v2::EngineState states[16];
#endif
#if defined(FOUR_MODULE) || defined(IMAGE)
    if (profile==2) return 2;
    m.outputs[0].channels=1;
    rack::engine::Module::ProcessArgs args={};
    auto set=[&](int i,float x){m.params[i].setValue(x);};
#endif
#ifndef IMAGE
    FILE* state=std::fopen((prefix+".state").c_str(),"wb");
    if (!state) return 3;
#endif
    unsigned widths=0, rateMask=0, transitions[16]={}, folds=0, modes=0;
    int last=-1;
    unsigned long long samples=0,nonzero=0;
    int rates[]={44100,48000,88200,96000,192000,32000};
    for (int f=0; f<frames; ++f) {
        const int r=profile ? (f>>17)%6 : 1;
        const int n=profile ? 1+((f>>11)*5)%16 : 1;
        const int tick=f%131072;
        const bool hold=!profile && f<4194304;
        int a;
        if (hold) a=f>>18;
        else if (tick<512) a=(tick%2 ? tick>>1 : tick>>5)&15; // all ordered pairs
        else if (tick<65536) a=int(word()%16);
        else a=(tick>>12)&15;
        if (last>=0) transitions[last]|=1u<<a;
        last=a;
        widths|=1u<<(n-1); rateMask|=1u<<r;
        inputs.add(n); inputs.add(rates[r]); inputs.add(a);
        float y[16];
        // Leave feedback running through long mutes and exact-zero master gain.
        const int mute=((f>>14)%5)-1;
        const float master=(f%65536<512) ? 0.f : 1.f;
#if defined(FOUR_MODULE) || defined(IMAGE)
        set(M::ALGORITHM_PARAM,float(a+1)); set(M::MASTER_PARAM,master);
        set(M::TUNE_PARAM,100.f*bipolar());
        set(M::PM_DEPTH_PARAM,hold ? 1.f : level());
        set(M::PM_DEPTH_CV_ATTEN_PARAM,hold ? 0.f : bipolar());
        set(M::EXT_PM_ATTEN_PARAM,hold ? 1.f : level());
        for (int i=0;i<4;++i) {
            int mode=int(word()%2), type=int(word()%3);
            modes|=1u<<mode; folds|=1u<<type;
            set(M::OP1_FREQ_MODE_PARAM+i,mode); set(M::OP1_FOLD_TYPE_PARAM+i,type);
            set(M::OP1_COARSE_PARAM+i,word()%2 ? float(word()%15) : 14.f*random01());
            set(M::OP1_FINE_PARAM+i,100.f*bipolar());
            set(M::OP1_OUTPUT_PARAM+i,i==mute ? 0.f : level());
            set(M::OP1_WARP_PARAM+i,warp()); set(M::OP1_FOLD_PARAM+i,fold());
            set(M::OP1_FEEDBACK_PARAM+i,hold ? 1.f : level());
            set(M::OP1_OUTPUT_CV_ATTEN_PARAM+i,i==mute ? 0.f : bipolar());
            set(M::OP1_WARP_CV_ATTEN_PARAM+i,bipolar());
            set(M::OP1_FOLD_CV_ATTEN_PARAM+i,bipolar());
            set(M::OP1_FEEDBACK_CV_ATTEN_PARAM+i,hold ? 0.f : bipolar());
        }
        for (auto& p:m.params) inputs.add(p.getValue());
        for (int i=0;i<M::INPUTS_LEN;++i) {
            auto& port=m.inputs[i];
            int widthsCV[]={0,1,3,n,16};
            int width=i ? widthsCV[(f/61+i)%5] : (n==1 && f%257==0 ? 0 : n);
            port.channels=width; inputs.add(port.getChannels());
            for (int l=0;l<width;++l) {
                float v=i ? voltage() : 12.f*bipolar();
                port.setVoltage(v,l); inputs.add(port.getVoltage(l));
            }
        }
        args.sampleRate=rates[r]; args.sampleTime=1.f/rates[r]; args.frame=f;
        m.process(args);
        if (m.outputs[0].getChannels()!=n) return 6;
        for (int l=0;l<n;++l) y[l]=m.outputs[0].getVoltage(l);
#else
        // Unlike the module, keep all lane states across sample-time changes.
        for (int l=0;l<n;++l) {
            four_v2::EngineParams p;
            p.algorithm=a; p.master=master; p.pmDepth=hold ? 1.f : level();
            p.baseFreq=word()%4 ? 30000.f*random01() : (word()%2 ? 0.f : 192000.f);
            for (int i=0;i<4;++i) {
                p.opFreqMode[i]=int(word()%2); p.opFoldType[i]=int(word()%3);
                modes|=1u<<p.opFreqMode[i]; folds|=1u<<p.opFoldType[i];
                p.opCoarse[i]=word()%2 ? float(word()%15) : 14.f*random01();
                // Keep the SDK driver's rounded stimulus even when auditing contraction off.
                p.opFine[i]=std::fma(.12f,random01(),.94f);
                p.opOutput[i]=i==mute ? 0.f : level();
                p.opFeedback[i]=hold ? 1.f : level();
                p.opWarp[i]=warp(); p.opFold[i]=fold();
            }
            float ext=word()%4 ? 4.f*bipolar() : 0.f;
            inputs.engine(p,ext);
            y[l]=four_v2::engine_process(states[l],p,1.f/rates[r],ext);
        }
#endif
        emit(audio,y,n);
        samples+=n;
        for (int l=0;l<n;++l) nonzero+=(bits(y[l])&0x7fffffffU)!=0;
#ifndef IMAGE
        float fields[16*11];
        for (int l=0;l<n;++l) {
            const auto& s=states[l];
            float* row=fields+11*l;
            for (int i=0;i<4;++i) {
                row[2*i]=s.ops[i].phase; row[2*i+1]=s.ops[i].prevOutput;
                if ((bits(row[2*i+1])&0x7fffffffU)>0x3f800000U) return 7;
            }
            row[8]=s.dcBlocker.prevInput; row[9]=s.dcBlocker.prevOutput; row[10]=s.dcBlocker.R;
        }
        emit(state,fields,11*n);
#endif
    }
#ifndef IMAGE
    if (std::fclose(state)) return 8;
#else
    module.reset(); rack::plugin::plugins.clear();
#endif
    if (std::fclose(audio)) return 8;
    int pairs=0;
    for (unsigned mask : transitions) for (int b=0;b<16;++b) pairs+=(mask>>b)&1;
    std::printf("frames=%d samples=%llu nonzero=%llu inputs=%016llx widths=%04x rates=%02x pairs=%d modes=%x folds=%x\n",
                frames,samples,nonzero,(unsigned long long)inputs.hash,widths,rateMask,pairs,modes,folds);
    if (!nonzero || folds!=7 || modes!=3) return 9;
    if ((profile || frames>4194816) && pairs!=256) return 9;
    if (profile && frames>=786432 && (widths!=65535 || rateMask!=63)) return 9;
}
