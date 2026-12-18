// Focused Rack-linked regression executable; no window or module panel required.
#include <rack.hpp>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <limits>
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

static void coarse_restore()
{
    using namespace four_v2;
    auto m = makeModule();
    const char* labels[] = {"4:1","3:1","2:1","3:2","4:3","1:1","3:4","2:3",
                            "1:2","1:3","1:4","1:5","1:6","1:7","1:8"};
    Json old(m->toJson());
    json_object_del(old.p, "data");
    auto* entries = json_object_get(old.p, "params");
    auto set = [&](int id, float value) {
        auto* entry = json_array_get(entries, id);
        CHECK(json_integer_value(json_object_get(entry, "id")) == id);
        json_object_set_new(entry, "value", json_real(value));
    };
    for (int k = 0; k < 15; ++k) {
        for (float offset : {-.49f, 0.f, .49f, .5f}) {
            if (k + offset < 0 || k + offset > 14) continue;
            set(6, k + offset);
            m->fromJson(old.p);
            CHECK(strcmp(ratio_label(m->params[6].getValue()), labels[k + (offset == .5f)]) == 0);
        }
    }
    set(6, 14); set(7, 5.123f); set(8, 0); set(9, 7);
    set(FourV2::OP2_FREQ_MODE_PARAM, 1);
    set(FourV2::OP4_FREQ_MODE_PARAM, 1);
    set(11, 37);
    for (bool data : {false, true}) {
        if (data) json_object_set_new(old.p, "data", json_pack("{s:s,s:[i]}",
            "modulationMode", "additive", "randomizationDisabled", 6));
        m->fromJson(old.p);
        CHECK(m->getModulationMode() == (data ? ADDITIVE_MODULATION : LEGACY_MODULATION));
        CHECK(m->getParamQuantity(6)->randomizeEnabled == !data);
        Json saved(m->toJson());
        CHECK(json_integer_value(json_object_get(json_object_get(saved.p, "data"), "coarseMappingVersion")) == 2);
        for (int pass = 0; pass < 3; ++pass) {
            if (pass) m->fromJson(saved.p);
            CHECK(m->params[6].getValue() == 0.f && m->params[8].getValue() == 196.f/26.f);
            CHECK(m->params[7].getValue() == 5.123f && m->params[9].getValue() == 7.f);
            CHECK(m->params[11].getValue() == 37.f);
            CHECK(fixed_frequency(m->params[7].getValue(), 37) == fixed_frequency(5.123f, 37));
        }
    }
    json_array_remove(entries, 6);
    m->params[6].setValue(12.25f);
    m->fromJson(old.p);
    CHECK(m->params[6].getValue() == 12.25f);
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
        Json data(json_loads(variants[i], JSON_DECODE_ANY, nullptr));
        CHECK(json_object_set(root.p, "data", data.p) == 0);
        m->setModulationMode(ADDITIVE_MODULATION);
        m->fromJson(root.p);
        const auto want = i == 8 ? ADDITIVE_MODULATION : LEGACY_MODULATION;
        CHECK(m->getModulationMode() == want);
        Json saved(m->toJson());
        CHECK(std::string(json_string_value(json_object_get(json_object_get(saved.p, "data"),
            "modulationMode"))) == (i == 8 ? "additive" : "legacy"));
        Json expected(json_deep_copy(json_object_get(old.p, "params")));
        for (int id = 6; id <= 9; ++id)
            json_object_set_new(json_array_get(expected.p, id), "value", json_real(126.f/26.f));
        CHECK(json_equal(json_object_get(saved.p, "params"), expected.p));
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
    const ModulationMode modes[] = {LEGACY_MODULATION, ADDITIVE_MODULATION};
    const float levels[] = {.37f, .63f};
    ModulePtr originals[] = {makeModule(), makeModule()};
    for (size_t i = 0; i < 2; ++i) {
        originals[i]->setModulationMode(modes[i]);
        originals[i]->params[FourV2::OP1_OUTPUT_PARAM].setValue(levels[i]);
        APP->engine->addModule(originals[i].get());
    }
    // Both source instances coexist before either is saved or inspected.
    for (size_t i = 0; i < 2; ++i) {
        CHECK(originals[i]->getModulationMode() == modes[i]);
        json_array_append_new(modules, APP->engine->moduleToJson(originals[i].get()));
    }
    for (auto& m : originals) {
        APP->engine->removeModule(m.get());
        m.reset();
    }
    ModulePtr restored[] = {makeModule(), makeModule()};
    for (size_t i = 0; i < 2; ++i) {
        APP->engine->addModule(restored[i].get());
        APP->engine->moduleFromJson(restored[i].get(), json_array_get(modules, i));
    }
    // Restore both before checking either: a shared mode must fail here too.
    for (size_t i = 0; i < 2; ++i) {
        CHECK(restored[i]->getModulationMode() == modes[i]);
        NEAR(restored[i]->params[FourV2::OP1_OUTPUT_PARAM].getValue(), levels[i]);
    }
    for (size_t i = 0; i < 2; ++i) {
        auto& m = restored[i];
        const auto mode = modes[i];
        Json cloneData(APP->engine->moduleToJson(m.get()));
        Module::jsonStripIds(cloneData.p);
        auto clone = makeModule();
        clone->fromJson(cloneData.p);
        CHECK(clone->getModulationMode() == mode);
        NEAR(clone->params[FourV2::OP1_OUTPUT_PARAM].getValue(), levels[i]);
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

// Numeric IDs are frozen independently of the production destination arrays.
static const int knobIds[17] = {14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,2};
static const int depthIds[17] = {38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,3};
static const int cvIds[17] = {3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,1};

static float& destination(four_v2::EngineParams& p, int d)
{
    if (d < 4) return p.opOutput[d];
    if (d < 8) return p.opWarp[d-4];
    if (d < 12) return p.opFold[d-8];
    if (d < 16) return p.opFeedback[d-12];
    return p.pmDepth;
}

static void tick(FourV2& m, float rate = 48000.f)
{
    four_v2::capturedCount = 0;
    // Simulate cable bookkeeping; Port::setChannels() cannot connect a port.
    m.outputs[0].channels = 1;
    Module::ProcessArgs args{rate, 1.f / rate, 0};
    m.process(args);
}

// Frozen pre-feature composition from 90d5ac3, intentionally independent of
// both current helpers. Its direct numeric expectations remain in the DSP suite.
static float legacy_reference(float base, float cv, float a, bool connected)
{
    base = fmaxf(0.f, fminf(1.f, std::isfinite(base) ? base : 0.f));
    if (!connected) return base;
    cv = std::isfinite(cv) ? cv : 0.f;
    a = fmaxf(-1.f, fminf(1.f, std::isfinite(a) ? a : 0.f));
    const float normalized = fmaxf(-1.f, fminf(1.f, cv / 10.f));
    const float excursion = fabsf(a);
    const float low = fminf(0.f, base - excursion);
    const float high = fmaxf(1.f, base + excursion);
    const float raw = base + normalized * a;
    const float result = (raw - low) / (high - low);
    return fmaxf(0.f, fminf(1.f, std::isfinite(result) ? result : base));
}

static float broadcast_reference(Input& in, int lane)
{
    const int n = in.getChannels();
    if (n == 0) return 0;
    const float v = in.getVoltage(lane < n ? lane : 0);
    return std::isfinite(v) ? v : 0.f;
}

static void composed_parameters()
{
    using namespace four_v2;
    for (auto mode : {LEGACY_MODULATION, ADDITIVE_MODULATION}) {
        auto m = makeModule();
        m->setModulationMode(mode);
        m->inputs[0].channels = 16;
        m->inputs[2].channels = 2;
        m->inputs[2].setVoltage(-5.f, 0);
        m->inputs[2].setVoltage(3.f, 1);
        m->params[5].setValue(.7f);
        for (int scenario = 0; scenario < 6; ++scenario) {
            for (int d = 0; d < 17; ++d) {
                const float base = .1f + .04f * d;
                const float a = scenario == 4 ? .25f : (d % 2 ? -.75f : .75f);
                m->params[knobIds[d]].setValue(base);
                m->params[depthIds[d]].setValue(a);
                auto& in = m->inputs[cvIds[d]];
                in.channels = scenario == 1 ? 0 : 2;
                in.setVoltage(scenario == 0 ? 0.f : (scenario == 4 ? 20.f : 5.f + d), 0);
                in.setVoltage(-7.f - d, 1);
                if (scenario == 5) {
                    m->params[knobIds[d]].setValue(NAN);
                    m->params[depthIds[d]].setValue(NAN);
                    in.setVoltage(INFINITY, 0);
                }
            }
            tick(*m);
            CHECK(capturedCount == 16);
            for (int lane = 0; lane < 16; ++lane) {
                for (int d = 0; d < 17; ++d) {
                    const float fallback = (d == 0 || d == 16) ? 1.f : 0.f;
                    const float b = scenario == 5 ? fallback : .1f + .04f * d;
                    const float a = scenario == 5 ? 0.f : (scenario == 4 ? .25f : (d % 2 ? -.75f : .75f));
                    auto& in = m->inputs[cvIds[d]];
                    const float v = broadcast_reference(in, lane);
                    const float expected = mode == LEGACY_MODULATION
                        ? legacy_reference(b, v, a, in.isConnected())
                        : (float)fmax(0., fmin(1., (double)b + (in.isConnected() ? (double)v * a / 10. : 0.)));
                    NEAR(destination(captured[lane], d), expected);
                }
                NEAR(capturedExternal[lane], (lane == 1 ? 3.f : -5.f) * .7f * .1f);
            }
        }
    }
    std::puts("PASS: all 17 composed controls, both modes, finite guards and signed external PM");
}

static four_v2::EngineParams reference_params(FourV2& m, int lane)
{
    four_v2::EngineParams p;
    p.algorithm = (int)m.params[0].getValue() - 1;
    p.baseFreq = 261.63f * exp2f(broadcast_reference(m.inputs[0], lane));
    p.master = m.params[4].getValue();
    for (int op = 0; op < 4; ++op) {
        p.opCoarse[op] = m.params[6 + op].getValue();
        p.opFine[op] = exp2f(m.params[10 + op].getValue() / 1200.f);
        p.opFreqMode[op] = (int)m.params[30 + op].getValue();
        p.opFoldType[op] = (int)m.params[34 + op].getValue();
    }
    for (int d = 0; d < 17; ++d) {
        auto& in = m.inputs[cvIds[d]];
        destination(p, d) = legacy_reference(m.params[knobIds[d]].getValue(),
            broadcast_reference(in, lane), m.params[depthIds[d]].getValue(), in.isConnected());
    }
    return p;
}

static void legacy_sample_equivalence()
{
    Json old(json_load_file("fixtures/four_v2/legacy-module.vcvm", 0, nullptr));
    for (float rate : {44100.f, 48000.f, 96000.f, 192000.f})
        for (int algo = 1; algo <= 16; ++algo) {
            auto m = makeModule();
            m->fromJson(old.p);
            m->params[0].setValue((float)algo);
            m->params[5].setValue(.6f);
            for (int op = 0; op < 4; ++op) {
                m->params[6 + op].setValue(5.f + op);
                m->params[10 + op].setValue((op - 1) * 17.f);
                m->params[30 + op].setValue(op % 2);
                m->params[34 + op].setValue(op % 3);
            }
            four_v2::EngineState reference[16];
            int previous = 0;
            for (int channels : {1,16,4,1}) {
                m->inputs[0].channels = channels;
                for (int l = 0; l < channels; ++l) m->inputs[0].setVoltage(l * .1f, l);
                for (int l = std::min(previous, channels); l < std::max(previous, channels); ++l)
                    four_v2::reset(reference[l]);
                previous = channels;
                for (int sample = 0; sample < 96; ++sample) {
                    for (int d = 0; d < 17; ++d) {
                        m->params[knobIds[d]].setValue(.1f + .04f * d);
                        m->params[depthIds[d]].setValue(d % 2 ? -.7f : .8f);
                        auto& in = m->inputs[cvIds[d]];
                        in.channels = sample < 8 ? 0 : (d % 2 ? 1 : 2);
                        const float phase = (float)sample / 96.f;
                        const float signals[] = {0, 10.f * phase, 10.f * sinf(6.2831853f * phase),
                            20.f * (phase < .5f ? phase : 1.f - phase),
                            sample % 3 ? -15.f : 20.f, 8.f * sinf(sample * 2.31f)};
                        for (int l = 0; l < 2; ++l)
                            in.setVoltage(signals[(d + sample / 16) % 6] * (l ? -.6f : 1.f), l);
                    }
                    m->inputs[2].channels = 2;
                    m->inputs[2].setVoltage(5.f * sinf(sample * .37f), 0);
                    m->inputs[2].setVoltage(-3.f, 1);
                    tick(*m, rate);
                    CHECK(m->getModulationMode() == four_v2::LEGACY_MODULATION);
                    CHECK(m->outputs[0].getChannels() == channels);
                    for (int lane = 0; lane < channels; ++lane) {
                        auto expected = reference_params(*m, lane);
                        for (int d = 0; d < 17; ++d)
                            CHECK(destination(four_v2::captured[lane], d) == destination(expected, d));
                        const float external = broadcast_reference(m->inputs[2], lane) * .6f * .1f;
                        const float volts = four_v2::engine_process(reference[lane], expected, 1.f / rate, external) * 5.f;
                        CHECK(m->outputs[0].getVoltage(lane) == volts);
                    }
                }
            }
        }
    std::puts("PASS: exact Legacy samples, 16 algorithms, four rates, 1/16/4/1 lanes and short CV broadcast");
}

static void additive_silence_and_zero_cv_audio()
{
    auto m = makeModule();
    m->params[14].setValue(0);
    m->params[38].setValue(1);
    m->inputs[3].channels = 1;
    for (int i = 0; i < 1024; ++i) {
        tick(*m);
        CHECK(m->outputs[0].getVoltage() == 0);
    }
    float peak = 0;
    m->inputs[3].setVoltage(10);
    for (int i = 0; i < 1024; ++i) {
        tick(*m);
        peak = fmaxf(peak, fabsf(m->outputs[0].getVoltage()));
    }
    CHECK(peak > 1.f);
    m->inputs[3].setVoltage(0);
    // Unchanged ~7.6 Hz DC-blocker release: 1 second settles below 1 uV.
    for (int i = 0; i < 48000; ++i) tick(*m);
    CHECK(fabsf(m->outputs[0].getVoltage()) < 1e-6f);
    auto a = makeModule();
    auto b = makeModule();
    for (int d = 0; d < 17; ++d) {
        a->params[knobIds[d]].setValue(.2f + d * .02f);
        b->params[knobIds[d]].setValue(.2f + d * .02f);
        a->inputs[cvIds[d]].channels = 1;
    }
    for (int i = 0; i < 4096; ++i) {
        for (int d = 0; d < 17; ++d)
            a->params[depthIds[d]].setValue(sinf(i * .03f + d));
        tick(*a); tick(*b);
        CHECK(a->outputs[0].getVoltage() == b->outputs[0].getVoltage());
    }
    // Fast finite CV remains audio-rate; no GUI-rate observation is involved.
    for (int i = 0; i < 1024; ++i) {
        for (int d = 0; d < 17; ++d) a->inputs[cvIds[d]].setVoltage(20.f * sinf(i * 2.3f + d));
        tick(*a);
        CHECK(std::isfinite(a->outputs[0].getVoltage()));
        for (int d = 0; d < 17; ++d) {
            const float value = destination(four_v2::captured[0], d);
            CHECK(value >= 0.f && value <= 1.f);
        }
    }
    std::puts("PASS: inactive envelope silence, active envelope sound, zero-CV depth/cable audio identity and audio-rate CV");
}

static void checkRandomizationClicks(ui::MenuOverlay& overlay, Menu* menu)
{
    overlay.addChild(menu);
    for (auto* child : menu->children) {
        auto* item = dynamic_cast<MenuItem*>(child);
        if (!item) continue;
        if (auto* submenu = item->createChildMenu()) {
            checkRandomizationClicks(overlay, submenu);
            continue;
        }
        // Rack pre-consumes ordinary clicks and deletes the entire overlay unless unconsumed.
        item->doAction();
        CHECK(!overlay.requestedDelete);
        item->doAction();
        CHECK(!overlay.requestedDelete);
    }
}

static void selective_randomisation()
{
    auto m = makeModule();
    APP->engine->addModule(m.get());
    APP->history->clear();
    auto enabled = [&](int id) { return m->getParamQuantity(id)->randomizeEnabled; };
    const auto& all = m->randomizable;
    CHECK(all.size() == 54);
    for (int id = 0; id < FourV2::PARAMS_LEN; ++id) {
        CHECK(enabled(id));
        CHECK(std::count(all.begin(), all.end(), id) == 1);
    }
    {
        ui::MenuOverlay overlay;
        auto* root = new Menu;
        addRandomizationSettings(root, m.get());
        checkRandomizationClicks(overlay, root);
        widget::EventContext click;
        event::Button outside;
        outside.context = &click;
        outside.pos = math::Vec(-1, -1);
        outside.button = GLFW_MOUSE_BUTTON_LEFT;
        outside.action = GLFW_PRESS;
        overlay.onButton(outside);
        CHECK(overlay.requestedDelete);
        overlay.requestedDelete = false;
        auto* ordinary = createMenuItem("Ordinary action", "", []() {});
        root->addChild(ordinary);
        ordinary->doAction();
        CHECK(overlay.requestedDelete);
        setRandomization(m.get(), all, true);
        APP->history->clear();
    }
    Menu settings;
    addRandomizationSettings(&settings, m.get());
    auto entry = settings.children.begin();
    auto* enableAll = dynamic_cast<MenuItem*>(*entry++);
    auto* disableAll = dynamic_cast<MenuItem*>(*entry++);
    CHECK(enableAll && enableAll->text == "Enable all");
    CHECK(disableAll && disableAll->text == "Disable all");
    CHECK(dynamic_cast<MenuSeparator*>(*entry++));
    std::unique_ptr<Menu> operators;
    for (int group = 0; group <= 4; ++group) {
        if (group == 1) {
            auto* combined = dynamic_cast<MenuItem*>(*entry++);
            CHECK(combined && combined->text == "All operators");
            operators.reset(combined->createChildMenu());
        }
        const auto& ids = m->randomizationGroups[group];
        CHECK(ids.size() == (group ? 12 : 6));
        auto* heading = dynamic_cast<MenuItem*>(*entry++);
        CHECK(heading && heading->text == (group ? "OP" + std::to_string(group) : "General"));
        std::unique_ptr<Menu> child(heading->createChildMenu());
        std::vector<MenuItem*> items;
        for (auto* widget : child->children) {
            if (auto* item = dynamic_cast<MenuItem*>(widget)) items.push_back(item);
        }
        CHECK(items.size() == ids.size() + 2);
        if (group == 1) {
            CHECK(operators->children.size() == child->children.size());
            auto it = operators->children.begin();
            for (auto* widget : child->children) {
                auto* peer = dynamic_cast<MenuItem*>(*it++);
                auto* item = dynamic_cast<MenuItem*>(widget);
                CHECK(item ? peer && peer->text == item->text : !peer);
            }
        }
        for (size_t i = 0; i < ids.size(); ++i) {
            const std::string prefix = group ? "Op " + std::to_string(group) + " " : "";
            CHECK(prefix + items[i + 2]->text == m->getParamQuantity(ids[i])->name);
            auto* toggle = dynamic_cast<RandomizationMenuItem*>(items[i + 2]);
            CHECK(toggle && toggle->marker() == CHECKMARK_STRING);
            toggle->doAction();
            CHECK(!enabled(ids[i]));
            CHECK(toggle->marker().empty());
            APP->history->undo();
            CHECK(toggle->marker() == CHECKMARK_STRING);
        }
        items[1]->onAction(event::Action{});
        for (int id : all)
            CHECK(enabled(id) != (id < 6 ? group == 0 : group == 1 + (id - 6) % 4));
        APP->history->undo();
        for (int id : all) CHECK(enabled(id));
        APP->history->redo();
        for (int id : ids) CHECK(!enabled(id));
        items[0]->onAction(event::Action{});
    }
    auto* opEnable = dynamic_cast<MenuItem*>(operators->children.front());
    auto* opDisable = dynamic_cast<MenuItem*>(*std::next(operators->children.begin()));
    opDisable->onAction(event::Action{});
    for (int id : all) CHECK(enabled(id) == (id < 6));
    APP->history->undo();
    for (int id : all) CHECK(enabled(id));
    setRandomization(m.get(), {FourV2::TUNE_PARAM, FourV2::OP2_WARP_PARAM}, false);
    opEnable->onAction(event::Action{});
    for (int id : all) CHECK(enabled(id) == (id != FourV2::TUNE_PARAM));
    APP->history->undo();
    CHECK(!enabled(FourV2::OP2_WARP_PARAM));
    disableAll->onAction(event::Action{});
    size_t row = 0;
    for (auto* widget : operators->children) {
        auto* item = dynamic_cast<RandomizationMenuItem*>(widget);
        if (!item || item->action != RandomizationMenuItem::Toggle) continue;
        const int base = m->randomizationGroups[1][row++];
        CHECK(item->marker().empty());
        item->onAction(event::Action{});
        for (int id : all) CHECK(enabled(id) == (id >= base && id < base + 4));
        CHECK(item->marker() == CHECKMARK_STRING);
        item->onAction(event::Action{});
        for (int id : all) CHECK(!enabled(id));
        setRandomization(m.get(), {base + 1, base + 3}, true);
        CHECK(item->marker() == "–");
        item->onAction(event::Action{});
        CHECK(item->marker() == CHECKMARK_STRING);
        APP->history->undo();
        for (int id : all) CHECK(enabled(id) == (id == base + 1 || id == base + 3));
        APP->history->redo();
        CHECK(item->marker() == CHECKMARK_STRING);
        item->onAction(event::Action{});
    }
    CHECK(row == 12);
    enableAll->onAction(event::Action{});
    APP->history->clear();
    disableAll->onAction(event::Action{});
    disableAll->onAction(event::Action{});
    CHECK(APP->history->actions.size() == 1);
    APP->engine->resetModule(m.get());
    float before[FourV2::PARAMS_LEN];
    for (int id : all) before[id] = m->params[id].getValue();
    APP->engine->randomizeModule(m.get());
    for (int id : all) {
        CHECK(!enabled(id));
        CHECK(before[id] == m->params[id].getValue());
    }
    enableAll->onAction(event::Action{});
    CHECK(APP->history->actions.size() == 2);
    APP->history->undo();
    for (int id : all) CHECK(!enabled(id));
    APP->history->undo();
    for (int id : all) CHECK(enabled(id));
    APP->history->redo();
    for (int id : all) CHECK(!enabled(id));

    // Exercise each checkmark in isolation, including Coarse versus Fine.
    for (int target : all) {
        setRandomization(m.get(), {target}, true);
        bool changed = false;
        for (int i = 0; i < 32; ++i) {
            APP->engine->randomizeModule(m.get());
            for (int id : all) {
                CHECK(enabled(id) == (id == target));
                if (id != target) CHECK(before[id] == m->params[id].getValue());
            }
            changed |= before[target] != m->params[target].getValue();
        }
        CHECK(changed);
        before[target] = m->params[target].getValue();
        APP->history->undo();
        CHECK(!enabled(target));
        CHECK(before[target] == m->params[target].getValue());
    }
    setRandomization(m.get(), {FourV2::OP1_FINE_PARAM}, true);
    enableAll->onAction(event::Action{});
    APP->history->undo();
    for (int id : all) CHECK(enabled(id) == (id == FourV2::OP1_FINE_PARAM));
    // Mirror ModuleWidget::randomizeAction using Rack's actual snapshot history.
    auto* action = new history::ModuleChange;
    action->moduleId = m->id;
    action->oldModuleJ = APP->engine->moduleToJson(m.get());
    APP->engine->randomizeModule(m.get());
    action->newModuleJ = APP->engine->moduleToJson(m.get());
    APP->history->push(action);
    const float fine = m->params[FourV2::OP1_FINE_PARAM].getValue();
    APP->history->undo();
    for (int id : all) {
        CHECK(enabled(id) == (id == FourV2::OP1_FINE_PARAM));
        CHECK(m->params[id].getValue() == before[id]);
    }
    APP->history->redo();
    for (int id : all) {
        CHECK(enabled(id) == (id == FourV2::OP1_FINE_PARAM));
        CHECK(m->params[id].getValue() == (enabled(id) ? fine : before[id]));
    }
    Json saved(APP->engine->moduleToJson(m.get()));
    Module::jsonStripIds(saved.p);
    auto clone = makeModule();
    clone->fromJson(saved.p);
    for (int id : all) CHECK(clone->getParamQuantity(id)->randomizeEnabled == enabled(id));
    auto* data = json_object_get(saved.p, "data");
    CHECK(json_array_size(json_object_get(data, "randomizationDisabled")) == 53);
    json_object_set_new(data, "randomizationDisabled", json_pack("[iiis]", -1, 999, 1, "2"));
    clone->fromJson(saved.p);
    for (int id : all) CHECK(clone->getParamQuantity(id)->randomizeEnabled == (id != 1));
    json_object_set_new(data, "randomizationDisabled", json_true());
    for (int i = 0; i < 3; ++i) {
        setRandomization(m.get(), all, false);
        if (i == 1) json_object_del(data, "randomizationDisabled");
        if (i == 2) json_object_del(saved.p, "data");
        APP->engine->moduleFromJson(m.get(), saved.p);
        for (int id : all) CHECK(enabled(id));
    }
    for (int mode : {0, 1}) {
        APP->engine->resetModule(m.get());
        CHECK(four_v2::ratio_value(m->params[6].getValue()) == 1.f);
        setRandomization(m.get(), all, false);
        setRandomization(m.get(), {6}, true);
        m->params[FourV2::OP1_FREQ_MODE_PARAM].setValue(mode);
        m->params[6].setValue(14.f);
        Json old(m->toJson());
        json_object_del(json_object_get(old.p, "data"), "coarseMappingVersion");
        APP->engine->moduleFromJson(m.get(), old.p);
        CHECK(m->params[6].getValue() == (mode ? 14.f : 0.f));
        for (int id : all) {
            CHECK(enabled(id) == (id == 6));
            before[id] = m->params[id].getValue();
        }
        auto* change = new history::ModuleChange;
        change->moduleId = m->id;
        change->oldModuleJ = APP->engine->moduleToJson(m.get());
        bool changed = false;
        for (int i = 0; i < 32; ++i) {
            APP->engine->randomizeModule(m.get());
            float raw = m->params[6].getValue();
            CHECK(raw >= 0 && raw <= 14);
            changed |= raw != before[6];
            for (int id : all) if (id != 6) CHECK(m->params[id].getValue() == before[id]);
        }
        CHECK(changed);
        float after = m->params[6].getValue();
        change->newModuleJ = APP->engine->moduleToJson(m.get());
        APP->history->push(change);
        for (bool redo : {false, true}) {
            if (redo) APP->history->redo(); else APP->history->undo();
            for (int id : all) {
                CHECK(enabled(id) == (id == 6));
                CHECK(m->params[id].getValue() == (redo && id == 6 ? after : before[id]));
            }
        }
    }
    APP->history->clear();
    APP->engine->removeModule(m.get());
    std::puts("PASS: selective randomisation, Initialize, history, clone and legacy restores");
}

static void algorithm_menu_history()
{
    auto m = makeModule();
    APP->engine->addModule(m.get());
    APP->history->clear();
    auto check = [&](int number) {
        CHECK(m->params[FourV2::ALGORITHM_PARAM].getValue() == number);
        CHECK(fourV2AlgorithmIndex(m.get()) == number - 1);
    };
    for (int number = 1; number <= 16; ++number) {
        setFourV2AlgorithmWithHistory(m.get(), number - 1);
        check(number);
        setFourV2AlgorithmWithHistory(m.get(), number - 1);
        CHECK(APP->history->actions.size() == size_t(number - 1));
        if (number > 1) {
            APP->history->undo();
            check(number - 1);
            APP->history->redo();
            check(number);
        }
    }
    APP->engine->removeModule(m.get());
    APP->history->clear();
    std::puts("PASS: algorithm numbering, shared diagram/menu index, no-op and Rack undo/redo");
}

static void mode_only_history()
{
    using namespace four_v2;
    APP->history->clear();
    auto m = makeModule();
    APP->engine->addModule(m.get());
    tick(*m);
    const float phase = m->engineStates[0].ops[0].phase;
    CHECK(!setFourV2ModulationModeWithHistory(nullptr, LEGACY_MODULATION));
    CHECK(!setFourV2ModulationModeWithHistory(m.get(), ADDITIVE_MODULATION));
    CHECK(APP->history->actions.empty());
    CHECK(setFourV2ModulationModeWithHistory(m.get(), LEGACY_MODULATION));
    CHECK(m->getModulationMode() == LEGACY_MODULATION);
    CHECK(m->engineStates[0].ops[0].phase == phase);
    CHECK(APP->history->actions.size() == 1);
    CHECK(!setFourV2ModulationModeWithHistory(m.get(), LEGACY_MODULATION));
    CHECK(APP->history->actions.size() == 1);
    m->params[6].setValue(9.f);
    APP->history->undo();
    CHECK(m->getModulationMode() == ADDITIVE_MODULATION);
    NEAR(m->params[6].getValue(), 9.f);
    CHECK(m->engineStates[0].ops[0].phase == phase);
    APP->history->redo();
    CHECK(m->getModulationMode() == LEGACY_MODULATION);
    NEAR(m->params[6].getValue(), 9.f);
    auto* action = dynamic_cast<FourV2ModulationModeChange*>(APP->history->actions.back());
    CHECK(action);
    const int64_t id = m->id;
    APP->engine->removeModule(m.get());
    m.reset();
    action->undo(); action->redo(); // No stale pointer when the module is gone.
    auto restored = makeModule();
    restored->id = id;
    APP->engine->addModule(restored.get());
    action->redo();
    CHECK(restored->getModulationMode() == LEGACY_MODULATION);
    action->undo();
    CHECK(restored->getModulationMode() == ADDITIVE_MODULATION);
    APP->engine->removeModule(restored.get());
    Module other;
    other.id = id;
    APP->engine->addModule(&other);
    action->redo(); action->undo(); // Wrong module type with the same ID is safe.
    APP->engine->removeModule(&other);
    APP->history->clear();
    std::puts("PASS: explicit mode-only history, no-op selection, phase preservation and removed/restored module safety");
}

static std::string precise_hz(float hz)
{
    char text[64];
    std::snprintf(text, sizeof(text), "%.*g", std::numeric_limits<float>::max_digits10,
                  static_cast<double>(hz));
    return text;
}

static ParamQuantity* fixed_quantity(FourV2& m, int op, float fine)
{
    m.params[FourV2::OP1_FREQ_MODE_PARAM + op].setValue(four_v2::FIXED_MODE);
    m.params[FourV2::OP1_FINE_PARAM + op].setValue(fine);
    auto* q = m.getParamQuantity(FourV2::OP1_COARSE_PARAM + op);
    q->smoothEnabled = false; // Inspect the actual setter result immediately.
    return q;
}

static void numeric_quantity_extremes_with_fine()
{
    const float max = std::numeric_limits<float>::max();
    const float targets[] = {max, std::nextafter(max, 0.f), 3.28241755e38f, max / 2.f};
    for (auto mode : {four_v2::LEGACY_MODULATION, four_v2::ADDITIVE_MODULATION}) {
        auto m = makeModule();
        m->setModulationMode(mode);
        for (int op = 0; op < 4; ++op)
            for (float fine : {-100.f, -50.f, -1.f, 0.f, 50.f, 100.f}) {
                auto* q = fixed_quantity(*m, op, fine);
                for (float target : targets) {
                    q->setValue(5.123f);
                    q->setDisplayValueString(precise_hz(target));
                    CHECK(q->getValue() == 14.f);
                    CHECK(m->params[FourV2::OP1_COARSE_PARAM + op].getValue() == 14.f);
                    CHECK(std::isfinite(four_v2::fixed_frequency(q->getValue(), fine)));
                    CHECK(m->params[FourV2::OP1_FINE_PARAM + op].getValue() == fine);
                    CHECK(m->getModulationMode() == mode);
                }
                q->setValue(5.123f);
                const float before = q->getValue();
                q->setDisplayValueString("1e999");
                CHECK(q->getValue() == before);
            }
    }
    std::puts("PASS: existing numeric quantity at max/next-down/B123/half-max Hz, all operators and nonzero Fine");
}

static void fixed_note_quantities_match_numeric_entry()
{
    const char* notes[] = {"C2", "C4", "A4", "D#5", "Eb5", "C-1", "B#3", "Cb4",
                           "C-10", "C20", "C-4", "B123", " \teb5\n"};
    for (auto mode : {four_v2::LEGACY_MODULATION, four_v2::ADDITIVE_MODULATION}) {
        auto m = makeModule();
        m->setModulationMode(mode);
        for (int op = 0; op < 4; ++op)
            for (float fine : {-100.f, -50.f, -1.f, 0.f, 50.f, 100.f}) {
                auto* q = fixed_quantity(*m, op, fine);
                for (const char* note : notes) {
                    float hz = 0.f;
                    CHECK(wintoid::text_entry::parse_note_frequency_hz(note, hz));
                    q->setValue(5.123f);
                    float before[FourV2::PARAMS_LEN];
                    for (int p = 0; p < FourV2::PARAMS_LEN; ++p)
                        before[p] = m->params[p].getValue();
                    q->setDisplayValueString(note);
                    const float coarse = q->getValue();
                    CHECK(coarse != 5.123f && std::isfinite(coarse) && coarse >= 0 && coarse <= 14);
                    for (int p = 0; p < FourV2::PARAMS_LEN; ++p)
                        if (p != FourV2::OP1_COARSE_PARAM + op)
                            CHECK(m->params[p].getValue() == before[p]);
                    CHECK(m->getModulationMode() == mode);
                    const float actual = four_v2::fixed_frequency(coarse, fine);
                    CHECK(std::isfinite(actual));
                    if (hz < four_v2::fixed_frequency(0, fine)) CHECK(coarse == 0);
                    else if (hz > four_v2::fixed_frequency(14, fine)) CHECK(coarse == 14);
                    else CHECK(fabsf(1200.f * log2f(actual / hz)) < .1f);
                    q->setValue(5.123f);
                    q->setDisplayValueString(precise_hz(hz));
                    CHECK(q->getValue() == coarse);
                    // The actual quantity's numeric display still round-trips.
                    q->setDisplayValueString(q->getDisplayValueString());
                    const float roundTrip = four_v2::fixed_frequency(q->getValue(), fine);
                    CHECK(fabsf(1200.f * log2f(roundTrip / actual)) < .1f);
                }
                // Invalid/overflow notes cannot reach the inverse or change any state.
                const std::string invalid[] = {"H4", "C124", "A4 Hz", "C4.5", "C--1",
                    std::string("A4\0junk", 7), "C" + std::string(10000, '9'),
                    "C-" + std::string(10000, '9') + "x"};
                q->setValue(5.123f);
                Json before(m->toJson());
                for (const auto& text : invalid) {
                    q->setDisplayValueString(text);
                    Json after(m->toJson());
                    CHECK(json_equal(before.p, after.p));
                }
                q->setDisplayValueString("C-" + std::string(10000, '9'));
                CHECK(q->getValue() == 0);
                q->setValue(5.123f);
                q->setDisplayValueString("0");
                CHECK(q->getValue() == 0);
                CHECK(m->params[FourV2::OP1_FINE_PARAM + op].getValue() == fine);
                CHECK(m->getModulationMode() == mode);
            }
    }
    std::puts("PASS: all actual Fixed quantities, Fine compensation/endpoints, B123 extremes, invalid no-op and numeric round trips");
}

static void ratio_entry_and_numeric_serialization_unchanged()
{
    for (auto mode : {four_v2::LEGACY_MODULATION, four_v2::ADDITIVE_MODULATION}) {
        auto m = makeModule();
        m->setModulationMode(mode);
        for (int op = 0; op < 4; ++op) {
            auto* q = fixed_quantity(*m, op, 50.f);
            q->setDisplayValueString("A4");
            Json saved(m->toJson());
            auto restored = makeModule();
            restored->fromJson(saved.p);
            Json loaded(restored->toJson());
            CHECK(json_equal(json_object_get(saved.p, "params"), json_object_get(loaded.p, "params")));
            CHECK(json_equal(json_object_get(saved.p, "data"), json_object_get(loaded.p, "data")));
            CHECK(json_object_size(json_object_get(saved.p, "data")) == 2); // Modulation mode and Coarse mapping version.
            CHECK(restored->getModulationMode() == mode);
            m->params[FourV2::OP1_FREQ_MODE_PARAM + op].setValue(four_v2::RATIO_MODE);
            q->setValue(5.123f);
            for (const auto* text : {"A4", "Eb5", "C-1", "B#3"}) {
                q->setDisplayValueString(text);
                CHECK(q->getValue() == 5.123f);
            }
            q->setDisplayValueString("3:2");
            CHECK(q->getValue() == 154.f/26.f);
            q->setValue(5.123f);
            q->setDisplayValueString("1.5");
            CHECK(q->getValue() == 154.f/26.f);
            q->setDisplayValueString("16:1");
            CHECK(q->getValue() == 14.f);
            CHECK(m->params[FourV2::OP1_FINE_PARAM + op].getValue() == 50.f);
            CHECK(m->getModulationMode() == mode);
        }
    }
    std::puts("PASS: Ratio notes ignored, ratio entry preserved, note entry saves only existing numeric state");
}

int main()
{
    // Rack normally seeds this at startup. Nonzero deterministic state is
    // needed when multiple live modules request distinct engine IDs.
    rack::random::local().seed(1, 2);
    rack::Context context;
    rack::contextSet(&context);
    context.engine = new rack::engine::Engine;
    context.history = new rack::history::State;
    context.event = new rack::widget::EventState; // Menu teardown finalizes child widgets.
    rack::Plugin plugin;
    plugin.slug = "wintoid";
    plugin.version = "2.4.0";
    pluginInstance = &plugin;
    plugin.addModel(modelFourV2);
    auto* other = new rack::Model;
    other->slug = "Other";
    plugin.addModel(other);
    rack::plugin::plugins.push_back(&plugin);
    mixed_modes_and_engine_lifecycle();
    sdk_callback_and_identity();
    coarse_restore();
    persistent_modes_and_old_restore();
    legacy_sample_equivalence();
    composed_parameters();
    additive_silence_and_zero_cv_audio();
    selective_randomisation();
    algorithm_menu_history();
    mode_only_history();
    numeric_quantity_extremes_with_fine();
    fixed_note_quantities_match_numeric_entry();
    ratio_entry_and_numeric_serialization_unchanged();
    rack::plugin::plugins.clear();
    // Context destroys its engine/history. Plugin owns the registered model.
    return 0;
}
