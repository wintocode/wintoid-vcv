# FourV2: exact-zero feedback bypass

**Rejected.** This trial used [Warp alone](four-v2-warp-results.md) as its baseline. The later [routing and history change](four-v2-routing.md) does not include the bypass. The [trial patch](four-v2-evidence/feedback/bypass.patch) is evidence, not production code. With all feedback off, the packaged plugin saved 3.32% mono and 3.86% at 16 voices on an active four-operator serial sine patch. With feedback on the first modulator in the chain (operator 4), those savings fell to 0.25% and 1.02%. With two feedback operators, the mono benefit disappeared.

The guard was local, skipped the division and passed the bitwise checks. It failed the regression criterion: **all 14 packaged workloads with feedback continuously active on every operator were slower**, in 160 of 168 matched rounds. Their 0.30–0.97% losses were small, but systematic and comparable to several partial-feedback gains. At 16 voices, two feedback operators saved 28 ns/frame while heavy Additive cost 36 ns/frame more. Every polyphonic engine-only median also regressed. The best case does not justify that trade-off. No routing, history simplification or caching trial is included.

## Permanent sine PM workloads

`python3 -B tests/four_v2/measure.py sine --out "$(mktemp -d)"` runs the opt-in module and replay benchmarks. Add `--prepare-only` to check capture and short renders without timing. `python3 -B tests/four_v2/test_feedback.py` checks the effective inputs, including which feedback amounts actually reach zero. Use the SDK and flags below. This is separate from the [sonic checks](four-v2-sonic.md).

All S cases: 48 kHz, V/Oct = 0.04 V × zero-based lane, algorithm 1 (4 → 3 → 2 → 1), Ratio Coarse 5–8, Output 0.6 on all four, PM Depth 0.65, Warp and Fold zero, Additive, no modulation cables unless specified. Feedback is 0.35 on the named operators and zero elsewhere. Run mono and 16 voices, also 4 and 8 for S0/S1/S2.

| ID | Feedback | Variation |
|---|---|---|
| S0 | Off | Active serial PM, not factory unison |
| S1 / SC | 4 / 1 | Top modulator / final carrier |
| S2 / S4 | 4 and 2 / all | Two or four active |
| SM | All | Alternating Ratio / Fixed |
| SP / SF | Off | Algorithm 7, four parallel carriers / algorithm 10, three modulators into one carrier |
| SA / SL | All | Audio-rate Additive / Legacy; effective feedback never reaches zero |
| SX | All knobs zero | Same CV as SA; effective feedback is exactly zero half the time |

