# FourV2: feed-forward routing and previous output

**Accepted and retained in `7ffcf22`.** The [shorter gather and removal of the duplicate history clamp](four-v2-evidence/routing/routing-clamp.patch) keep the per-pass history snapshot and existing compiler flags. The combined trial took less time than Warp alone in **504/504 matched packaged-plugin pairs** across 36 workloads and voice counts. At 16 voices, active serial sine PM with feedback off went from 4.96 to 4.37 µs/frame (11.92% less time); with feedback on all four operators, from 5.04 to 4.47 µs (11.20%). Heavy Additive and Legacy saved 9.88% and 9.81% on top of Warp, or 16.06% and 17.83% against the original.

The trial started from Warp only (`2d7c3e5`), **not** the [rejected feedback bypass](four-v2-feedback.md). It changes only `src/FourV2/engine.h`. No special case for silence, sine, zero feedback, specific algorithms or modulation modes. No additional state, caching, intrinsics, tuning flags, change to the DC blocker or change to the two oversampled passes. The results below are from isolated builds, not a live Rack meter or a prediction for other CPUs.

## Adversarial sonic follow-up

The [independent comparison with the immutable original](four-v2-evidence/routing/adversarial/README.md) found no differing bits in **45,219,840 lane samples and 497,418,240 state values** across the engine, Additive and Legacy, or in the separately loaded packages' module voltages. Both schedules exercised all 256 ordered algorithm pairs. The rejected history rewrite failed in filter state while Master was still muted.

The removed clamp is redundant by induction: reset histories are zero and both passes always store a clamped, unscaled waveform. The original clamped that value twice before feedback; the candidate still clamps on read. Both scalar and four-element compiled checks preserved every binary32 encoding in the valid interval. This proof does not extend to arbitrary compiler transformations. Even the original changed bits across optimisation settings; within each tested setting the candidate matched its own build of the original. Keep the exact-bit gate and repeat it on each target before acceptance.

## What each change bought

- **[Routing alone](four-v2-evidence/routing/routing.patch):** all 36 packaged medians improved, 503/504 wins, median saving across rows 9.87%. All 16 tables have `source > destination`. Operators still run 4 → 1. For each target the prepared PM helper starts at the next higher source and accumulates **upwards**, not in evaluation order. Six matrix positions can matter per pass, down from sixteen. The existing table test selects actual edges. No pre-rounded products. The general `gather_modulation` and `operator_pm_cycles` helpers still accept arbitrary routing. The prepared path requires the engine tables.
- **[History alone](four-v2-evidence/routing/clamp.patch):** all 36 medians improved, 469/504 wins, median 1.49%. Only the redundant entry read, clamp and write of each `prevOutput` were removed. Pass one still sanitises the incoming history on read, before any use. Both passes snapshot history and write back the new clamped raw waveform unconditionally, even at zero Output. Feedback reads the previous pass, not the current waveform or the level-scaled result.
- **Both versus routing alone:** all 36 medians improved, 466/504 wins, median 1.45%. Some individual history gains are comparable to run variability; the consistent direction across the grid matters more than the last decimal place. The combined result is measured, not a sum of percentages.
- **[Fixed lower bound](four-v2-evidence/routing/fixed.patch):** skipping just operator 1 as a source reduced candidate checks to twelve per pass, but retained an unrolled chain of conditional selects. Only 16/36 medians improved; median saving −0.08%, range −1.24% to +0.66%. Even with the duplicate clamp removed the median saving was just 0.57%. Reject this alternative.

### Why parallel carriers differ from a serial stack

The [Warp binary](four-v2-evidence/routing/warp.dis) loads and computes candidate contributions even for absent edges (`0x19dfc`–`0x19e50`). A chain of `fcsel` instructions selects each running total. The [combined binary](four-v2-evidence/routing/routing-clamp.dis) tests the route before loading its waveform. `b.ne` at `0x19d84` skips both loads and the fused accumulation at `0x19d90`. The variable loop does introduce machine branches, but no extra source-level dispatch or duplicated DSP. There are 12 candidate checks per voice/frame, not 32. In algorithm 7 no routed product executes. Algorithms 1 and 10 both execute six, but 1 has a four-operator dependency chain and 10 has three independent modulators feeding one carrier.

