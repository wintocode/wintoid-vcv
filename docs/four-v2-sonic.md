# FourV2 sonic regression

Run from the repository root. No timing harness, profiler, host or audio interface required. The engine check needs Git history, tar, Python 3.9+, a C++11 compiler and `otool` (macOS) or `ldd` (Linux), not the Rack SDK.

## Running during DSP development

Run the full check before and after changes to the engine, parameter preparation or CV processing. It tests the **working tree**, including uncommitted source edits. From the repository root on the investigation Mac (arm64, Rack SDK 2.6.6):

```sh
out=$(mktemp -d)
export RACK_DIR="$PWD/Rack-SDK"
export FOUR_BUILD_FLAGS='-stdlib=libc++ -march=armv8-a+fp+simd -mmacosx-version-min=10.9'
python3 -B tests/four_v2/test_sonic.py &&
python3 -B tests/four_v2/sonic.py both --out "$out/combined"
```

Require exit status zero, **54 `bitwise identical` results** (18 engine, 36 module), **three transition audio and operator history matches**, **6,144 matched prepared PM values** and `$out/combined/manifest.json`. The checker tests alone do not render audio. Use a fresh output directory each run. For focused checks choose either command below; neither alone replaces the combined check:

```sh
# Engine only, no Rack dependency
env -u RACK_DIR python3 -B tests/four_v2/sonic.py engine --out "$out/engine-check"
# Actual FourV2 module, SDK and library required
python3 -B tests/four_v2/sonic.py module --out "$out/module-check"
```

Point `RACK_DIR` at the local SDK if installed elsewhere. Do not copy the Mac-specific flags to another target. Match `make -Bn plugin.dylib` for the target and record the compiler and SDK when comparing results. The builder uses `-O3 -funsafe-math-optimizations -fno-omit-frame-pointer` with symbols and no sanitizers. Run the separate correctness suites with `make -C tests run` and `make -C tests -B rack-run RACK_DIR="$RACK_DIR"`.

The immutable reference is `e92e8540b2064f695b296af97073672923ac5394`. Do not advance it after optimisations. Its archived sources and current `src` are built separately with the same driver. The check verifies compiler dependencies, per-frame input fingerprints, repeatability across independent original launches, and every sample starting at frame zero. Engine samples are oscillator units. Module samples are actual main-output volts; the module check requires the SDK and Rack library. Missing SDK is a failure for `both`.

## Frozen workloads

`tests/four_v2/cases.h` and `drive.h` define 18 engine and 36 module cases. Positive IDs denote engine or Additive, negative IDs Legacy. Absolute IDs 1–16 are display algorithms, cycling 44.1/48/96 kHz and 1/4/8/16 voices. Each lasts two seconds: static, 2 Hz, 173 Hz, then pitch modulation with tuning changes, in equal quarters. All fold types, zero/fade-in/active Fold, Warp sweep, internal/external PM, Ratio/Fixed and feedback are exercised. Module ports transition from disconnected through mono broadcast (including zero voltage and zero attenuation) to polyphonic bipolar modulation with clipping. Coverage fields are decimal bit masks for fold types, stages and active CV destinations (7, 15, 131071 for module sweeps). Input hash combines explicit scalar bits, not padding.

IDs 17/18 run eight seconds at 48 kHz with 0.97 feedback. Operator 1 (carrier) or 2 (routed modulator) returns after two seconds. Inspect phase and feedback history every quarter second while muted and require nonzero signal after re-entry. Compare the entire output to the original; do not assume a muted operator silences other routes or clears the DC blocker.

## Supplemental feedback checks

`tests/four_v2/transitions.cpp` runs separately from the frozen driver. The engine and the Additive and Legacy modules each render 65,536 frames at 48 kHz with four lanes. Change algorithm every 4,096 frames through all 16 without resetting; mute operator 2 for frames 3,072–5,119 of each 8,192-frame block. Stagger single-frame on/off pulses, runs of active and inactive feedback and alternating samples across operators and lanes. The engine includes both signs of zero, 0.000001 and 0.97. The module alternates broadcast and polyphonic −10/+9 V feedback CV, including activation from a zero knob and cancellation of a nonzero knob. For every frame/lane compare nine floats: audio, then phase and raw previous output for operators 1–4 in pairs. A mismatch identifies the lane and field (0 = audio).

