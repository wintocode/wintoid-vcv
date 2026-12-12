# FourV2 shared operator reads — investigation result

**Decision: rejected.** The small polyphonic benefit did not justify consistent mono regressions or the more complicated first-lane implementation. Reconsider only if new profiling evidence or a materially different approach changes that trade-off. The production tree is back at the accepted sine-only implementation. The [candidate diff](four-v2-evidence/control-reads.patch) is evidence, not applied code. No changes to the original sonic pin or the [first optimisation](four-v2-warp-results.md). Listening remains deferred.

## Controlled timings

Apple M5 Pro, macOS arm64, Apple clang 21, Rack 2.6.6 SDK, 48 kHz. Full module median ns per host frame across all lanes. Positive savings mean lower time. The incremental column uses sine-only as the denominator; cumulative uses the immutable original. Both compare directly to the candidate, not to different measurement sessions.

| Workload | Voices | Original | Sine only | Both | Incremental | Cumulative |
|---|---:|---:|---:|---:|---:|---:|
| Default sine | 1 | 320.5 | 321.3 | 330.2 | −2.76% | −3.03% |
| Default sine | 4 | 1243.3 | 1243.5 | 1249.5 | −0.48% | −0.50% |
| Default sine | 8 | 2468.5 | 2473.7 | 2465.7 | +0.33% | +0.12% |
| Default sine | 16 | 4931.0 | 4952.5 | 4918.7 | +0.68% | +0.25% |
| Static complex | 1 | 393.3 | 370.8 | 379.0 | −2.22% | +3.63% |
| Static complex | 16 | 6069.9 | 5744.2 | 5671.5 | +1.27% | +6.56% |
| Heavy Additive | 1 | 420.1 | 391.6 | 395.6 | −1.01% | +5.84% |
| Heavy Additive | 16 | 6627.7 | 6158.4 | 6052.7 | +1.72% | +8.68% |
| Heavy Legacy | 1 | 413.5 | 377.2 | 382.8 | −1.48% | +7.44% |
| Heavy Legacy | 16 | 6435.1 | 5862.7 | 5764.1 | +1.68% | +10.43% |

[Raw data](four-v2-evidence/control-reads.csv): 10 [workloads](four-v2-performance.md) × two layers × three builds × 12 rounds. Each of the six build orders occurs twice per workload and layer. Fresh processes, one warm-up batch per combination, seeded case ordering, 1,048,576 lane samples per batch. Module scaled MAD 0.19–0.76%. Mono default was slower in 11/12 comparisons; all three other mono cases were slower in 12/12. Default 16 voices improved in 12/12, but saved only 34 ns per frame, about 0.16 percentage points of one core at 48 kHz. Heavy 16-voice gains were larger but still below 2%. The engine did not change from sine-only; the replay timings serve as a noise control, not evidence of additional engine savings.

## Why the implementation matters

The sine-only `FourV2::process` emitted loads inside the lane loop for parameter IDs 14–29 and 38–53. Moving those values into the existing shared preparation loop made the Legacy denominator loop-invariant. With the SDK's unsafe math flags the compiler emitted a reciprocal outside the loop and multiplication inside, rather than division. Reject this version: Legacy algorithm 1, mono 44.1 kHz first differed at frame 22,051 (0.107621029 vs 0.107620046 V); 66,149 differing samples, peak 5.80 V and RMS 0.56 V. No tolerance or compiler flag changes.

The timed variant filled the existing common base arrays and four local attenuverter arrays on lane zero. `otool -tvV` showed the four parameter groups gated on lane zero (blocks at 0x17490, 0x178e8, 0x17d40, 0x18198) with per-lane Legacy divides intact. No persistent state, new smoothing path or change to independent CV processing. An immediate write between lanes takes effect next sample for that control. The Rack-linked test injected a change after lane zero, failed on the previous implementation and passed on the candidate, in both modes. This does not imply simultaneous atomic reads of all controls.

The candidate passed 54/54 [bitwise sonic cases](four-v2-sonic.md), all existing portable and Rack-linked tests and full-length matched input and sample comparisons in the three-way harness. The first layout's failure illustrates why a source-level arithmetic match alone is insufficient. No Windows inference.

## Reproduction

From the repository root, use a disposable export of the sine-only tree with this measurement driver. The original checkout supplies Git objects only. Do not apply the evidence patch to the accepted production tree.

```sh
export RACK_DIR="$PWD/Rack-SDK"
tmp=$(mktemp -d)
git archive 1d447e2 | tar -x -C "$tmp"
cp tests/four_v2/warp_compare.py "$tmp/tests/four_v2/"
patch -d "$tmp" -p1 < docs/four-v2-evidence/control-reads.patch
export GIT_DIR="$(git rev-parse --absolute-git-dir)"
cd "$tmp" || exit 1
export FOUR_BUILD_FLAGS='-stdlib=libc++ -march=armv8-a+fp+simd -mmacosx-version-min=10.9'
python3 -B tests/four_v2/warp_compare.py --controls --before 1d447e20ac73bb6c02df754247b8257c2c83d851 --out "$(mktemp -d)/comparison"
```

## Final Rack comparison

[Simultaneous readings](four-v2-performance.md#final-simultaneous-rack-comparison) showed 0–0.1 percentage point less CPU for eight-voice default sine with sharing, 0.2 points less for heavy Additive and 0.4 points less for heavy Legacy versus sine-only. The meter cannot reliably resolve the small mono differences at 0.1-point resolution. The repeated three-build timings above are the basis for rejection, not an extrapolation from the eight-voice snapshots.