This removes unnecessary dependencies on earlier waveforms. More overlap between independent operators is a plausible explanation for the size of the parallel gain, **not** a measured cycle attribution. The compiler also changed instruction placement and the form of the existing saturation checks. Feedback division is still present at `0x19de4` and executed even for zero feedback. Phase advances at `0x19d44`–`0x19d58`, dry sine calls `sinf` at `0x19f24`, raw history is written at `0x19d20` and the operator loop ends only after operator 1. The outer loop tests for the second pass at `0x19c38`. The dry sine path still performs eight sine evaluations per voice/frame.

## Why the history array stays

Three history-only experiments removed `previous[]`: [reuse the output array](four-v2-evidence/routing/history.patch), [read the current operator's state directly](four-v2-evidence/routing/direct.patch), and [initialise the shared array once outside the preparation loop](four-v2-evidence/routing/once.patch). **None was timed.** They matched every prepared PM value, phase, raw operator output and DC input in the [differential probe](four-v2-evidence/routing/probe.cpp), yet each changed 31,947 output samples and 31,947 DC output states. First probe difference: zero-based frame 6, `3ee1131e` versus `3ee1131f`. The first frozen engine render for the first two variants already differed at frame 4 (`be11df8a` versus `be11df8b`). The third stopped at the probe.

The filter source did not change. At 48 kHz the original and Warp computed the rounded product `R * prevOutput` separately before adding `input - prevInput`. Removing the snapshot let this compiler emit `fmadd` instead. Replaying the recurrence from each trace's preceding state matched all 32,768 frames with separate rounding for the original (11,767 mismatches with fusion), and with fusion for the shared-array trial (11,707 mismatches with separate rounding). The combined candidate retains separate `fmul.s` and `fadd` at `0x1a160` and `0x1a164`. Do not change the filter or relax the bitwise criterion to rescue a history rewrite.

## Packaged results

Apple M5 Pro on AC, macOS 27.2.1 arm64, Apple clang 21, Rack SDK 2.6.6, 48 kHz. One SDK-linked driver loaded each independently installed, unpacked plugin and called its registered FourV2 module. See the [P workloads](four-v2-performance.md#initial-48-khz-baseline) and [S workloads](four-v2-feedback.md#permanent-sine-pm-workloads). P1 is the default, not an active serial patch. S0/S1/SC/S2/S4 are serial with feedback off, on operator 4, on operator 1, on 4 and 2, or on all four. SM mixes Ratio and Fixed. SP is parallel and SF is three into one. SA/SL are audio-rate Additive/Legacy, SX repeatedly crosses zero.

Medians in ns/host frame including all lanes. Δ columns are the isolated changes against Warp. Positive means less time: `100 × (1 − candidate median / reference median)` using unrounded timings. The final column uses `e92e8540b2064f695b296af97073672923ac5394` measured in the **same** run. No rounding or summing earlier Warp percentages.

| Case | Voices | Original | Warp | Routing Δ | History Δ | Both | Both vs Warp | Both vs original |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| P1 | 1 | 315.19 | 314.30 | +9.81% | +1.76% | 278.14 | +11.50% | +11.76% |
| P1 | 16 | 4841.53 | 4862.23 | +10.82% | +1.58% | 4289.71 | +11.77% | +11.40% |
| P2 | 1 | 387.26 | 361.97 | +8.47% | +1.09% | 326.65 | +9.76% | +15.65% |
| P2 | 16 | 5913.56 | 5604.36 | +8.81% | +1.31% | 5025.45 | +10.33% | +15.02% |
| P3 | 1 | 410.31 | 383.78 | +8.00% | +1.53% | 347.60 | +9.43% | +15.28% |
| P3 | 16 | 6468.51 | 6024.66 | +8.55% | +1.74% | 5429.68 | +9.88% | +16.06% |
| P3L | 1 | 405.17 | 368.04 | +8.26% | +1.31% | 332.84 | +9.56% | +17.85% |
| P3L | 16 | 6290.63 | 5730.91 | +8.55% | +1.81% | 5168.80 | +9.81% | +17.83% |
| S0 | 1 | 315.00 | 314.86 | +9.80% | +1.41% | 278.67 | +11.49% | +11.53% |
| S0 | 4 | 1237.08 | 1238.78 | +10.44% | +1.36% | 1096.67 | +11.47% | +11.35% |
| S0 | 8 | 2464.19 | 2460.15 | +10.32% | +1.35% | 2181.84 | +11.31% | +11.46% |
| S0 | 16 | 4929.41 | 4957.18 | +10.82% | +1.79% | 4366.21 | +11.92% | +11.43% |
| S1 | 1 | 319.80 | 319.38 | +9.57% | +1.38% | 284.45 | +10.94% | +11.06% |
| S1 | 4 | 1246.58 | 1248.28 | +10.10% | +1.61% | 1108.22 | +11.22% | +11.10% |
| S1 | 8 | 2484.06 | 2480.04 | +9.88% | +1.35% | 2199.85 | +11.30% | +11.44% |
| S1 | 16 | 4970.06 | 4975.01 | +10.19% | +1.90% | 4402.75 | +11.50% | +11.41% |
| SC | 1 | 316.33 | 316.60 | +9.78% | +1.43% | 281.70 | +11.02% | +10.95% |
| SC | 16 | 4950.67 | 4944.11 | +10.38% | +1.15% | 4393.57 | +11.14% | +11.25% |
| S2 | 1 | 322.02 | 322.28 | +9.41% | +1.96% | 286.32 | +11.16% | +11.09% |
| S2 | 4 | 1257.09 | 1256.25 | +9.88% | +1.78% | 1114.28 | +11.30% | +11.36% |
| S2 | 8 | 2494.99 | 2496.61 | +10.09% | +0.80% | 2213.86 | +11.33% | +11.27% |
| S2 | 16 | 5002.19 | 4988.99 | +9.81% | +1.09% | 4449.85 | +10.81% | +11.04% |
| S4 | 1 | 325.50 | 324.62 | +9.86% | +1.55% | 288.87 | +11.01% | +11.26% |
| S4 | 16 | 5041.96 | 5035.16 | +10.20% | +1.79% | 4471.29 | +11.20% | +11.32% |
| SM | 1 | 327.38 | 327.61 | +10.14% | +1.97% | 289.27 | +11.70% | +11.64% |
| SM | 16 | 5030.30 | 5054.04 | +10.51% | +2.32% | 4463.79 | +11.68% | +11.26% |
| SP | 1 | 315.16 | 314.39 | +55.43% | +1.48% | 135.29 | +56.97% | +57.07% |
| SP | 16 | 4910.37 | 4906.69 | +50.96% | +1.39% | 2346.04 | +52.19% | +52.22% |
| SF | 1 | 314.97 | 316.29 | +39.40% | +1.51% | 186.58 | +41.01% | +40.76% |
| SF | 16 | 4926.61 | 4950.62 | +36.97% | +1.19% | 3091.04 | +37.56% | +37.26% |
| SA | 1 | 338.90 | 339.02 | +8.41% | +1.67% | 304.03 | +10.32% | +10.29% |
| SA | 16 | 5290.56 | 5297.27 | +9.52% | +1.42% | 4725.71 | +10.79% | +10.68% |
| SL | 1 | 343.72 | 343.66 | +9.36% | +1.10% | 306.52 | +10.81% | +10.82% |
| SL | 16 | 5347.22 | 5340.78 | +9.78% | +1.49% | 4738.78 | +11.27% | +11.38% |
| SX | 1 | 329.82 | 330.22 | +9.21% | +1.35% | 294.00 | +10.97% | +10.86% |
| SX | 16 | 5170.66 | 5176.63 | +9.93% | +1.74% | 4594.71 | +11.24% | +11.14% |

## Independent checks

The [packaged run](four-v2-evidence/routing/package.csv) used seven builds, 14 rounds, 3,528 measurements. Each build occupied each position twice and followed each other build twice per workload. Relative scaled MAD (1.4826 × MAD / median) across the build/workload rows had median 0.59%, maximum 1.60%. At both widths the slowest combined SP batch was faster than the fastest Warp SP batch. These unusually large parallel savings are **not** representative of a serial patch.

A separate [linked-module and engine replay run](four-v2-evidence/routing/repeat.csv) compared Warp, routing, history and both. Twelve rounds, each position and each ordered neighbouring pair three times per workload and layer, 3,456 measurements. All 36 medians improved for **each** change separately and together in both layers. Combined versus Warp won 432/432 linked-module pairs (median saving across rows 11.72%) and 431/432 engine pairs (15.66%). Against routing alone, the combined trial won 404/432 and 422/432 respectively. Maximum relative scaled MAD was 1.74% linked, 2.08% replay. Do not pool the layers or subtract timings across runs.

A [routing diagnostic](four-v2-evidence/routing/topology.csv) changed only the algorithm index in captured mono S0 inputs, using the same replay binaries. With Warp the 16 medians spanned just 280.91–282.39 ns/frame. With both changes, the medians grouped by the number of operators on the **longest chain**, not just edge count:

- Four operators (1): 238.06 ns/frame, 15.60% saved.
- Three (2, 3, 8, 11, 14, 16): 192.99–199.29 ns, 29.43–31.58% saved.
- Two (4, 5, 6, 9, 10, 12, 13, 15): 137.63–147.91 ns, 47.47–51.09% saved.
- One (7): 109.20 ns, 61.13% saved. The separate linked **module** saved 57.01% mono and 52.37% at 16 voices here, confirming the packaged result.

Two further replays changed the algorithm field of SA on a shuffled 256-frame schedule, each algorithm 16 times, common to all lanes. Savings were 26.58% mono and 23.07% at 16 voices. These are stress tests of the engine, not a claim about available module CV controls. All 18 diagnostic renders matched the original in full. The combined trial won 144/144 pairs over eight alternating rounds (288 timings, maximum relative scaled MAD 0.72%).

The [effective input and voltage hashes](four-v2-evidence/routing/checks.json) cover all 36 main combinations. For every build, the captured input streams and every float of all three full-length renders (package, linked module, engine replay in volts) matched the original before timing. Each batch used a fresh process and state, 1,048,576 lane samples and no subtraction of feeder or digest cost. Both main runs excluded one warm-up per job and shuffled the workload order. All timed digests matched the previous benchmark schedule. The unpacked `__TEXT,__text` sections matched the corresponding unstripped builds used for disassembly. Background scheduling was uncontrolled.

All five timed alternatives passed [54 frozen renders, the three audio-plus-state transition renders and 6,144 PM edge checks](four-v2-sonic.md), the portable sanitizer suite and the Rack-linked tests. The additional differential probe included cancellation, non-finite and out-of-range initial histories, changing algorithm every frame, muted operators, self-feedback and external PM. Reversing accumulation in a disposable control broke 1,606/65,536 PM values; suppressing muted history writes corrupted raw history and 32,735 audio frames. The five valid trials matched every probe bit against the original. No new reference replaces the pin.

[Reproduction instructions, source patches, analysis and raw measurements](four-v2-evidence/routing/README.md). Builds used isolated package directories. These trial measurements are not Rack meter readings. See the [simultaneous Rack engine comparison](four-v2-performance.md#simultaneous-rack-engine-comparison) for the retained build.

## Production verification

`7ffcf22` changes only `src/FourV2/engine.h`. Its source hash matches the [combined trial](four-v2-evidence/routing/artifacts.json); the rebuilt plugin and installed package had the same executable `__TEXT,__text` as that trial. The full sonic suite, differential probe, portable sanitizer and Rack-linked tests passed again. The production rerun matched all 17 [adversarial records](four-v2-evidence/routing/adversarial/checks.json), including the compiler controls. The rejected history rewrite still failed in both state and audio. No compiler flags, reference hashes or driver inputs were changed. [Fresh target verification](four-v2-sonic.md#fresh-verification-on-each-target) is required for Windows and MetaModule; neither was tested here.