The separate engine `--pm` probe compares the prepared PM helper directly, before addition to phase can hide a zero sign change. Test all 16 algorithms, four level values including the smallest positive subnormal, four signal values, both previous-signal signs, feedback +0/−0/0.0000001, and four target operators, in that order. A zero peak or RMS does not excuse different bits. [Supplemental fingerprints](four-v2-evidence/feedback/sonic.json) identify the driver, inputs, audio plus state and PM results independently of the original 54 cases. Focused runs check only their own records.

## Adversarial checks for DSP changes

Keep the [long differential renders and arithmetic checks](four-v2-evidence/routing/adversarial/README.md) alongside the fast suite. Run them for changes to routing, feedback, history or generated arithmetic. They compare every audio sample, operator phase and raw waveform, DC state and direct PM result. They also check the actual packaged module outputs. The fixed seeds, [driver](four-v2-evidence/routing/adversarial/challenge.cpp), [clamp probe](four-v2-evidence/routing/adversarial/clamp.cpp) and [fingerprints](four-v2-evidence/routing/adversarial/checks.json) are retained independently of the 54 frozen cases.

The archived commands reproduce the **historical trial**, not today's source. To check a new **committed** revision on this Mac, follow [Reproduction](four-v2-evidence/routing/adversarial/README.md#reproduction) with these two substitutions:

1. In the export loop, after `rev=$base`, insert `if test "$tree" = candidate; then rev=$(git -C "$root" rev-parse --verify 'HEAD^{commit}'); echo "candidate: $rev"; fi`. Record that ID. Local edits are **not** included in this export; use `sonic.py both` above for the working tree.
2. Omit `git -C candidate apply ...routing-clamp.patch`. Keep the original pin, common driver, Warp-only control tree and deliberately broken `negative` build unchanged. Require actual differences in the negative control and byte-for-byte agreement in every matched comparison. A control that stops distinguishing the builds needs investigation, not a weaker comparator.

## Fresh verification on each target

**Do not transfer a macOS pass to Windows or MetaModule.** Before accepting a new target or a change to the compiler, floating-point settings or runtime, rebuild **both** the immutable original and the candidate with the same target production toolchain and flags. Run the frozen, transition and adversarial comparisons on that target with matched inputs. Record the target, compiler, flags, SDK/runtime, floating-point environment (including contraction and subnormal handling), source IDs and results. The original itself [changed bits under different compiler settings](four-v2-evidence/routing/adversarial/README.md#arithmetic-audit).

- **Windows:** verify the engine, Rack module in both modes and actual packaged DLL. The current Unix build and loader commands are not a Windows runner.
- **MetaModule:** verify the target-built engine and its real host integration on hardware. A desktop build, emulator or cross-compilation alone does not establish target equivalence.

Adapt the build, transport and loader as needed, not the reference or the exact-bit criterion. Compare raw float32 bits including signed zero, from startup, with no tolerance. Investigate historical drift separately from a local pair mismatch. If a required check cannot run or differs, the target remains unverified.

## Interpreting results

`docs/four-v2-evidence/sonic.json` stores the original-only hashes and build context. Rebuild both sides with a matched compiler, libraries, flags and platform. A historical mismatch after local bitwise success writes `drift.json` and exits nonzero. Compare the original on both toolchains and verify input and driver hashes before assigning cause. Never automatically regenerate the committed record.

Success produces `manifest.json` with source, toolchain, workload, input and output identity. A mismatch exits nonzero; inspect the retained little-endian frame-major float32 renders and the first differing frame/lane (zero based), bits, values, peak location, RMS and one-second windows. No tolerance, realignment or loudness adjustment. Inspect accumulating feedback errors, use aligned spectra if helpful and supplement with listening; none override a mismatch.
