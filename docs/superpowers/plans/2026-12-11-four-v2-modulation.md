# FourV2 Modulation Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking. Delegation requires operator authorization; native execution is the default.

**Goal:** Add conventional additive CV control and persistent, undoable per-module mode selection without changing existing FourV2 patches or presets, then obtain user acceptance in Rack.

**Architecture:** Keep the Legacy DSP helper unchanged and introduce a separate Additive helper with a small mode dispatcher. Store one atomic mode in FourV2, serialize it in custom data, and resolve it on every complete-module restoration. Test pure math in the existing suite and actual module behavior in one focused SDK-linked executable; verify UI workflows and sound interactively in Rack.

**Tech Stack:** C++11, Rack 2 SDK, existing printf/assert C++ tests with ASan/UBSan, Python source-contract tests, standard Rack context menus/history, macOS ARM64 development installation.

**Spec:** [Approved modulation design](../specs/2026-12-11-four-v2-modulation-design.md)

## Execution status

Tasks 1–4 are implemented, verified and committed. Task 5's automated checks,
independent review and isolated Rack installation/restart are complete;
normal-profile installation was sandbox-denied. The user completed the guided
Rack checks and explicitly accepted the modulation changes on 2026-12-11.
Unreported optional checks and platform limitations remain documented rather
than marked passed. No follow-on work has begun or is authorized by acceptance.
See [verification evidence and acceptance checklist](../../four-v2-modulation-verification.md).

## Global Constraints

- Modify only the 17 bounded CV destinations: four each of Output, Warp, Fold and Feedback, plus PM Depth.
- Keep `normalize_modulated_unit_value()` unchanged, including operation order, finite protections and +/-10 V source clamp.
- Additive is `clamp(base + (CV / 10) * attenuverter, 0, 1)` with finite sanitation, bounded controls, no source-voltage clamp and no unpatched contribution.
- New factory modules default to Additive; every restoration without recognized explicit mode resolves to Legacy, including old presets and user default presets.
- Write `data.modulationMode` as `additive` or `legacy`. Missing, malformed and unknown values resolve to Legacy. Publish only after successful base restoration.
- Preserve mode through Initialize, Randomize, runtime resets, sample-rate/voice-count changes and bypass. Do not change randomization functionality.
- One lock-free atomic mode snapshot per process call; mode selection is explicit and undoable without restoring unrelated parameters.
- Preserve slug `FourV2`, all IDs/order/ranges/defaults, external PM and unrelated oscillator behavior. No new mode parameter, panel change, smoothing or Four V1 change.
- No note entry, visualization or supporting statistics infrastructure, MetaModule investigation/work, companion modules, expander infrastructure or unrelated refactoring.
- No version bump, release publication or push. Keep existing documentation changes; do not discard the approved future-work record.
- Follow `AGENTS.md` for privacy, lowercase `wintoid`, installation, full Rack restart and browser verification. Do not overwrite user patches, defaults or settings for tests.
- Keep automation proportional: one Rack test executable, a few fixtures, no framework/dependencies/GUI automation platform. A headless JSON test is not evidence of actual clipboard/browser behavior or sound acceptance.
- User evaluation in Rack is required before completion or any subsequent functional work.

## Review Focus

1. An old preset loaded into an already-Additive module must switch to Legacy even when `data` is omitted; Task 2 tests repeated restore, Task 5 verifies real preset actions.
2. A mixed-mode patch must restore modes independently, not through a global/default setting; Task 2 tests two-module JSON, Task 5 verifies save/quit/reopen.
3. A 0 V source at nonzero depth must not move Additive values or create audio from a fresh zero Output; Tasks 1/3 test math and actual audio, Task 5 provides listening checks.
4. Finite CV above +/-10 V at partial depth must retain Four sensitivity while Legacy remains source-clamped; Tasks 1/3 pin numerical values and composed parameters.
5. Mode history must survive module removal safely and not overwrite later parameter edits; Task 4 tests mode-only history and missing-module handling, Task 5 verifies real history workflows.

---

## File map and bounded test approach

**Production:** modify `src/FourV2/dsp.h` and `src/FourV2/FourV2.cpp` only. Do not split/restructure the module or change `engine.h` for testing.

**Existing tests:** extend `tests/test_four_v2_dsp.cpp`, intentionally update mode-related contracts in `tests/test_four_v2_module.py`, and add a focused target to `tests/Makefile` plus its binary to `.gitignore`.

