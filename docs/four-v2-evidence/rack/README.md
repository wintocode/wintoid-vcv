# Simultaneous FourV2 Rack engine measurements

[Results](../../four-v2-performance.md#simultaneous-rack-engine-comparison) · [Native meter records](meters.csv) · [Patch definitions and audit](paired.py) · [Measurement driver](meter.cpp)

Run `python3 -B docs/four-v2-evidence/rack/paired.py` from the repository root to check the recorded schedule and recompute the table. No SDK needed to read the CSV. The driver is a measurement artifact for **Rack SDK 2.6.6, macOS arm64**. It is not part of the plugin or a general-purpose Rack host.

## What ran

- Original `e92e8540b2064f695b296af97073672923ac5394` versus production `7ffcf2235821a959aca39cbe7226469dc18a5e2b`, including Warp **and** the feed-forward routing and history change. Apple M5 Pro on AC, macOS 27.2.1 arm64, Apple clang 21.0.0. Same SDK Makefile and flags on both sides. No counters or changes to either binary. Only the original's unpacked **manifest** name and slug were changed so Rack could register both.
- One `rack::engine::Engine` per launch, 48 kHz, one engine thread, CPU meter enabled. Rack loaded a patch via `Engine::fromJson` and processed the modules, sources, cables and sink on its real-time fallback thread (800-frame blocks). No Audio module, device, hardware buffer or GUI. These are **Rack's own module meters**, not timers around manual calls to `process()` and not desktop Rack Pro observations.
- The isolated Rack Pro 2.6.6 development profile unpacked the new package. With the app's library path supplied, both builds and the patch loaded, but Rack Pro remained at engine frame zero. No measurements from that attempt, no browser or whitelist result, and no changes to the normal profile. The measurements here use the SDK's `libRack.dylib` and the two unpacked packages, not the Pro application library.
- The [driver](meter.cpp) links only the SDK, not FourV2. Each worker verifies the module and cable counts and records the actual `Module::process` image, loaded controls and modulation mode for each FourV2. For this ABI `dladdr` on virtual slot 2 identified `FourV2::process` at image offset `0x16d2c` in the two distinct paths. `nm` and `otool -tvV` confirmed the local call at `0x17200` to each image's own `four_v2::engine_process` at `0x19514`. The image offset check is deliberately build-specific. Do not assume this vtable layout or these offsets on other targets.

| Loaded binary | SHA-256 |
|---|---|
| Original | `7f2836b149b204025b5c7dc7ff79456b50f3abbce966994e5637c534fddd3075` |
| Retained | `0b4a9d3f88a40c561da3bd7bca36a845c80a4f86647a93dbb3b35407e4c398f0` |
| Rack SDK | `55dd40f7dff09a6ed7b93374b150f33931034d3754c128da7b209ea37b6aaf1c` |
| Fundamental 2.6.4 | `a12611d70cbd61f0d77a1bedd92653ed2c2615ef0dff46f7ce1798383ffe9cc9` |

Build paths and signatures can affect whole-file hashes. Both plugins' executable text sections matched the corresponding [packaged trial](../routing/artifacts.json). The original and retained measurement UUIDs were `6C142D74-A086-37E8-9258-BD8336AE1CE0` and `AD8B5F53-F1D3-39CD-A4D5-803173902D4E` respectively.

## Patch and data layout

One pair per row, sharing all sources. One patch contains mono, 4 and 8 voices; a separate patch holds the 16-voice pair to keep total load below saturation. Mono has no pitch cable. For polyphony, unpatched Fundamental 8vert gains of `0.004 × lane` feed Merge for `0.04 V × lane`. P1 uses default controls. [S0, S1, S4, SP and SF](../../four-v2-feedback.md#permanent-sine-pm-workloads) use all four sine operators, Coarse 5–8 in Ratio, Output 0.6 each and PM Depth 0.65. S0/S1/S4 use algorithm 1 with feedback off, 0.35 on operator 4, or 0.35 on all four. SP uses algorithm 7 and SF algorithm 10, both without feedback. [Heavy P3/P3L controls](../../four-v2-performance.md#initial-48-khz-baseline) with Additive/Legacy use one default Fundamental VCO sine per row, pitched by the same Merge when polyphonic. Fan the sine to all 17 destinations and external PM. This is the earlier Rack recipe, not the independent phase offsets used in batch timing.

A test-only sink checks output widths and compares the two cabled voltages as float32 bits on every channel every frame. It checks for a changing signal, both polarities of the heavy drive, matched input voltages and expected connections. The first two frames include cable initialisation. No generator, cable or sink costs are subtracted from either module reading; they are outside Rack's per-module timer but included in overall engine load.

- Three shuffled rounds, seed `72923`, reversing the pair within each row between rounds. Each job is a fresh process. Jobs are zero-based; rounds, updates and voice counts are one-based. `first` records which build is first in patch order. `original_s` and `retained_s` are always in that order regardless of placement.
- Rack 2.6.6 samples every 37th frame and writes a new mean duration in seconds to its 32-slot module meter every 1,298 samples. The sink reads each completed slot on the engine thread one frame after the update. Verify the index and 48,026-frame spacing. Each job saves 18 updates including the first three for warm-up. Only updates 4–18 contribute to timing. `engine_average` and `engine_peak` are concurrent whole-engine fractions, not additional module readings.
- Per 15-update window, convert the two means to meter percentages with `seconds × 48000 × 100`. Compute relative time saved as `100 × (1 − retained / original)` **within** that window. Give both orders equal weight: average rounds 1 and 3 (same order), then average with round 2. Apply the same weights independently to the two absolute readings. The relative result is therefore not necessarily the ratio of the displayed averages. Report the range of the three window savings, not a confidence interval. No inferred missing voice counts or summing of optimisation percentages.

## Window results

Original and retained are absolute module meter percentages. R1–R3 and the final column are **relative savings**. Each settled window covers 15.008 seconds of engine time; fallback sleeps and scheduling make elapsed wall time longer. Background scheduling was uncontrolled. Compare only within a pair, not between separately clocked patches or against an audio-interface deadline.

| Case | Voices | Original | Retained | R1 | R2 | R3 | Equal-order saving |
|---|---:|---:|---:|---:|---:|---:|---:|
| P1 | 1 | 2.07% | 1.83% | 9.61% | 13.11% | 10.40% | 11.56% |
| P1 | 4 | 7.81% | 6.93% | 11.94% | 10.77% | 11.43% | 11.23% |
| P1 | 8 | 15.66% | 13.76% | 11.84% | 12.44% | 11.81% | 12.14% |
| P1 | 16 | 26.76% | 23.65% | 11.76% | 11.40% | 11.85% | 11.60% |
| S0 | 1 | 2.04% | 1.81% | 13.50% | 8.30% | 13.76% | 10.96% |
| S0 | 4 | 7.73% | 6.83% | 11.67% | 11.34% | 12.24% | 11.65% |
| S0 | 8 | 15.39% | 13.62% | 11.52% | 11.64% | 11.23% | 11.51% |
| S0 | 16 | 26.34% | 23.35% | 11.08% | 11.45% | 11.47% | 11.36% |
| S1 | 1 | 2.07% | 1.85% | 8.31% | 12.48% | 9.10% | 10.59% |
| S1 | 4 | 7.81% | 6.91% | 11.30% | 11.67% | 11.05% | 11.42% |
| S1 | 8 | 15.48% | 13.76% | 10.97% | 11.19% | 11.06% | 11.10% |
| S1 | 16 | 26.12% | 23.16% | 11.31% | 11.35% | 11.29% | 11.32% |
| S4 | 1 | 2.10% | 1.85% | 13.92% | 9.50% | 14.15% | 11.77% |
| S4 | 4 | 7.90% | 6.99% | 11.37% | 11.72% | 11.31% | 11.53% |
| S4 | 8 | 15.60% | 13.93% | 11.15% | 10.46% | 10.93% | 10.75% |
| S4 | 16 | 26.77% | 23.76% | 11.34% | 11.41% | 10.75% | 11.23% |
| SP | 1 | 2.66% | 1.42% | 44.39% | 48.60% | 43.86% | 46.36% |
| SP | 4 | 10.03% | 4.79% | 53.31% | 51.52% | 52.47% | 52.20% |
| SP | 8 | 19.92% | 9.66% | 52.48% | 50.86% | 51.94% | 51.53% |
| SP | 16 | 32.88% | 15.86% | 52.14% | 51.38% | 52.21% | 51.78% |
| SF | 1 | 2.33% | 1.53% | 38.96% | 30.94% | 36.29% | 34.29% |
| SF | 4 | 8.80% | 5.36% | 38.83% | 38.75% | 40.00% | 39.08% |
| SF | 8 | 17.50% | 10.74% | 38.27% | 38.59% | 39.00% | 38.61% |
| SF | 16 | 29.47% | 18.44% | 37.32% | 37.45% | 37.47% | 37.42% |
| P3 | 1 | 2.11% | 1.76% | 12.66% | 18.85% | 14.34% | 16.18% |
| P3 | 4 | 8.04% | 6.86% | 14.15% | 15.11% | 14.04% | 14.60% |
| P3 | 8 | 15.69% | 13.61% | 13.04% | 13.60% | 12.70% | 13.24% |
| P3 | 16 | 31.54% | 26.91% | 13.51% | 14.89% | 15.50% | 14.70% |
| P3L | 1 | 2.10% | 1.76% | 19.64% | 13.75% | 17.62% | 16.19% |
| P3L | 4 | 8.11% | 6.82% | 16.11% | 15.54% | 16.27% | 15.86% |
| P3L | 8 | 15.78% | 13.50% | 14.96% | 14.18% | 14.50% | 14.45% |
| P3L | 16 | 31.94% | 26.74% | 15.92% | 16.43% | 16.32% | 16.28% |

The retained build was faster in 1,439 of 1,440 settled updates and all 96 windows. The one slower update was mono P1 in round 3. All 501,391,440 settled lane voltages matched bitwise. Mono savings depend more on placement than polyphonic savings; e.g. S0 gave 8.30% with the retained module first versus 13.50% and 13.76% with it second. These are local measurements, not a guarantee of a particular saving.

Whole-engine averages at settled updates ranged from 36.4% to 69.4%. Two 16-voice jobs reported block peaks over 100%: Legacy job 39 (108.73%) and default job 47 (128.72%). Keep both in the scheduled results. [Separate same-order repeats](repeat.csv) peaked at 68.75% and 54.01% and saved 16.37% and 11.83% respectively, within 0.06 percentage points of the two affected windows. No repeat was substituted or pooled.

## Reproduce on the measurement Mac

Bash from the repository root, with the full Git history and Rack SDK. Use a fresh directory without spaces. This does not launch the GUI, contact the Library or modify a normal Rack profile. No build, sampling or other benchmark during measurement. Allow about 16 minutes.

```sh
set -euo pipefail
root=$PWD
ev=$root/docs/four-v2-evidence/rack
export RACK_DIR="$root/Rack-SDK"
out=$(mktemp -d /private/tmp/four-meters.XXXXXX)
mkdir "$out/plugins"
for name in wintoidOriginalCheck wintoid; do
  rev=e92e8540b2064f695b296af97073672923ac5394
  if test "$name" = wintoid; then rev=7ffcf2235821a959aca39cbe7226469dc18a5e2b; fi
  mkdir "$out/$name"
  git archive "$rev" | tar -xf - -C "$out/$name"
  (
    cd "$out/$name"
    make -j4
    make install PLUGINS_DIR="$PWD/packages"
    zstd -dc packages/*.vcvplugin | tar -xf - -C "$out/plugins"
    cmp dist/wintoid/plugin.dylib "$out/plugins/wintoid/plugin.dylib"
  )
  if test "$name" = wintoidOriginalCheck; then
    mv "$out/plugins/wintoid" "$out/plugins/$name"
    jq '.slug="wintoidOriginalCheck" | .name="wintoid original check"' \
      "$out/$name/plugin.json" > "$out/plugins/$name/plugin.json"
  fi
done
app='/Applications/VCV Rack 2 Pro.app/Contents/Resources'
zstd -dc "$app/Fundamental-2.6.4-mac-arm64.vcvplugin" | tar -xf - -C "$out/plugins"
shasum -a 256 "$out"/plugins/*/plugin.dylib "$RACK_DIR/libRack.dylib"
for f in "$out"/plugins/wintoid*/plugin.dylib; do
  nm -n "$f" | c++filt | grep -E 'FourV2::process\(|four_v2::engine_process\('
done
c++ -std=c++11 -fPIC -O2 -I"$RACK_DIR/include" -I"$RACK_DIR/dep/include" \
  -L"$RACK_DIR" -lRack -o "$out/meter" "$ev/meter.cpp"
python3 -B "$ev/paired.py" "$out"
```

`-O2` above applies only to the independent reader. Neither production plugin is rebuilt by the reader. It uses internal SDK meter APIs and produces deprecation warnings. Verify the binary identities and offsets before interpreting any new results. The wrapper writes the generated patch files and a new `meters.csv` under `$out`, not over the recorded data.

## Outstanding desktop check

The retained build still needs a simultaneous desktop meter comparison against the immutable original. The headless engine results do not fulfil this requirement. In a working, authorised Rack Pro session, use a fresh test profile. Run the package preparation above through the `nm` loop in a normal terminal. The following generates desktop patches without the test-only sink or its cables. It does not require running the headless comparison. Close Rack before launching the isolated session.

```sh
PYTHONPATH="$ev" python3 -B - "$out" <<'PY'
import json, sys
from pathlib import Path
from paired import CASES, patch
out = Path(sys.argv[1])
for case in CASES:
    for widths in ([1, 4, 8], [16]):
        p = patch(case, widths, False)
        p['modules'] = [m for m in p['modules'] if m['id'] != 90]
        p['cables'] = [c for c in p['cables'] if c['inputModuleId'] != 90]
        (out / f'{case}-{widths[-1]}.vcv').write_text(json.dumps(p))
with (out / 'settings.json').open('x') as f:
    json.dump(dict(cpuMeter=True, sampleRate=48000, threadCount=1, frameRateLimit=30,
                   cableOpacity=.08, autoCheckUpdates=False, showTipsOnLaunch=False), f)
PY
(cd "$out" && DYLD_LIBRARY_PATH="$app" "$app/../MacOS/Rack" \
  --dev --system "$app" --user "$out" "$out/S0-8.vcv")
```

Left = original, right = retained. `*-8.vcv` has three rows (1, 4, 8); `*-16.vcv` one pair. Verify both builds load and meters advance before recording readings. After settling, record paired meter percentages over three 15-second intervals per patch, including host average/peak and the Rack version, rate and thread count. Desktop readings round to 0.1 percentage point. Keep them separate from this dataset. A blank window, stopped engine or missing module is not a result.
