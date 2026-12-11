# FourV2 additive modulation and Legacy compatibility

Date: 2026-12-11

Status: approved, implemented and accepted after user evaluation in Rack
(2026-12-11). All four technical decisions and the scope/sequencing were
approved after written review. See the [implementation plan](../plans/2026-12-11-four-v2-modulation.md)
and [verification record](../../four-v2-modulation-verification.md) for execution
status, confirmed checks and remaining verification limitations.

Testing clarification: keep Rack automation to a small, focused SDK-linked
executable rather than a new test framework. Distinguish direct module/engine
regression checks from interactive browser, preset, clipboard and listening
verification. User evaluation in Rack remains a completion gate.

## Intent

Provide conventional additive CV control without changing the sound of
existing FourV2 patches or presets. Zero incoming CV must leave a parameter
at its base knob value in Additive mode. Keep the existing static excursion
normalization available as Legacy mode in the same FourV2 model.

The original normalization sought to preserve modulation waveform shape at
parameter boundaries. Conventional clipping is now preferred for predictable
modular behavior, particularly envelopes controlling operator levels.

## Scope and sequencing

This project covers only:

- Additive modulation for the 17 bounded CV destinations.
- Unchanged Legacy modulation and backwards-compatible restoration.
- Persistent per-module mode, explicit right-click selection and mode undo.
- Executable DSP, Rack module/lifecycle and regression tests.
- User documentation, build/install and evaluation in VCV Rack.

Record deferred ideas first, agree this design, prepare the implementation
plan, implement/test, install/evaluate in Rack, and review results before
starting another functional change. Functional completion requires evaluation
in Rack and user acceptance, not merely passing host-independent tests.

### Explicit non-goals

- Musical note entry or changes to any text parser/quantity.
- Visualization, prototypes, statistics, publication buffers, peak holds or
  other supporting visualization infrastructure.
- MetaModule investigation, builds, adapter work, host-side selection or
  changes to the sibling repository. Unresolved compatibility questions do
  not block Rack delivery.
- Companion modules, expander protocols, docking, frameworks or architectural
  refactoring in anticipation of future work.
- New randomization behavior, new smoothing, automatic polarity detection,
  asymmetric headroom scaling or dynamic excursion normalization.
- Four V1 changes, a FourV3 model, panel changes or unrelated oscillator work.
- Version bump, release publication, push or unrelated refactoring.

Deferred objectives are recorded in [future development](../../future-development.md).
All repository text, fixtures, comments and development records must describe
technical/musical motivations without external attribution or private sources.

## Existing architecture and evidence

- `src/FourV2/FourV2.cpp` composes per-lane modulation before calling the
  Rack-independent engine. Five normalization call sites cover 17 controls.
- `src/FourV2/dsp.h::normalize_modulated_unit_value()` clamps the source to
  a conservative +/-10 V excursion and statically remaps that excursion.
- `src/FourV2/engine.h` defensively bounds composed values and maintains
  independent oscillator state per lane. The engine need not change.
- V/OCT determines 1–16 active voices. Short modulation inputs broadcast
  channel 0 to additional lanes. Preserve this behavior exactly.
- Four V1 composes these bounded controls additively at CV / 10 sensitivity,
  with a final parameter clamp rather than a source-voltage clamp.
- Current FourV2 has no custom JSON data. Its runtime reset is separate from
  ordinary Rack parameter reset. No current mode parameter/setting exists.
- The local Rack SDK `include/engine/Module.hpp` explicitly documents that
  `dataFromJson()` is not called without a `data` property. Rack 2.6.6
  `src/engine/Module.cpp::fromJson()` confirms the conditional dispatch.
- Rack source shows preset and clipboard restoration, duplication and
  `history::ModuleChange` use module `fromJson()`. Browser creation can load
  a user default preset after module construction. Engine-mediated JSON
  restore and reset exclude concurrent processing through the engine mutex.

These are header/source observations, not executable lifecycle verification.
Implementation must establish that behavior using the actual local Rack SDK
and installed plugin. Source-token tests are not sufficient evidence.

## Approaches considered and chosen

### Chosen: custom mode data plus complete-module restoration detection

Keep the constructor default Additive, serialize an explicit mode in `data`,
and override module `fromJson()` to distinguish construction from restoration,
including restored JSON with no `data` object. Preserve Rack's base restore.
This directly supports old presets loaded into already-existing modules and
does not alter serialized parameter identities.

### Rejected: constructor default plus `dataFromJson()` alone

The old module may have no `data` object, so the callback can be skipped.
Such a module would incorrectly retain Additive. An `onAdd()` heuristic is
also insufficient: presets and undo can restore an already-added module.