**One new executable:** `tests/test_four_v2_rack.cpp`. Include the actual `FourV2.cpp` in this standalone translation unit and define its `pluginInstance` there; do not link `src/plugin.cpp` or create widgets/windows. Use Rack's real library, minimal registered plugin/model, context, engine and history. Keep context/registration/cleanup local to this file. Register a second minimal test model only for wrong-model rejection. Do not build a reusable fake Rack API.

For inspecting the 17 actual composed values without production hooks: include `engine.h` first, define a test-local forwarding function with the same signature as `engine_process()`, and temporarily redirect that token only while including `FourV2.cpp`. The forwarding function copies each lane's `EngineParams` into fixed-size test storage and calls the original engine. Undefine the macro immediately. This is a narrow compile-time test seam, not a fake engine; audio still runs through the real engine. If the SDK/toolchain makes this approach impractical, stop and discuss an equally small alternative rather than refactoring production architecture.

**Fixtures:** `tests/fixtures/four_v2/legacy-module.vcvm`, `legacy-patch.vcv`, and `README.md` recording provenance and intended checks. Explicit/malformed-mode variants can be built in memory from the old module fixture; do not create a fixture combinator framework.

**Documentation:** update the FourV2 README section, annotate the historical design's superseded rules, and add `docs/four-v2-modulation-verification.md` as the small manual checklist/evidence record. The existing MetaModule deferred note remains documentation only.

**SDK target:** `make -C tests rack-run RACK_DIR=../Rack-SDK`. Keep it separate from portable `run` so machines without Rack can still run pure tests; full local delivery explicitly runs both. Use C++11, existing warnings and ASan/UBSan for test-owned code where supported, include SDK and dependency headers, link `libRack`, and set the platform library search path in `rack-run` (on macOS, `DYLD_LIBRARY_PATH`). Do not invent or claim Windows portability without testing. Library internals supplied by Rack are not sanitizer-instrumented.

## Task 1: Freeze Legacy evidence and add Additive DSP

**Files:** create the Rack test/fixtures above; modify `dsp.h`, `test_four_v2_dsp.cpp`, `tests/Makefile`, `.gitignore`.

**Interfaces produced:** in `four_v2`, `enum ModulationMode { LEGACY_MODULATION = 0, ADDITIVE_MODULATION = 1 };`, `float additive_modulated_unit_value(float base, float cvVolts, float attenuverter, bool connected)`, and `float modulated_unit_value(float base, float cvVolts, float attenuverter, bool connected, ModulationMode mode)`. The dispatcher uses the unchanged Legacy helper unless mode is Additive.

- [ ] **1. Establish the baseline before modifying production code.** Run `make -C tests -B -j4 run` and `make -B -j4`; record commands/results and the base commit. Set up only the focused Rack executable's context/registration and a probe subclass counting `dataFromJson()` calls. Assert absent data invokes it zero times and object data once; assert the existing module's identity and parameter counts. Add `rack-run`, binary ignore/cleanup, and run it successfully. This is baseline test setup, not a feature test expected to fail.
- [ ] **2. Capture old fixtures while old production code is still present.** Use that executable's temporary fixture-generation option to serialize a representative actual old FourV2 module with nonzero attenuation and no custom data. Assemble a valid uncompressed Rack patch using two such modules and a cable from the source's Main output to the target's Output CV input; include positions, IDs, metadata and cable endpoints. The standalone `.vcvm` is also the module-JSON fixture. Validate JSON and that no module has `data`. Record generation revision/SDK and patch assembly provenance. Remove the generation option after capture; normal tests must never rewrite fixtures. Preserve a baseline plugin/package separately under a temporary path for later listening comparison; do not commit binaries.
- [ ] **3. Write failing Additive/dispatcher tests in the existing DSP harness.** Pin at least these assertions (tolerance `1e-6` for arithmetic):

  ```text
  additive(0.2, 0, 1, true) == 0.2
  additive(0.2, 0, -1, true) == 0.2
  additive(0.2, 10, 1, false) == 0.2
  additive(0, 5, 1, true) == 0.5
  additive(0.8, 5, 1, true) == 1
  additive(0.2, 5, -1, true) == 0
  additive(0, 20, 0.25, true) == 0.5
  additive(1, -20, 0.25, true) == 0.5
  additive(0.2, NaN, 1, true) == 0.2
  additive(0.2, 10, NaN, true) == 0.2
  additive(NaN, 0, 1, true) == 0
  dispatch(0.2, 0, 1, true, Legacy) == 0.5
  dispatch(0.2, 0, 1, true, Additive) == 0.2
  ```

  Add exact-boundary/zero-depth/out-of-range-control cases, +/-infinity, +/-`FLT_MAX` and a bounded sweep over base `{0, .2, .5, .8, 1}`, CV `{-20,-10,-5,0,5,10,20}`, depth `{-1,-.25,0,.25,1}` and both connection states. Assert finite 0–1 output and formula agreement. Retain every existing Legacy test/expectation unchanged.
