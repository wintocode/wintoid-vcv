// Focused Rack-linked regression executable; no window or widget construction.
#include <rack.hpp>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include "../src/FourV2/engine.h"

namespace four_v2 {
static EngineParams captured[16];
static float capturedExternal[16];
static int capturedCount = 0;
inline float capture_engine_process(EngineState& state, const EngineParams& p,
                                    float dt, float external = 0.f)
{
    if (capturedCount < 16) {
        captured[capturedCount] = p;
        capturedExternal[capturedCount++] = external;
    }
    return engine_process(state, p, dt, external);
}
}
#define engine_process capture_engine_process
#include "../src/FourV2/FourV2.cpp"
#undef engine_process

Plugin* pluginInstance = nullptr;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); std::exit(1); } } while (0)
#define NEAR(a,b) CHECK(std::fabs((a)-(b)) <= 1e-6f)

struct Json {
    json_t* p;
    explicit Json(json_t* p) : p(p) { CHECK(p); }
    ~Json() { json_decref(p); }
    Json(const Json&) = delete;
    Json& operator=(const Json&) = delete;
};
using ModulePtr = std::unique_ptr<FourV2>;
static ModulePtr makeModule() { return ModulePtr(static_cast<FourV2*>(modelFourV2->createModule())); }

struct CallbackProbe : FourV2 {
    int calls = 0;
    void dataFromJson(json_t*) override { ++calls; }
};

static void sdk_callback_and_identity()
{
    auto m = makeModule();
    CHECK(m->params.size() == 54 && m->inputs.size() == 19);
    CHECK(modelFourV2->slug == "FourV2");
    Json root(m->toJson());
    json_object_del(root.p, "data");
    CallbackProbe probe;
    probe.model = modelFourV2;
    probe.fromJson(root.p);
    CHECK(probe.calls == 0);
    json_object_set_new(root.p, "data", json_object());
    probe.fromJson(root.p);
    CHECK(probe.calls == 1);
    std::puts("PASS: SDK missing-data callback and frozen identity");
}

int main()
{
    rack::Context context;
    rack::contextSet(&context);
    context.engine = new rack::engine::Engine;
    context.history = new rack::history::State;
    rack::Plugin plugin;
    plugin.slug = "wintoid";
    plugin.version = "2.3.3";
    pluginInstance = &plugin;
    plugin.addModel(modelFourV2);
    rack::plugin::plugins.push_back(&plugin);
    sdk_callback_and_identity();
    rack::plugin::plugins.clear();
    // Context destroys its engine/history. Plugin owns the registered model.
    return 0;
}