SA, SL and SX use the [P3 feeder](four-v2-performance.md#initial-48-khz-baseline): phase-offset 3 V peak sines, 1–3 cycles per 256 frames, alternating ±0.6 Output and Feedback attenuverters, PM Depth CV 0.5, external PM 0.4, Warp and Fold ports disconnected. All 14 overlapping mono/16-voice input and voltage SHA-256 pairs matched the [archived recipes](four-v2-evidence/independent-review/checks.json): stack → S0, feedback → S4, mixed → SM, parallel → SP, fan → SF, dynamic → SA/SL.

## Packaged plugin results

Apple M5 Pro on AC, macOS arm64 27.2.1, Apple clang 21, Rack SDK 2.6.6. A single SDK-linked executable loaded one unpacked `plugin.dylib` per process, obtained FourV2 through plugin registration and called the virtual `Module::process`. No embedded FourV2 process or engine symbol in the driver. These are wall-clock measurements of the actual packaged code, **not Rack meter readings**. No host scheduling, UI, listening or other platform claim.

Median ns per host frame including all lanes. Positive percentages mean less time. Incremental = 100 × (1 − trial / Warp); cumulative = 100 × (1 − trial / original), calculated from unrounded medians in this run. The trial includes Warp. Cumulative gains on heavy patches come from Warp, not the bypass.

| Serial sine PM | Voices | Original | Warp | Trial | Incremental | Cumulative |
|---|---:|---:|---:|---:|---:|---:|
| S0 off | 1 | 311.85 | 311.67 | 301.33 | +3.32% | +3.37% |
| | 4 | 1225.62 | 1225.71 | 1179.10 | +3.80% | +3.80% |
| | 8 | 2437.52 | 2436.58 | 2342.92 | +3.84% | +3.88% |
| | 16 | 4866.44 | 4868.00 | 4680.08 | +3.86% | +3.83% |
| S1 op 4 | 1 | 316.21 | 315.94 | 315.15 | +0.25% | +0.34% |
| | 4 | 1234.50 | 1235.58 | 1224.24 | +0.92% | +0.83% |
| | 8 | 2452.98 | 2456.25 | 2431.58 | +1.00% | +0.87% |
| | 16 | 4904.11 | 4908.85 | 4858.98 | +1.02% | +0.92% |
| SC op 1 | 1 | 313.26 | 313.48 | 304.48 | +2.87% | +2.80% |
| | 16 | 4889.28 | 4889.19 | 4723.55 | +3.39% | +3.39% |
| S2 ops 4, 2 | 1 | 318.21 | 317.89 | 318.35 | −0.14% | −0.04% |
| | 4 | 1241.91 | 1243.65 | 1238.10 | +0.45% | +0.31% |
| | 8 | 2470.28 | 2473.55 | 2460.58 | +0.52% | +0.39% |
| | 16 | 4935.09 | 4941.84 | 4913.87 | +0.57% | +0.43% |
| S4 all | 1 | 320.71 | 320.38 | 323.50 | −0.97% | −0.87% |
| | 16 | 4970.25 | 4979.52 | 5000.81 | −0.43% | −0.62% |

S0 at 16 voices saved 188 ns/frame, about 0.90 percentage points of one real-time core at 48 kHz. Feedback position matters: SC and S1 both bypass six divisions per voice/frame but do not give the same saving. The number of skipped divisions alone does not predict runtime.

| Other workloads | Incremental mono / 16 | Cumulative mono / 16 |
|---|---:|---:|
| SP parallel | +1.64% / +1.99% | +1.75% / +1.91% |
| SF three into one | +2.24% / +2.60% | +2.17% / +2.54% |
| SM mixed frequency | −0.61% / −0.52% | −0.57% / −0.57% |
| SA dynamic Additive | −0.47% / −0.30% | −0.44% / −0.46% |
| SL dynamic Legacy | −0.67% / −0.44% | −0.79% / −0.67% |
| SX switching | +1.37% / +1.62% | +1.45% / +1.57% |
| P1 factory sine | +1.88% / +2.08% | +1.88% / +1.84% |
| P2 static complex | −0.68% / −0.67% | +5.19% / +4.58% |
| P3 heavy Additive | −0.48% / −0.61% | +5.89% / +6.40% |
| P3L heavy Legacy | −0.62% / −0.60% | +8.24% / +8.19% |

## Cross-checks and decision

The first [three-build run](four-v2-evidence/feedback/paired.csv) compiled the module into each executable as usual and separately replayed the captured engine inputs. The [packaged run](four-v2-evidence/feedback/packages.csv) above checked the divergence between layers with a common driver. Compare within a run; do not subtract costs across contexts. The precise cause of the difference is unresolved.

| Case | Linked module incremental mono / 16 | Linked module cumulative mono / 16 | Replay incremental mono / 16 |
|---|---:|---:|---:|
| S0 | +4.03% / +4.52% | +3.81% / +3.89% | +5.54% / −2.34% |
| S1 | +1.04% / +1.78% | +0.65% / +1.27% | +2.07% / −2.97% |
| SC | +3.41% / +4.08% | +3.15% / +3.48% | +4.81% / −1.50% |
| S2 | +0.70% / +1.27% | +0.28% / +0.69% | +1.43% / −2.34% |
| S4 | −0.26% / +0.19% | −0.68% / −0.41% | +0.73% / −2.21% |
| SX | +1.96% / +2.37% | +1.48% / +1.69% | +2.86% / −3.69% |
| P3 | −0.29% / −0.43% | +5.40% / +5.64% | −0.02% / −0.32% |
| P3L | −0.40% / −0.36% | +7.63% / +7.73% | +0.19% / −0.90% |

The linked module lost 65/72 P2/P3/P3L pairs, the packaged plugin 71/72. Packaged all-on cases also include S4/SM/SA/SL. Their losses are measured costs, not just a lack of speedup. Engine replay lost 248/252 polyphonic pairs, with median slowdowns from 0.32% to 5.47% across 21 cases. The replay loop has different memory accesses and work between engine calls. Its results are not a Rack prediction, but they argue against assuming a portable gain.

Each run: 36 workload/width combinations, 1,048,576 lane samples per batch, fresh processes and state, one unrecorded warm-up batch per combination/build/layer, 12 shuffled rounds with all six build orders twice. No subtraction of feeder or digest costs. Scheduling uncontrolled. Relative scaled MAD stayed below 0.45% linked module, 0.27% replay and 0.36% packaged. All captured inputs matched across builds. All full-length outputs, including engine replay scaled to volts and the separately loaded packages, matched the immutable original; all timed digests agreed (2,592 linked/replay and 1,296 packaged records). Raw rows retain round, order within the file, frames, time, control and digest.

## Correctness and compiled path

Only `prepared_operator_pm_cycles` changed in the trial. The branch uses the per-operator, per-lane amount *after* CV composition and sanitisation on each sample. No epsilon, knob shortcut, new state, operator suspension or change to either oversampled pass. Nonzero amounts use the existing calculation. Zero times a finite previous waveform is a signed zero, which the rational clip preserves. Only when the routed sum is itself zero can adding that product change its bits.

- Returning the product at zero inside `calc_feedback` did **not** bypass the divide. Apple Clang emitted `fdiv` before `fcmp`/`fcsel`. Unconditionally adding either the product or clipped value had the same problem.
- Omitting the whole addition at zero did branch, but lost the sign distinction in 18/6,144 direct PM probes. For example a negative routed contribution rounded to −0 by fused arithmetic; adding +0 should give +0. The first difference was probe index 1, operator index 1 (`00000000` vs `80000000`), despite identical audio and zero numeric error. This version was discarded. No timings from it are included in the tables or CSVs.
- The measured candidate retained the product addition when feedback and the routed sum were both zero. In the [unpacked plugin disassembly](four-v2-evidence/feedback/feedback.dis), `fcmp` at `0x19e3c` and `b.eq` at `0x19e40` jump to `0x19e84`, past `fdiv` at `0x19e68`. The zero path conditionally performs `fmadd` at `0x19e90`. The linked module likewise branches at `0x100008e84` over `0x100008eac`; the replay branches at `0x100002144` over `0x10000216c`. Eight feedback divisions avoided per all-off voice/frame; unrelated divisions remain.

Both the trial and retained code passed the portable sanitizer and Rack-linked checks, [54 frozen renders, three audio-plus-state transitions and 6,144 direct PM values](four-v2-sonic.md). No change to the pin or the previous fingerprints. The trial was built and installed only under temporary development profiles, not the normal Rack profile. No browser verification.

## Reproduction

From the repository root at the revision containing this report, on the investigation Mac. Use a disposable export for the rejected candidate. The measured driver is preserved at `c09131b`; production there and at the starting revision `cf9f957` matches the Warp baseline `1d447e2`. The comparison builds original `e92e8540b2064f695b296af97073672923ac5394` and Warp from Git, and trial from the disposable tree. The target flags are the SDK defaults on this Mac, not tuning for other machines.

```sh
set -e
root=$PWD
out=$(mktemp -d)
ev=$root/docs/four-v2-evidence/feedback
export RACK_DIR="$root/Rack-SDK"
export FOUR_BUILD_FLAGS='-stdlib=libc++ -march=armv8-a+fp+simd -mmacosx-version-min=10.9'
mkdir "$out/trial"
git archive c09131bd24fc8365fa111ff1256e29caf46e1c73 | tar -xf - -C "$out/trial"
patch -d "$out/trial" -p1 < "$ev/bypass.patch"
(
  export GIT_DIR="$(git rev-parse --absolute-git-dir)" GIT_WORK_TREE="$out/trial" GIT_INDEX_FILE="$out/index"
  cd "$out/trial"
  git read-tree c09131b
  python3 -B tests/four_v2/sonic.py both --out "$out/sonic"
  python3 -B tests/four_v2/warp_compare.py --feedback \
    --before 1d447e20ac73bb6c02df754247b8257c2c83d851 --out "$out/paired4"
)
```

To reproduce the package check, continue in the same shell. The [driver patch](four-v2-evidence/feedback/package-driver.patch) changes only the temporary executable. Legacy restores an old-style module JSON without `data`; both modes are verified before timing. The [runner](four-v2-evidence/feedback/package_check.py) checks each full render and uses a second seed and order schedule.

```sh
(
  cd "$out"
  for tree in paired4/pinned paired4/source trial; do
    (
      cd "$tree"
      make -j4
      make install PLUGINS_DIR="$PWD/isolated/plugins"
      mkdir unpacked
      zstd -dc dist/*.vcvplugin | tar -xf - -C unpacked
      cmp dist/wintoid/plugin.dylib unpacked/wintoid/plugin.dylib
    )
  done
  cp trial/tests/four_v2/bench.cpp dylib.cpp
  patch -p1 < "$ev/package-driver.patch"
  awk '/^    enum ParamId / {print "struct IDs {"; ids=1} /^    enum LightId / {print "};"; exit} ids' \
    trial/src/FourV2/FourV2.cpp > ids.h
  c++ -std=c++11 -fPIC -g -O3 -funsafe-math-optimizations -fno-omit-frame-pointer \
    -Wall -Wextra -Wno-unused-parameter -stdlib=libc++ -march=armv8-a+fp+simd \
    -mmacosx-version-min=10.9 -DFOUR_MODULE -I"$RACK_DIR/include" -I"$RACK_DIR/dep/include" \
    -I"$root/src" -L"$RACK_DIR" -lRack dylib.cpp -o dylib
  PYTHONPATH="$out/trial/tests/four_v2" python3 -B "$ev/package_check.py"
)
```

Unpacked plugin SHA-256 in build order: original `734329bba8aa9ed8b3ea21e993bf13d9c56b8eab03825d0e0ea95a0ec1cdb6f1`, Warp `ea1519edac65a5a8bbaf3d704d701ea1c5562388d5192ba114df6962c842f762`, rejected trial `a94cc6dd554275d296717ab919543c249854c9551c6892be6753ae98606c2953`. Build paths and signatures may change on reproduction.