- [ ] **4. Verify red.** Run `make -C tests test_four_v2_dsp`; expect failure specifically from the missing new enum/helpers.
- [ ] **5. Implement the three interfaces.** Sanitize/bound controls, return bounded base when unpatched, scale finite CV by 1/10 before attenuation, clamp the final value. Add only the enum/helper/dispatcher; do not edit the old function.
- [ ] **6. Verify green and review the boundary.** Run `make -C tests test_four_v2_dsp && tests/test_four_v2_dsp` and `make -C tests rack-run`; inspect the diff to confirm the old helper is byte-for-byte unchanged and fixture provenance predates feature changes. Keep the Rack runner compact; no UI construction.

## Task 2: Persist mode with complete-root migration

**Files:** modify `FourV2.cpp`, `test_four_v2_rack.cpp` and its build dependencies.

**Interfaces consumed:** Task 1's enum. **Produced:** `FourV2::getModulationMode() const -> four_v2::ModulationMode`, `FourV2::setModulationMode(four_v2::ModulationMode) -> void`, `FourV2::dataToJson() -> json_t*`, `FourV2::fromJson(json_t*) -> void`, and `std::atomic<int> modulationMode` initialized to Additive. Setter performs no UI/history action; getters/setters use relaxed operations.

- [ ] **1. Write failing executable lifecycle tests.** Assert factory mode Additive; restore the actual old fixture into fresh and already-Additive modules and assert Legacy. Construct variants with omitted/null/array/string/empty `data`, missing/null/numeric/unknown `modulationMode`, and both recognized strings. Assert conservative fallback or explicit restoration exactly. Alternate old/explicit restores on the same module. Serialize and assert exact lowercase strings and unchanged parameter values/IDs. Assert wrong-model rejection preserves prior mode.
- [ ] **2. Add two-module and reset cases to the same executable.** Create one module of each mode, save both complete module objects under one patch-shaped `modules` array, destroy/recreate and restore through real engine/module JSON APIs, and assert independent modes and parameter values. Test clone-style save/strip IDs/create/restore. Call real engine Initialize, Randomize and bypass APIs for each mode; mode remains unchanged, Initialize still resets ordinary parameters. Check atomic `is_lock_free()`. These tests do not pretend to run the UI patch loader or clipboard.
- [ ] **3. Verify red.** Run `make -C tests rack-run`; expect compile failures for the missing mode API, then behavioral failures until migration exists.
- [ ] **4. Implement state/save/restore.** Resolve a local candidate from the full JSON root, call `Module::fromJson(root)` once, and store only after success. Use type-safe Jansson checks; do not add a duplicate custom-data restore override or version heuristics. Write explicit mode via `dataToJson()`. Keep mode out of `clearRuntimeState()` and leave Randomize unchanged.
- [ ] **5. Verify green.** Run `make -C tests rack-run` and `python3 tests/test_four_v2_module.py`; inspect serialization to confirm no ID/metadata or numeric frequency representation changes. Fix actual regressions, not frozen identity assertions.

## Task 3: Route all 17 controls and prove actual audio behavior

**Files:** modify `FourV2.cpp`, `test_four_v2_rack.cpp`, and the intentional normalization-call contract in `test_four_v2_module.py`.

**Interfaces consumed:** Task 1 dispatcher and Task 2 mode getter. **Produced:** one local mode snapshot at the start of `FourV2::process(const ProcessArgs&)`; all five existing call sites use that snapshot.

