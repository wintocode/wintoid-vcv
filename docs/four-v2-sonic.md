# FourV2 sonic regression

Run from the repository root. No timing harness, profiler, host or audio interface required. The engine check needs Git history, tar, Python 3.9+, a C++11 compiler and `otool` (macOS) or `ldd` (Linux), not the Rack SDK.

```sh
out=$(mktemp -d)
python3 -B tests/four_v2/test_sonic.py
env -u RACK_DIR python3 -B tests/four_v2/sonic.py engine --out "$out/engine-check"
export RACK_DIR="$PWD/Rack-SDK"
python3 -B tests/four_v2/sonic.py module --out "$out/module-check"
python3 -B tests/four_v2/sonic.py both --out "$out/combined"
```

Use a fresh output folder. For the investigation on macOS arm64, first export `FOUR_BUILD_FLAGS='-stdlib=libc++ -march=armv8-a+fp+simd -mmacosx-version-min=10.9'` to match the existing Rack SDK build. Recheck against `make -Bn plugin.dylib` when the toolchain changes. The builder uses `-O3 -funsafe-math-optimizations -fno-omit-frame-pointer` with symbols and no sanitizers. Use the same settings on both sides.

The immutable reference is `e92e8540b2064f695b296af97073672923ac5394`. Do not advance it after optimisations. Its archived sources and current `src` are built separately with the same driver. The check verifies compiler dependencies, per-frame input fingerprints, repeatability across independent original launches, and every sample starting at frame zero. Engine samples are oscillator units. Module samples are actual main-output volts; the module check requires the SDK and Rack library. Missing SDK is a failure for `both`.

## Frozen workloads

`tests/four_v2/cases.h` and `drive.h` define 18 engine and 36 module cases. Positive IDs denote engine or Additive, negative IDs Legacy. Absolute IDs 1–16 are display algorithms, cycling 44.1/48/96 kHz and 1/4/8/16 voices. Each lasts two seconds: static, 2 Hz, 173 Hz, then pitch modulation with tuning changes, in equal quarters. All fold types, zero/fade-in/active Fold, Warp sweep, internal/external PM, Ratio/Fixed and feedback are exercised. Module ports transition from disconnected through mono broadcast (including zero voltage and zero attenuation) to polyphonic bipolar modulation with clipping. Coverage fields are decimal bit masks for fold types, stages and active CV destinations (7, 15, 131071 for module sweeps). Input hash combines explicit scalar bits, not padding.

IDs 17/18 run eight seconds at 48 kHz with 0.97 feedback. Operator 1 (carrier) or 2 (routed modulator) returns after two seconds. Inspect phase and feedback history every quarter second while muted and require nonzero signal after re-entry. Compare the entire output to the original; do not assume a muted operator silences other routes or clears the DC blocker.

`docs/four-v2-evidence/sonic.json` stores the original-only hashes and build context. Rebuild both sides with a matched compiler, libraries, flags and platform. A historical mismatch after local bitwise success writes `drift.json` and exits nonzero. Compare the original on both toolchains and verify input and driver hashes before assigning cause. Never automatically regenerate the committed record.

Success produces `manifest.json` with source, toolchain, workload, input and output identity. A mismatch exits nonzero; inspect the retained little-endian frame-major float32 renders and the first differing frame/lane (zero based), bits, values, peak location, RMS and one-second windows. No tolerance, realignment or loudness adjustment. Inspect accumulating feedback errors, use aligned spectra if helpful and supplement with listening; none override a mismatch.
