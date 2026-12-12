// Lab instrument for the Rack 2.6.6 SDK on macOS arm64, not part of a plugin.
// Rack loads the modules and cables, clocks the patch and times each module.
#include <rack.hpp>
#include <dlfcn.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
using namespace rack;

namespace {
constexpr int bins = 18; // three warm-up, then fifteen settled updates
struct Reading {
    int64_t frame;
    int index, block;
    float seconds[6];
    double average, peak;
    unsigned lanes[3], changes[3], differences[3], polarity[3], faults;
};

struct Monitor : Module {
    int rows = 0, width[3] = {};
    bool heavy = false;
    Module* pair[6] = {};
    Reading readings[bins] = {}, current = {};
    std::atomic<int> count{0};
    uint32_t prior[3][16] = {};
    int last = 0;

    Monitor() { config(0, 6, 0, 0); }
    void dataFromJson(json_t* data) override {
        auto widths = json_object_get(data, "widths");
        rows = json_array_size(widths);
        if (rows != 1 && rows != 3) std::exit(2);
        for (int r = 0; r < rows; ++r) {
            width[r] = json_integer_value(json_array_get(widths, r));
            if (width[r] < 1 || width[r] > 16) std::exit(2);
        }
        heavy = json_integer_value(json_object_get(data, "cv"));
    }
    void process(const ProcessArgs& a) override {
        for (int r = 0; r < rows; ++r) {
            auto& left = inputs[2*r];
            auto& right = inputs[2*r+1];
            // Merge and the output cables initially contain one channel.
            if (left.getChannels() != right.getChannels() || !left.getChannels() ||
                (a.frame >= 3 && left.getChannels() != width[r])) ++current.faults;
            for (int c = 0; c < left.getChannels(); ++c) {
                float x = left.getVoltage(c), y = right.getVoltage(c);
                uint32_t bits;
                std::memcpy(&bits, &x, 4);
                current.differences[r] += std::memcmp(&x, &y, 4) != 0 || !std::isfinite(x);
                current.changes[r] += bits != prior[r][c];
                prior[r][c] = bits;
                ++current.lanes[r];
            }
        }
        if (a.frame % 37 != 1) return; // one frame after a Rack meter sample
        if (heavy) for (int r = 0; r < rows; ++r) {
            float v = pair[2*r]->inputs[1].getVoltage();
            current.polarity[r] |= v > 1 ? 1 : v < -1 ? 2 : 0;
        }
        int idx = pair[0]->meterIndex();
        if (idx == last) return;
        int p = count.load(std::memory_order_relaxed);
        if (p >= bins) return;
        current.frame = a.frame;
        current.index = idx;
        current.block = APP->engine->getBlockFrames();
        current.average = APP->engine->getMeterAverage();
        current.peak = APP->engine->getMeterMax();
        for (int j = 0; j < 2*rows; ++j) {
            auto m = pair[j];
            if (m->meterIndex() != idx || m->meterLength() != 32 || m->isBypassed()) ++current.faults;
            current.seconds[j] = m->meterBuffer()[idx];
            int n = width[j/2];
            for (int i = 0; i < 19; ++i) {
                auto& in = m->inputs[i];
                int want = i == 0 ? (n == 1 ? 0 : n) : (heavy ? n : 0);
                if (in.getChannels() != want) ++current.faults;
                for (int c = 0; c < want; ++c) {
                    float v = in.getVoltage(c);
                    if (v != pair[j^1]->inputs[i].getVoltage(c) || !std::isfinite(v) ||
                        (i == 0 && std::abs(v - .04f*c) > 1e-5f) ||
                        (i > 0 && v != m->inputs[1].getVoltage(c))) ++current.faults;
                }
            }
        }
        readings[p] = current;
        count.store(p+1, std::memory_order_release);
        last = idx;
        current = {};
    }
};

struct MonitorModel : Model {
    MonitorModel() { slug = name = "Monitor"; }
    Module* createModule() override {
        auto m = new Monitor;
        m->model = this;
        return m;
    }
};

void load(Plugin& p, std::string dir, std::string slug) {
    p.path = dir + "/" + slug;
    auto root = json_load_file((p.path + "/plugin.json").c_str(), 0, nullptr);
    if (!root) std::exit(3);
    p.fromJson(root);
    if (p.slug != slug) std::exit(4);
    p.handle = dlopen((p.path + "/plugin.dylib").c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!p.handle) { std::fprintf(stderr, "%s\n", dlerror()); std::exit(5); }
    auto entry = reinterpret_cast<void(*)(Plugin*)>(dlsym(p.handle, "init"));
    if (!entry) std::exit(6);
    entry(&p);
    p.modulesFromJson(json_object_get(root, "modules"));
    json_decref(root);
    plugin::plugins.push_back(&p);
}
}

