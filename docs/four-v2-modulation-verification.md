# FourV2 modulation verification and acceptance

Scope: additive modulation, unchanged Legacy behavior, per-module persistence
and explicit undoable selection only. See the approved [design](superpowers/specs/2026-12-11-four-v2-modulation-design.md)
and [plan](superpowers/plans/2026-12-11-four-v2-modulation.md).

**Delivery status: pending user evaluation.** Passing automated tests and
installation do not replace listening tests or acceptance of the Rack UI.
No version bump, push or release is part of this work.

## Automated and installation evidence

Environment: macOS ARM64; Rack SDK 2.6.6. Production baseline `90d5ac3`;
implementation checkpoints `a2f9d3f`, `4d8c6cc`, `1321bd4`, `7510ece`;
review test corrections `efe9fbc`. The final package was rebuilt, installed
into the isolated profile and cold-launched after those corrections.

| Check | Status | Evidence |
| --- | --- | --- |
| Baseline forced test suite and plugin build | passed | Before production changes, `make -C tests -B -j4 run` and `make -B -j4` |
| Full final portable suite | passed | `make -C tests -B -j4 run` |
| Real Rack-linked suite | passed | `make -C tests -B rack-run RACK_DIR=../Rack-SDK`; also passed with strict `-O3` |
| Actual baseline/current optimized module comparison | passed | Temporary diagnostic with `-O3 -funsafe-math-optimizations`: 135,168 exact lane samples, all 16 algorithms, four rates, 1/16/4/1 voices and all 17 composed controls |
| Forced plugin rebuild | passed | `make -B -j4` |
| Normal-profile install | failed | `make install` built the package but sandbox denied access to the normal Rack user directory; normal profile was not changed |
| Isolated development-profile install | passed | `make install PLUGINS_DIR=<temporary-profile>/plugins`; Rack extracted the package and loaded wintoid 2.3.3 |
| Full Rack restart and installed binary | passed | Cold launch/restart in the isolated profile, Rack 2.6.6; packaged and loaded dylib SHA-256 both `08dfcf83af1bc0b6d35df944606f6ceca51963988cb8f52cb7228b897519faf3` |
| Normal-profile post-sync whitelist | not run | Normal profile inaccessible; isolated dev mode disables Library sync and its absent wintoid whitelist entry is expected |
| Independent design/compatibility review | passed | No production blocker; mixed-instance and malformed-scalar regression gaps corrected after review, with failing checks/mutation tests followed by a passing suite |
| Real Rack mixed-mode autosave/reload | passed | Isolated Rack loaded an old-format Legacy instance and an explicit Additive instance, wrote both modes to autosave, then reloaded that saved state in a new process with modes retained |
| Windows | not run | No cross-platform claims |
| MetaModule | out of scope | No consumer investigation/build/hardware checks |

The portable suite uses ASan/UBSan. The single SDK-linked executable also
instruments test-owned code, including the included actual FourV2 source;
the supplied `libRack` is not instrumented. Headless setup uses Rack's
internal engine/history constructors and clear operations, which produce SDK
deprecation warnings. The normal plugin build has the existing Rack SDK
macOS 10.9/libc++ deployment-target warning. These are not new DSP warnings.

### Rack installation and UI limitations

The normal profile is sandbox-inaccessible, so installation used the isolated
profile permitted by `AGENTS.md`, without editing normal settings or presets.
The SDK-packaged dylib expects `/tmp/Rack2/libRack.dylib`; the initial development
launch could not load it because that library alias was absent. Creating the
expected temporary `/tmp/Rack2` symlink to the installed Rack Resources directory
and fully restarting the isolated instance resolved the load failure. No source,
SDK, package contents or compiler flags were changed for this environment fix.

Rack logs confirm successful plugin loading, both FourV2 module restorations,
widget creation and entry into the running window. The development acceptance
patch is a temporary copy with one old-format Legacy instance and one explicit
Additive instance. The actual browser/menu appearance and listening checks
remain pending: screenshot capture and System Events access were sandbox-denied.
Do not describe log evidence as visual browser verification.

For evaluation in the normal profile, fully quit Rack, run `make install`
from an unrestricted terminal in the repository, and relaunch. Follow the
normal whitelist check in `AGENTS.md` after Library sync. Alternatively use
the already-launched isolated development instance; it contains only Core and
wintoid, not the normal profile's other plugins.

### Optimized-reference diagnostic

An additional run of the independent-reference suite with
`-O3 -funsafe-math-optimizations` failed exact equality at a one-ULP composed
value difference. The independently written reference has a different
optimization context from the real module. The normal suite and strict `-O3`
pass unchanged; no exact assertion was relaxed and no production DSP was
changed to accommodate the test.

To check the actual compatibility question under production math flags, a
temporary diagnostic compiled the complete pre-feature module source from
`90d5ac3` and the current module together and compared their Legacy composed
values and audio directly. All 135,168 lane samples matched exactly across
the matrix above, including the previously failing input sequence. This is
supplemental diagnostic evidence, not a claim that the independent-reference
suite passed with unsafe-math reassociation. No permanent baseline source
copy or additional test framework was introduced.

### What automation establishes

- The actual SDK skips the custom-data callback when `data` is absent;
  FourV2 nevertheless restores Legacy through full-root restoration.