- [ ] **1. Write failing captured-parameter tests.** Through the narrow test-only forwarding seam, observe each of the 17 actual engine inputs. Use the frozen ID arrays to assign distinct knob/depth/CV values to each destination and lane. Assert Additive formula agreement and Legacy agreement against a test-local frozen copy of pre-feature normalization, not the current dispatcher. Include 0 V, unpatched inputs, negative depth, clipping and 20 V at 25% depth. Ensure OP1 Output/PM defaults and non-finite sanitation match their existing caller behavior. Assert external PM cycles remain signed `volts * attenuation * .1` in both modes.
- [ ] **2. Write failing actual audio regression tests.** Use fresh/reset real modules and the actual engine, with deterministic CV streams (zero, unipolar envelope, sine/triangle, stepped and audio-rate). For Legacy, construct reference `EngineParams` from the old fixture and frozen pre-change composition, process independent reference engine states, and compare each output sample exactly on the same build. Repeat 1/16/4/1 lanes at 44.1/48/96/192 kHz, including short-input channel-0 broadcast. Changing each destination must be observed in captured parameters; do not rely solely on its audibility in a given algorithm.
- [ ] **3. Pin the user's zero-CV and silence requirements.** With a single carrier, all other Outputs zero, Output base zero and a patched inactive 0 V envelope, assert every fresh Additive output sample is zero with depth fully open. Run an active envelope and assert nonzero audio; let it settle back to zero within a documented DC-blocker tolerance rather than modifying the engine's tail. In two phase-matched Additive modules with an audible base tone and identical 0 V connections, sweep all depth controls on one only and assert identical sample streams. Also compare connected/unconnected zero CV. Exercise finite audio-rate input and assert bounded composed parameters/finite audio, without smoothing or GUI sampling.
- [ ] **4. Verify red.** Run `make -C tests rack-run`; expect Additive composition/silence assertions to fail while the module still uses normalization. Retain a passing Legacy reference comparison.
- [ ] **5. Implement process dispatch.** Load mode once before processing and replace only the five normalization call expressions with the dispatcher. Preserve existing finite defaults, connection queries, broadcasting and external PM code. Update the Python call-count contract to five dispatcher calls; do not weaken frozen IDs or unrelated behavior assertions.
- [ ] **6. Verify green.** Run `make -C tests rack-run` and `make -C tests -B -j4 run`. Inspect diff for unchanged `engine.h`, external PM expressions and Legacy helper. No performance/visualization infrastructure is added.

## Task 4: Explicit mode menu and mode-only undo

**Files:** modify `FourV2.cpp`, `test_four_v2_rack.cpp`, `test_four_v2_module.py`.

**Interfaces produced:** `FourV2ModulationModeChange : history::ModuleAction` with old/new `four_v2::ModulationMode`, `undo()` and `redo()`; `bool setFourV2ModulationModeWithHistory(FourV2* module, four_v2::ModulationMode mode)`; `FourV2Widget::appendContextMenu(Menu*)`.

- [ ] **1. Write failing history tests without constructing a window.** Use a real context engine/history state. Select the opposite mode through the same helper the menu will call; assert state changes and history undo/redo restores only mode. Edit a parameter between action creation and direct action undo; it must remain untouched. Re-select the same mode and assert history does not gain an entry. Remove the module and invoke stored action undo/redo; it safely no-ops. Recreate the same model/ID and assert resolution targets the live instance. Preserve phases/runtime state across mode selection. Null-module helper calls return false.
- [ ] **2. Verify red.** Run `make -C tests rack-run`; expect missing helper/action or failing history assertions.
- [ ] **3. Implement action and helper.** Store module ID, never a raw pointer; resolve and validate the live FourV2 on each action. Return false without history allocation for null/same-mode selection. Otherwise allocate one UI-thread action, perform the mode store and push history. No JSON restore or parameter reset for a mode change.
- [ ] **4. Implement the menu.** Add a separated `Modulation mode` submenu with checked `Additive` and `Legacy` choices calling that helper. Handle null browser modules. Replace only the two obsolete Python prohibitions on `appendContextMenu()` with positive menu contracts and retained non-interactive-display checks. Test real menu checkmarks/clicks in Task 5 rather than inventing GUI mocks.
- [ ] **5. Verify green.** Run `make -C tests rack-run`, `python3 tests/test_four_v2_module.py`, and `make -j4`. Check one mode load per process invocation and no UI/history calls in DSP. Do not start Rack evaluation before `make install` and a complete restart.

## Task 5: Document, install and evaluate in real Rack

**Files:** modify `README.md`, `docs/superpowers/specs/2026-08-29-four-v2-design.md`, `docs/metamodule-compatibility.md` (status wording only); create `docs/four-v2-modulation-verification.md`.

**Interfaces consumed:** completed module, fixtures, standard Rack UI. **Produced:** accurate user instructions, reproducible test evidence and a user evaluation handoff—not an automatic completion declaration.