### Rejected: new parameter, new model or version-number inference

A new parameter would change the frozen parameter contract; a new model
would split the product unnecessarily. Plugin versions do not reliably
express an explicit per-module user choice. Custom mode data is sufficient.

The chosen approach, unchanged Legacy DSP, malformed-data policy and four
technical decisions below are approved.

## DSP contract

### Destinations

Apply the same module mode to all of:

| Destination | Count |
| --- | ---: |
| Operator Output | 4 |
| Operator Warp | 4 |
| Operator Fold | 4 |
| Operator Feedback | 4 |
| Global PM Depth | 1 |

No per-destination mode overrides are introduced.

### Additive

For bounded base `b`, finite CV `v` and bipolar attenuverter `a`:

`effective = clamp(b + (v / 10) * a, 0, 1)`

- Bound finite base values to 0–1 and attenuverter values to -1–1.
- Preserve destination-specific module fallback defaults (including OP1
  Output and PM Depth) and the existing finite-input sanitation boundary.
  A new pure helper may use zero as its non-finite base fallback, matching
  the Legacy helper; callers retain their existing destination defaults.
- Non-finite CV becomes 0 V; non-finite attenuation becomes zero.
- An unconnected input returns the bounded base regardless of voltage/depth.
- Connected 0 V and a zero attenuverter independently return the bounded base.
- Do not pre-clamp finite CV to +/-10 V. A 20 V source at 25% depth contributes
  0.5, not 0.25. Final bounds remain 0–1.
- Scale CV before multiplication to avoid unnecessary intermediate overflow;
  maintain finite output even for extreme finite inputs.
- Retain the downstream engine's defensive bounds checking.

At full depth, +10 V adds one complete parameter range; +5 V adds half.
Negative depth inverts the contribution. Clipping is intentional.

### Legacy

Keep the current normalization helper's implementation and operation order
unchanged, including +/-10 V source clamping, finite sanitation, connection
handling and static excursion remapping. Do not replace its tests with new
Additive expectations. Use the existing helper directly for Legacy mode.

### Unrelated behavior stays fixed

Do not alter external PM (`volts * unipolar attenuation * 0.1` cycles), internal
routing, feedback topology, Output's existing relationship to self-feedback,
phase advancement, frequency mapping, oversampling, carrier mix, Master,
OVER indication, lane broadcasting or voice count.

A deliberate mode switch can cause an immediate sound/level change. Do not
add smoothing or reset phases to mask it; it is an explicit sound-changing
user action. Starting an inactive envelope at zero level must not create a
new DC offset in Additive composition. Existing downstream DC-blocker tails
are not a reason to alter the engine or require instantaneous output silence
after arbitrary prior audio history.

## Persistent state and Rack lifecycle

### Serialized identity

Keep model slug `FourV2`, all parameter/input/output/light IDs, order, ranges,
defaults and existing parameter representation unchanged. No mode parameter
is appended. Serialize in the existing module object's custom data:

```json
{
  "data": {
    "modulationMode": "additive"
  }
}
```

The only written mode strings are `additive` and `legacy`. This example shows
only the relevant fragment; ordinary Rack module metadata/parameters remain.
Every newly saved FourV2 writes its current explicit mode, including Legacy.

### Restore algorithm

1. Construction initializes the atomic mode to Additive. Do not infer mode
   from parameters, connection state, `onAdd()` or plugin version.
2. Each complete-module `fromJson()` resolves a local candidate mode from
   the incoming root: a recognized string selects that mode; otherwise Legacy.
3. Delegate normal model validation and parameter restoration to
   `Module::fromJson(root)` exactly once.
4. After successful base restoration, publish the candidate mode. A rejected
   wrong-model restore must not change the existing mode.

Decode from the complete root in the override so absent `data` cannot bypass
migration. Do not duplicate mode decoding through an additional custom
`dataFromJson()` override. `dataToJson()` writes the explicit current mode.
Tests must exercise public complete-module restore, not call the custom-data
callback as a substitute for Rack loading.

**Approved defensive policy:** absent data, empty data, null/non-object data,
a missing mode, an incorrectly typed mode, and an unknown mode string resolve
to Legacy. This is a deterministic conservative fallback, not a promise of
forward compatibility with future modes. Do not silently preserve whichever
mode happened to be active before loading incomplete data.

### Scenario matrix