- Explicit/missing/malformed/unknown modes, repeated restores into existing
  modules, rejected wrong-model restoration and unchanged parameter JSON.
- Mixed-mode module JSON, clone-style serialization, engine Initialize,
  Randomize, bypass and runtime clearing preserve the correct mode.
- Actual values supplied to the real engine for all 17 destinations in both
  modes, including 0 V, negative depth, final clipping, >10 V partial depth,
  finite guards and channel-0 broadcast.
- Exact deterministic Legacy samples against frozen pre-change composition
  at 44.1/48/96/192 kHz, all 16 algorithms and 1/16/4/1 voice transitions.
- Fresh inactive-envelope silence, audible active-envelope output, settled
  release, exact zero-CV cable/depth audio identity and finite audio-rate CV.
- Mode-only undo/redo, no-op selection, unchanged parameters/phases and safe
  missing/recreated/wrong-type module lookup.

The old `.vcvm` fixture was serialized before feature changes. The two-module
old patch was assembled from that captured JSON; it is not presented as a
historical user patch. See [fixture provenance](../tests/fixtures/four_v2/README.md).
The headless suite does not create windows or exercise actual browser,
clipboard, preset dialogs, complete patch-file loading or listening. The
separate application run verifies full mixed-mode patch loading and autosave
restoration through the real Rack process, not the Save dialog/menu workflow.

### Review corrections

The independent review found no production blocker or unrelated DSP change.
It identified that the mixed-mode regression initially tested each module
sequentially. It now keeps both originals alive while saving, then restores
both before inspecting either, with distinct Output values. A deliberate
shared-mode mutation fails the strengthened check; the real per-instance
implementation passes. Deterministic nonzero Rack RNG seeding supplies distinct
module IDs in the headless startup, as normal Rack initialization would.

Malformed scalar fixture parsing now uses `JSON_DECODE_ANY` and checks insertion
success, so null/string data are truly exercised rather than silently omitted.
The guard failed before the decoding fix and passed afterward. Neither review
correction changes production code; no remaining production issue was identified.
Manual acceptance and platform limitations remain as recorded below.

## Practical Rack acceptance tests

Use copies of existing patches. Start with monitoring volume low: changing
mode or modulation can alter carrier levels substantially. Use an isolated
profile for default-preset tests; do not replace an existing user default.

1. **Old patch sound:** open an unchanged pre-feature patch. Inspect each
   FourV2: `Modulation mode → Legacy` must be checked. Compare its sound and
   control behavior with the baseline build if needed. Existing free-running
   phases/random/external signals do not imply recording-null equivalence;
   deterministic equivalence is covered automatically.
2. **Inactive envelope:** use one carrier (e.g. Algorithm 7 with OP2–4 Outputs
   zero). Select Additive, set OP1 Output to zero, patch a conventional envelope
   into OP1 Output CV and open depth fully positive. With envelope at 0 V,
   expect silence. Trigger it: expect sound, then silence after release and
   the unchanged short DC-blocker tail. +5 V gives half range at full depth.
3. **Zero CV while opening depth:** use a nonzero base Output and a source
   confirmed at 0 V. In Additive, sweep depth from -100% to +100% and unplug/
   reconnect the 0 V cable: sound must not change. Repeat Warp, Fold, Feedback
   and PM Depth. Legacy deliberately retains its old zero-CV shift.
4. **Conventional and audio-rate modulation:** try sine/triangle LFOs,
   envelopes, stepped CV and an audio-rate oscillator. Invert depth; vary base
   and depth to reach either boundary. Expect final-value clipping, not
   automatic normalization. Try shaping, Feedback and PM Depth as well as
   Output. External PM remains signed, independent and unchanged.
5. **Mixed modes:** place at least one Legacy and one Additive FourV2 in a
   patch. Use a 0 V/nonzero-depth setup to make the modes easy to distinguish.
   Save to a new file, fully quit/relaunch Rack and reopen. Check both menu
   selections, knob values and sounds; each must retain its own mode.
6. **Selection/history:** change mode, undo, redo and inspect checkmarks.
   Knobs must not move and oscillator phases must not reset. Selecting the
   already-current mode adds no undo step. Initialize/Randomize preserve mode.
   Test delete/undo followed by mode history, and duplication/copy/paste.
7. **Presets/defaults:** load the old fixture preset into an Additive module;
   expect Legacy. Save/load a preset of each explicit mode; expect its saved
   mode. In an isolated profile, set an old preset as the user default and
   insert a module: expect Legacy, not factory Additive. Without that default,
   fresh insertion must be Additive. Verify preset/paste undo/redo too.

## Interactive result ledger

| Workflow | Status |
| --- | --- |
| Factory browser insertion and real menu checkmarks | pending user evaluation |
| Five musical checks above, including mixed-mode quit/reopen | pending user evaluation |
| Mode selection, no-op selection and undo/redo | pending user evaluation |
| Initialize/Randomize, duplication with/without cables | pending user evaluation |
| Module/selection copy/paste; delete/undo; preset/paste undo | pending user evaluation |
| Old and explicit presets/user defaults in an isolated profile | pending user evaluation |
| Final acceptance | pending user evaluation |

No follow-on functionality starts until these modulation changes have been
evaluated and accepted. Note entry, performance, visualization, MetaModule
and companions remain separate work.
