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

static void persistent_modes_and_old_restore()
{
    using namespace four_v2;
    Json old(json_load_file("fixtures/four_v2/legacy-module.vcvm", 0, nullptr));
    CHECK(!json_object_get(old.p, "data"));
    auto m = makeModule();
    CHECK(m->getModulationMode() == ADDITIVE_MODULATION);
    CHECK(m->modulationMode.is_lock_free());
    m->fromJson(old.p);
    CHECK(m->getModulationMode() == LEGACY_MODULATION);
    const char* variants[] = {"null", "[]", "\"bad\"", "{}",
        "{\"modulationMode\":null}", "{\"modulationMode\":12}",
        "{\"modulationMode\":\"unknown\"}", "{\"modulationMode\":\"Additive\"}",
        "{\"modulationMode\":\"additive\"}", "{\"modulationMode\":\"legacy\"}"};
    for (int i = 0; i < 10; ++i) {
        Json root(json_deep_copy(old.p));
        json_object_set_new(root.p, "data", json_loads(variants[i], 0, nullptr));
        m->setModulationMode(ADDITIVE_MODULATION);
        m->fromJson(root.p);
        const auto want = i == 8 ? ADDITIVE_MODULATION : LEGACY_MODULATION;
        CHECK(m->getModulationMode() == want);
        Json saved(m->toJson());
        CHECK(std::string(json_string_value(json_object_get(json_object_get(saved.p, "data"),
            "modulationMode"))) == (i == 8 ? "additive" : "legacy"));
        CHECK(json_equal(json_object_get(saved.p, "params"), json_object_get(old.p, "params")));
        m->setModulationMode(ADDITIVE_MODULATION);
        m->fromJson(old.p); // No data must override an already-Additive module.
        CHECK(m->getModulationMode() == LEGACY_MODULATION);
    }
    Json wrong(json_deep_copy(old.p));
    json_object_set_new(wrong.p, "model", json_string("Other"));
    m->setModulationMode(ADDITIVE_MODULATION);
    bool rejected = false;
    try { m->fromJson(wrong.p); } catch (rack::Exception&) { rejected = true; }
    CHECK(rejected && m->getModulationMode() == ADDITIVE_MODULATION);
    std::puts("PASS: explicit modes, repeated old/malformed restores, rejected restore");
}

static void mixed_modes_and_engine_lifecycle()
{
    using namespace four_v2;
    Json patch(json_object());
    json_t* modules = json_array();
    json_object_set_new(patch.p, "modules", modules);
    for (auto mode : {LEGACY_MODULATION, ADDITIVE_MODULATION}) {
        auto m = makeModule();
        m->setModulationMode(mode);
        m->params[FourV2::OP1_OUTPUT_PARAM].setValue(.37f);
        APP->engine->addModule(m.get());
        json_array_append_new(modules, APP->engine->moduleToJson(m.get()));
        APP->engine->removeModule(m.get());
    }
    for (size_t i = 0; i < 2; ++i) {
        auto m = makeModule();
        APP->engine->addModule(m.get());
        APP->engine->moduleFromJson(m.get(), json_array_get(modules, i));
        const auto mode = i == 0 ? LEGACY_MODULATION : ADDITIVE_MODULATION;
        CHECK(m->getModulationMode() == mode);
        NEAR(m->params[FourV2::OP1_OUTPUT_PARAM].getValue(), .37f);
        Json cloneData(APP->engine->moduleToJson(m.get()));
        Module::jsonStripIds(cloneData.p);
        auto clone = makeModule();
        clone->fromJson(cloneData.p);
        CHECK(clone->getModulationMode() == mode);
        NEAR(clone->params[FourV2::OP1_OUTPUT_PARAM].getValue(), .37f);
        APP->engine->resetModule(m.get());
        CHECK(m->getModulationMode() == mode);
        NEAR(m->params[FourV2::OP1_OUTPUT_PARAM].getValue(), 1.f);
        APP->engine->randomizeModule(m.get());
        CHECK(m->getModulationMode() == mode);
        APP->engine->bypassModule(m.get(), true);
        APP->engine->bypassModule(m.get(), false);
        CHECK(m->getModulationMode() == mode);
        m->clearRuntimeState();
        CHECK(m->getModulationMode() == mode);
        APP->engine->removeModule(m.get());
    }
    // The full old patch's modules also pass through actual engine restoration.
    Json oldPatch(json_load_file("fixtures/four_v2/legacy-patch.vcv", 0, nullptr));
    json_t* oldModules = json_object_get(oldPatch.p, "modules");
    CHECK(json_array_size(oldModules) == 2);
    for (size_t i = 0; i < 2; ++i) {
        auto m = makeModule();
        APP->engine->addModule(m.get());
        APP->engine->moduleFromJson(m.get(), json_array_get(oldModules, i));
        CHECK(m->getModulationMode() == LEGACY_MODULATION);
        APP->engine->removeModule(m.get());
    }
    std::puts("PASS: mixed modes, clone-style JSON, engine Initialize/Randomize/bypass");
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
    auto* other = new rack::Model;
    other->slug = "Other";
    plugin.addModel(other);
    rack::plugin::plugins.push_back(&plugin);
    sdk_callback_and_identity();
    persistent_modes_and_old_restore();
    mixed_modes_and_engine_lifecycle();
    rack::plugin::plugins.clear();
    // Context destroys its engine/history. Plugin owns the registered model.
    return 0;
}