| Scenario | Required mode/result |
| --- | --- |
| Fresh construction, no preset restoration | Additive |
| Pre-feature patch/module JSON without `data` | Legacy |
| Pre-feature preset without `data` | Legacy |
| Empty custom data or missing mode | Legacy |
| Saved explicit Additive/Legacy | Restore saved mode |
| Duplicate, with or without cables | Inherit original mode |
| Module or selection copy/paste | Inherit saved mode |
| Paste old module data into an existing Additive module | Legacy |
| Load old preset into an existing Additive module | Legacy |
| Browser insertion with no user default preset | Additive |
| Browser insertion with an old user default preset | Legacy |
| Browser insertion with explicit-mode user default | Restore saved mode |
| Save old restored module and reload | Explicit Legacy is retained |
| Initialize | Preserve selected mode; reset existing parameters/runtime normally |
| Randomize | Preserve mode; do not change existing randomization functionality |
| Sample-rate change or voice-count change | Preserve mode |
| Bypass/unbypass | Preserve mode and existing bypass behavior |
| Undo/redo mode change | Restore previous/next mode only |
| Undo/redo preset load, paste, Initialize or duplication | Follow saved module state |

Factory-new Additive defaults do not override saved presets, including user
default presets. Existing patches change mode only through explicit selection
or restoration of explicitly different saved state.

Initialize is not a mode migration action. Keep compatibility state out of
`clearRuntimeState()`. Do not add a Randomize override unless demonstrably
necessary to preserve existing behavior; mode is not a randomizable parameter.

## UI, undo and threading

Add a right-click submenu without panel changes:

```text
Modulation mode
    Additive    [checked when selected]
    Legacy      [checked when selected]
```

- Selection is mutually exclusive and reflects current state when opened.
- Selecting the current mode is a no-op and creates no history action.
- No automatic mode conversion, patch rewriting or mode randomization.
- Display-only/browser preview widgets must tolerate a null module.
- Use a mode-specific Rack history action storing module ID and old/new mode;
  resolve the live module on undo/redo and safely no-op if it no longer exists.
  Do not retain a raw module pointer in history or restore unrelated parameters.
- Test interaction with module removal/restoration and interleaved parameter
  edits. Mode selection must not retune, reset phases or alter other controls.

Store the mode in a small atomic integral value. Verify its operations are
lock-free on the supported Rack build. Read it once at the beginning of each
`process()` call and use that snapshot for every destination and active lane.
A concurrent user change therefore takes effect at a sample boundary without
mixed modes within a sample. One atomic contains the complete state, so relaxed
loads/stores are sufficient; no payload is published through the mode flag.
Serialization reads the atomic value; menu actions and undo/redo write it.

Rack owns the synchronization of normal restore/reset and engine state. Do
not add audio-thread locks, allocations or access to UI/history APIs. History
allocation is on the UI thread. No new visualization state is permitted.

## Code and documentation boundaries

Expected implementation touch points (not a task-by-task plan):

- `src/FourV2/dsp.h`: separate Additive helper; Legacy helper unchanged.
- `src/FourV2/FourV2.cpp`: mode storage, full-root restoration, custom save,
  sample-level dispatch, context menu and mode-only history action.
- Tests and `tests/Makefile`: retain existing coverage; add pure DSP and
  maintained Rack-linked integration/lifecycle coverage and JSON fixtures.
- `README.md`: explain sensitivity/clipping, new versus restored defaults,
  old/user default presets, menu selection, undo and Initialize/Randomize.
- Original FourV2 specification: retain historical text and clearly mark the
  new design's conditional supersession of normalization/state/menu rules.
- `docs/metamodule-compatibility.md`: record unresolved future requirements
  without implementing or claiming MetaModule compatibility.

Do not refactor the module/engine or add general state/expander abstractions
unless needed for this exact feature. A small testability seam is acceptable
only when needed for executable coverage and demonstrably behavior-preserving.

## Verification and acceptance

### Pure DSP regression

Retain all Legacy expected values, affine-waveform tests, finite protections
and over-range source tests unchanged. Add tests for Additive:

- Base values at 0, an interior point and 1; positive/negative/full/partial
  depth; zero depth; connected zero CV and unpatched input.
- Cable connection/disconnection at 0 V does not alter effective values.
- Unipolar envelopes from zero Output, bipolar signals, clipping at either
  boundary and exact-boundary values.
- Original Four sensitivity in ordinary finite cases and finite CV beyond
  +/-10 V at partial depth; distinguish it from the Legacy source clamp.
- Non-finite base/CV/depth, out-of-range controls and extreme finite CV.
- A bounded sweep across base, CV and attenuation combinations.

### Actual Rack module and lifecycle regression

Add maintained executable tests against the actual Rack SDK/module code,
not just reimplemented state helpers or Python source checks. Preserve the
existing source identity/metadata tests, updating only intentionally obsolete
contracts such as the prohibition on a context menu.