- [ ] **1. Write user documentation and the checklist.** Explain new-versus-restored modes, explicit menu/undo, CV / 10 sensitivity and intentional clipping, old/user default preset behavior, and mode preservation on Initialize/Randomize. Annotate rather than erase historical normalization/state/menu rules. Update deferred MetaModule wording only to reflect actual Rack implementation status; no new compatibility claims. Add checklist rows below with `not run` initially; record exact commands, build revision, Rack/platform versions and actual results as checks happen.
- [ ] **2. Run final automated checks.** Run `git diff --check`, `make -C tests -B -j4 run`, `make -C tests -B rack-run RACK_DIR=../Rack-SDK`, and `make -B -j4`. Record success/failure and sanitizer limitations. Existing graphics contract tests may run as part of the unchanged suite; this is not MetaModule investigation or validation.
- [ ] **3. Install and restart.** Run `make install` from the root; fully quit and relaunch Rack. Follow `AGENTS.md` normal-profile whitelist verification after sync or use its isolated development profile. Check installed revision if stale. Use copies and isolated profiles for fixtures/default-preset tests; never replace a user's default preset or save over their old patch.
- [ ] **4. Verify the interactive lifecycle matrix.** Check factory insertion/Additive; both menu checkmarks; explicit mode changes and no-op selection; undo/redo; Initialize/Randomize preserving modes; duplication with/without cables; module/selection copy/paste; loading old and explicit-mode presets into both modes; old/explicit user default presets; preset/paste undo/redo; delete/undo and mode history. Save a patch with at least one Legacy and one Additive FourV2, quit/relaunch/reopen, and confirm each mode and its controls. Repeat save/reload after an old patch migrates to explicit Legacy.
- [ ] **5. Perform and record the five musical acceptance checks below.** Do not substitute JSON assertions for listening or mark the user's acceptance on their behalf.
- [ ] **6. Review the final diff and hand off for evaluation.** Verify production changes are confined to the two intended files, no IDs/assets/version/external PM/engine/text-entry changes, and no deferred infrastructure. Report automated, interactive, platform-unverified and pending-user checks separately. Stop until the user has evaluated and accepted the installed functionality.

### Interactive musical acceptance checks

| Check | Procedure and expected result |
| --- | --- |
| Existing patch sound | Open an untouched copy under the saved baseline build and the new build in separate full Rack launches; old FourV2 restores as Legacy and matches its prior sound/controls. Use the same sample rate and inputs; avoid claiming recording null equivalence for free-running/random/external sources. Exact deterministic DSP equivalence is tested headlessly. |
| Inactive envelope | Use a single carrier with Output zero, other Outputs zero, Additive mode, positive depth and a conventional envelope into Output CV. No audible sound at inactive 0 V; gate produces sound; release returns to silence apart from the unchanged short DC-blocker tail. |
| Opening depth at 0 V | Use an audible base tone in Additive, patch a verified 0 V source, sweep depth through positive and negative ranges, and connect/disconnect the 0 V cable. Sound/base value remains unchanged; repeat representative shaping and PM Depth inputs. |
| Predictable modulation | Try slow bipolar/unipolar/stepped CV, invert depth, drive either boundary and use partial depth. Test audio-rate modulation on Output, shaping, Feedback and PM Depth; behavior follows additive composition/clipping without mode-dependent external PM changes. Start at safe listening levels. |
| Mixed modes | Put Legacy and Additive modules in one patch with a 0 V/nonzero-depth setup that exposes the behavioral difference. Save, quit, restart, reopen and inspect both checkmarks and sounds. Each retains its own mode; neither inherits the other's. |

### Completion record

Use only `passed`, `failed`, `not run`, or `pending user evaluation` with brief evidence. Windows remains `not run` unless actually tested. MetaModule remains `out of scope`, not a delivery gate. The final handoff must explicitly invite the user to try the five musical checks and leave this work pending until they are satisfied.

## Checkpoints and execution handoff

Task boundaries are review checkpoints. Keep commits small if local commits are authorized, but do not stage unrelated work, auto-commit the pre-existing documentation changes, push, or publish. Otherwise leave reviewable working-tree diffs.

Self-review coverage: Tasks 1–3 cover DSP/finite/range/Legacy/voice/external-PM behavior; Task 2 covers full-root restoration and per-instance persistence; Task 4 covers selection/history/thread ownership; Task 5 covers the remaining real UI lifecycle and sound checks, installation and user acceptance. No separate test framework, portability project or deferred feature is needed.

Review this plan and choose an execution approach before implementation. For this tightly coupled five-task change, native execution is recommended; a separate final review can be authorized explicitly without paying for a new implementer/reviewer context per small task. Do not begin the next functional workstream after automated tests or installation alone.
