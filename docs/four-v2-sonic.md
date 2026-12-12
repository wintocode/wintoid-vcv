# FourV2 sonic regression

Run from the repository root. No timing harness, profiler, host or audio interface required. The engine check needs Git history, tar, Python 3.9+, a C++11 compiler and `otool` (macOS) or `ldd` (Linux), not the Rack SDK.

```sh
out=$(mktemp -d)
python3 -B tests/four_v2/test_sonic.py
env -u RACK_DIR python3 -B tests/four_v2/sonic.py engine --out "$out/engine-check"
```

Use a fresh output folder. For the investigation on macOS arm64, first export `FOUR_BUILD_FLAGS='-stdlib=libc++ -march=armv8-a+fp+simd -mmacosx-version-min=10.9'` to match the existing Rack SDK build. Recheck against `make -Bn plugin.dylib` when the toolchain changes. The builder uses `-O3 -funsafe-math-optimizations -fno-omit-frame-pointer` with symbols and no sanitizers. Use the same settings on both sides.

The immutable reference is `e92e8540b2064f695b296af97073672923ac5394`. Do not advance it after optimisations. Its archived sources and current `src` are built separately with the same driver. The check verifies compiler dependencies, per-frame input fingerprints, repeatability across independent original launches, and every sample starting at frame zero. Initial controls: one second of 48 kHz sine at 220 Hz plus 17 Hz per lane, mono and four voices. Engine samples are oscillator units.

Success produces `manifest.json` with source, toolchain, workload, input and output identity. A mismatch exits nonzero; inspect the retained little-endian frame-major float32 renders and the first differing frame/lane (zero based), bits, values, peak location, RMS and one-second windows. No tolerance, realignment or loudness adjustment. Inspect accumulating feedback errors, use aligned spectra if helpful and supplement with listening; none override a mismatch.