Fixtures must include a complete old patch and representative standalone old
module/preset JSON using the pre-feature shape with no custom `data`, plus
empty-data and explicit-mode cases. Use actual old serialization evidence
where available; label synthesized pre-feature-shape fixtures accurately.
Do not generate an old fixture by saving the new implementation and merely
asserting it is historical. Avoid private paths or attribution in fixtures.

Required coverage:

- Entire scenario matrix, including repeated restores into an existing module.
- A small probe demonstrating the SDK's absent-data callback behavior and
  proving FourV2 still migrates to Legacy through full-root restore.
- Both modes through complete `toJson()`/`fromJson()` and engine-mediated
  restoration, with unchanged parameters/IDs and explicit saved mode.
- Wrong-model rejection leaves mode unchanged; malformed custom state follows
  the specified fallback.
- Actual composed values for all 17 destinations, so a missed/misrouted call
  cannot be hidden by testing the helper alone. Use a minimal test seam if
  necessary, with actual module processing/audio checks as well.
- Sample-by-sample Legacy comparisons with an independent frozen reference
  of pre-change composition, feeding the same engine and state. Retain
  original direct helper expectations so reference and implementation cannot
  silently drift together. Use deterministic inputs/seeds.
- External PM unchanged in both modes where bounded modulation is identical,
  and independent tests verifying its signed scaling and routing.
- Fresh zero-level envelope inactivity, envelope movement and settled output;
  preserve existing oscillator/feedback/phase continuity behavior.
- 1/16/4/1 voice changes, shorter-input broadcasting, polyphonic lane isolation
  and representative rates (44.1, 48, 96 and 192 kHz).
- Mode-only undo/redo, no-op menu selection, preset/paste history, deleted
  module safety and Initialize/Randomize preserving mode. Do not assert that
  Randomize preserves parameter values; assert its existing behavior remains.

Automate the accessible engine/module lifecycle directly. UI action paths
that cannot reasonably execute headlessly must be covered in real Rack and
listed as manual checks, not claimed automated from serialization alone.

### Build, install and interactive Rack evaluation

1. Run the full forced-rebuild regression suite with existing ASan/UBSan
   conventions, plus the maintained Rack-facing tests. Report which binaries
   can actually be instrumented when linking the supplied Rack library.
2. Build the plugin with normal repository flags. Do not bump the version.
3. Run `make install` from the repository root.
4. Fully quit and relaunch Rack; verify the installed package/unpacked plugin
   revision if stale behavior is suspected.
5. Follow `AGENTS.md` browser whitelist checks after normal Library sync, or
   use the documented isolated development profile. Do not silently edit the
   normal profile during automatic sync. Do not overwrite user presets.
6. In Rack, verify factory insertion, menu checkmarks/selection, undo/redo,
   old patch loading, presets/default presets, duplication, copy/paste,
   Initialize, Randomize, and save/quit/reopen for each mode.
7. Evaluate zero-level envelope control, positive/negative depth, 0 V cable
   changes, clipping and representative polyphonic/audio-rate modulation.
   Compare a pre-change patch's Legacy sound and controls. Confirm external
   PM remains independent and unchanged.
8. Review results with the user before accepting this work or starting note
   entry, visualization or any other functional change.

Use isolated fixtures/profiles for default preset and destructive history
checks. Report automated versus manual evidence separately, with exact
commands, host/Rack version, fixture provenance and remaining gaps. Windows
checks remain explicitly unverified unless actually run. MetaModule is out
of scope and must not appear as a completed or blocking test gate.

### Verification status at design approval

At design approval no feature code or feature-specific tests existed. During
initial inspection, `make -C tests -B -j4 run` passed for the existing baseline;
that was not evidence that migration worked. Current implementation/test and
installation results are recorded separately in the verification record above,
without treating design approval as verification or final user acceptance.

## Approved calls and execution gate

Agreed decisions: preserve mode on Initialize and Randomize; explicit undoable
selection; preserve old/default presets as Legacy; no Additive source clamp;
unchanged Legacy DSP and unrelated audio behavior; Rack-only immediate scope.

Approved technical details:

- Custom key `modulationMode` with `additive` / `legacy` string values.
- Conservative Legacy fallback for malformed or unknown saved mode data.
- Full-root decoding with publication only after successful base restoration.
- Mode-only history action and one atomic mode snapshot per process call.

Prepare and review the detailed implementation/testing plan before starting
implementation. Do not expand scope to resolve deferred platform or
visualization questions. Build/install and user evaluation in Rack are
required before considering this project finished.