int main(int argc, char** argv) {
    if (argc != 4) return 1;
    rack::system::init();
    settings::headless = settings::cpuMeter = true;
    settings::threadCount = 1;
    settings::sampleRate = 48000;
    Plugin original, current, fundamental, monitor;
    rack::Context context;
    contextSet(&context);
    auto e = context.engine = new engine::Engine;
    e->setSampleRate(48000);
    load(original, argv[1], "wintoidOriginalCheck");
    load(current, argv[1], "wintoid");
    load(fundamental, argv[1], "Fundamental");
    monitor.slug = monitor.name = "FourObserver";
    monitor.version = "2.6.6";
    monitor.addModel(new MonitorModel);
    plugin::plugins.push_back(&monitor);
    auto patch = json_load_file(argv[2], 0, nullptr);
    if (!patch) return 7;
    e->fromJson(patch);
    if (e->getNumModules() != json_array_size(json_object_get(patch, "modules")) ||
        e->getNumCables() != json_array_size(json_object_get(patch, "cables"))) return 8;
    json_decref(patch);
    auto q = dynamic_cast<Monitor*>(e->getModule(90));
    if (!q || !q->rows || e->getMasterModule() || e->getSampleRate() != 48000) return 9;
    for (int j = 0; j < 2*q->rows; ++j) {
        auto m = q->pair[j] = e->getModule(j+1);
        if (!m || m->params.size() != 54 || m->inputs.size() != 19 || m->outputs.size() != 1) return 10;
        // On this ABI, two destructor slots precede Module::process. Check offset against nm.
        void** table = nullptr;
        std::memcpy(&table, static_cast<void*>(m), sizeof table);
        Dl_info info = {};
        if (!dladdr(table[2], &info)) return 11;
        auto data = m->dataToJson();
        auto mode = json_string_value(json_object_get(data, "modulationMode"));
        if (!mode) return 12;
        std::printf("IMAGE %d %s %s %s %lx %s", j+1, m->model->plugin->slug.c_str(),
            m->model->slug.c_str(), mode, (unsigned long)table[2] - (unsigned long)info.dli_fbase, info.dli_fname);
        for (auto& param : m->params) std::printf(" %.9g", param.getValue());
        std::printf("\n");
        json_decref(data);
    }
    int finish = std::atoi(argv[3]);
    if (finish < 1 || finish > bins) return 13;
    e->startFallbackThread();
    for (int i = 0; i < finish; ++i) {
        auto stop = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (q->count.load(std::memory_order_acquire) <= i) {
            if (std::chrono::steady_clock::now() > stop) return 14;
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        const auto& s = q->readings[i];
        for (int j = 0; j < q->rows; ++j) {
            std::printf("PAIR %d %d %lld %d %d %.12g %.12g %.9g %.9g %u %u %u %u %u\n",
                i+1, q->width[j], (long long)s.frame, s.index, s.block, s.seconds[2*j],
                s.seconds[2*j+1], s.average, s.peak, s.lanes[j], s.changes[j], s.differences[j], s.polarity[j], s.faults);
            if (s.faults || s.differences[j] || !s.changes[j] || s.polarity[j] != (q->heavy ? 3u : 0u) ||
                !(s.seconds[2*j] > 0 && s.seconds[2*j+1] > 0)) return 15;
        }
        std::fflush(stdout);
    }
}
