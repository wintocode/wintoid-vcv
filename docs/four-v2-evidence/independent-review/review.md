# FourV2 performance: independent review of c596ae3

**Decision:** keep the retained Warp change. There is evidence for two small, local experiments, not for replacing the synthesis kernel. For sustained pitches there is a third, higher-upside but higher-risk possibility. I found no demonstrated further 6–9% saving and no credible general shortcut around the eight distinct sine evaluations in active four-operator sine PM. No new optimisation was implemented or timed in this review.

The reference is `e92e8540b2064f695b296af97073672923ac5394`, not the immediately preceding revision. The only production source difference from that object is the location of the sine evaluation in `src/FourV2/dsp.h:345–371`. The [archived results and workload definitions](#evidence-locations) below describe the unmodified build at `c596ae3`. The ranking is historical, not an implementation plan.

## What changed my assessment

1. P1 is a poor definition of active sine PM, though it proved a reasonable cost proxy on this machine. Its operators all start in unison, with three zero Output levels, no self-feedback and no effective PM. W0 is not a pure sine test either: all four Fold amounts are 0.4. The permanent sonic sweeps **do** start with active dry sine PM and feedback, but they are not the timing runs.
2. The compiled PM path does nearly the same work with or without most modulation. It selects between already-computed possibilities. Reading just the C++ `if` statements makes it look more selective than it is. The simple sine path already avoids the morph, PolyBLEP and folding arithmetic.
3. The original mono Instruments export has inline frames that help identify useful targets beyond library calls. The much-quoted old heavy `sinf` shares are neither current shares nor savings estimates. The heaviest real opportunity for held notes might be frequency *preparation*, not exponentials alone.

## Measured current behaviour

Apple M5 Pro, AC, macOS arm64 27.2.1, Apple clang 21, Rack SDK 2.6.6. Same C++11, `-O3`, `-funsafe-math-optimizations`, frame pointer and stock SDK target settings as the archived investigation. No added CPU tuning. 48 kHz. Full Rack-linked `FourV2::process` benchmark; **not** in-host meters. Median ns per host frame including all voices. Engine is the separately timed effective-input replay, not a subtraction.

| Input | Module 1 | Module 16 | Engine 1 | Engine 16 |
|---|---:|---:|---:|---:|
| P1 factory sine | 314 | 4,885 | 278 | 3,826 |
| Serial 4 → 3 → 2 → 1 sine PM | 318 | 4,927 | 278 | 3,952 |
| Same, Feedback 0.35 on all | 324 | 5,027 | 286 | 4,397 |
| Four parallel sine carriers, algorithm 7 | 316 | 4,912 | 278 | 3,904 |
| Three modulators into one carrier, algorithm 10 | 316 | 4,906 | — | — |
| Serial, Feedback 0.35, alternating Ratio/Fixed | 327 | 5,031 | — | — |
| Same plus Fold 0.4 (old W0) | 384 | 5,946 | — | — |
| Serial sine, audio-rate levels, feedback, depth and external PM, Additive | 339 | 5,309 | 293 | 4,535 |
| Same inputs, Legacy | 345 | 5,310 | 294 | 4,526 |

**Recipe.** P1's pitch spacing, Ratio Coarse 5–8, all levels 0.6, PM Depth 0.65, Warp and Fold zero, no feedback or modulation cables except where stated. For the dynamic rows use the P3 feeder, feedback knobs 0.35, Output and Feedback CV at alternating ±0.6, PM Depth CV 0.5 and external PM 0.4, Warp/Fold inputs disconnected. The [settings patch](settings.patch) records the temporary changes to `tests/four_v2/bench.cpp` in `Work::prepare` before the timer. `checks.json` maps each row to the benchmark case, `FOUR_SETTINGS` if any, voices, frames, stream and audio hashes. The stock engine replay executable reads the corresponding `inputs.bin`. The generated module and engine code matched the stock workload binary apart from relocations/data locations. No capture wrapper in timed executables.

**Protocol.** Two-second initial warm-up, one warm-up batch per combination, nine fresh-process rounds, seeded shuffle/reversal, 1,048,576 lane samples per batch. All cases start from fresh state. No overhead subtraction. The feeder is inside the timed module loop for P3/P3L: controls were about 6 ns mono / 83 ns at 16 voices, versus 1 / 14 ns for static settings. Relative scaled MAD was below 1.26% throughout this grid. System scheduling was uncontrolled. Treat small differences as unresolved. The 16-voice stack costs about 23.65% of one real-time core; a 5% reduction would need to save **246 ns/frame, or 15.4 ns/voice**. This is a useful hurdle, not a performance prediction.

**Controls that separate causes:**

- Algorithm 7 versus 1: only 0.3% between 16-voice module medians, stack slower in 5/9 rounds. This does not put a 0.3% bound on removing routing work: the current build evaluates the same possible routes in both. Similarly, the ~2% stack difference with feedback on is not the price of calculating feedback; that calculation already runs when off. Changing feedback also changes the sine arguments.
- With an identical 18-buffer feeder and identical captured engine inputs and output bytes, connecting the 17 modulation destinations at zero attenuation instead of leaving them disconnected increased 16-voice time from 4,991 to 5,277 ns (+5.7%) Additive and 5,002 to 5,299 ns (+6.0%) Legacy. Mono: +2.8% / +4.7%. All four changes had the same sign in 9/9 rounds. This is real port/composition cost for an extreme cable pattern, **not** a saving available on unpatched voices. Connected 0 V with nonzero attenuation is not equivalent to a disconnected input in Legacy.
- Isolating Fold: with algorithm 7 and feedback zero, every operator has the same sine argument sequence with and without Fold. Engine replay at 16 voices went from 3,895 ns dry to 4,685 ns at Fold 0.4 with types 0/1/2/0 (+20.3%); all Symmetric / Asymmetric / Soft Clip were 4,667 / 4,719 / 4,695 ns. In a second test only the final carrier of algorithm 1 changed Fold, with its own feedback off and the other three operators unchanged. Dry / Symmetric / Asymmetric / Soft Clip: 4,334 / 4,486 / 4,580 / 4,491 ns. The waveform shaping is costly even with the incoming sine trajectory fixed. There is no evidence that one fold type or one function accounts for most of it. Bypassing audible shaping is not an optimisation.
- Isolating pitch modes: a replay-only control used identical dynamic PM with all ratios 1:1 and base equal to the compiled Fixed frequency at Coarse 8.5, versus all Fixed at that setting. Same audio bits, 4,504 vs 4,544 ns at 16 voices (+0.91%). The two routes both do substantial work; optimising Fixed `expf` alone is not the same as reusing the whole result. `probes.csv` contains nine rounds per group; maximum scaled MAD 0.50%.

## Compiler and profile evidence

I recalculated the 432 baseline, 864 Warp and 720 control-read rows in `docs/four-v2-evidence/`. The published decisions hold. Full-module heavy Warp gains were 6.35/7.07% Additive and 8.99/9.22% Legacy, mono/16, each winning 9/9. The simultaneous Rack comparison was 17.5 → 16.4% at eight voices for both heavy patches, unchanged at eight voices for P1. Shared reads saved 0.68% on P1 at 16 voices but cost 2.76% mono; all four mono workloads lost. The alternate hoist changed Legacy division to reciprocal multiplication and failed the original comparison. Do not reopen it.

The 16-lane P3/P3L streams have 4,331 / 886 of 16,384 operator settings at or below 1/3 Warp. The retained implementation avoids ~74% / ~95% of the original eight sine calls there, but none on dry sine PM. The original 54–57% heavy module `sinf` self samples did not translate to a comparable speedup. Do not use that share to appraise the current build.

I read the archived `sample` reports and Instruments exports under `.superpowers/four-v2-checks/`. The original mono default feasibility export (`benchmark.qAosRj/profile.xml`) has 9,698 stacks containing the engine out of 9,999 rows. Resolving inline frames once per stack: frequency or increment 1,057, feedback 664, routing gather 557, `engine_unit` 561; `sinf` leaf 1,430. These are **clues**, not a partition of execution time. Some PCs dominate, inline attribution is imperfect, and default mono is neither active poly PM nor a post-change profile. The Rack export contains 326 FourV2-related stacks, not a meter distribution. A fresh `sample` of my own active-stack benchmark was denied; no elevated access, live Rack attachment or new meter claim.

The following is a static path walk through `otool -tvV` of the **current** optimised module (`engine.dis` here). For a normal sample time, four Ratio operators, Warp = Fold = 0, following both passes yields about 1,678 executed engine instructions per voice, **excluding** the bodies of the eight `sinf` calls, their stubs, and the Rack front end. This is a count, not cycles or a speedup model. Out-of-order overlap, critical-path latency, branches, compiler placement and code size matter.

| Work in that path | Compiled evidence, addresses relative to module image | Significance |
|---|---|---|
| Routed PM | `0x8834…0x888c`, 23 instructions × 8 | Four mask loads, multiply and three fused adds with selects per target. 32 source candidates per voice/frame, not 32 actual edges. |
| Feedback | `0x8890…0x88c4`, 14 × 8 | Eight scalar divisions at `0x88b4`, even for 0.0. Of 13 engine divisions on this path, the others are four Ratio divides and one rate bound. |
| Previous signal copy | `0x873c…0x8788`, 20 × 2 | Compiler already packs these checks, but copies and clamps remain. |
| Warp/Fold bypass | `0x8940…0x8948`, `0x8a14…0x8a1c`, 6 × 8 | A pure-sine-only branch removing these checks would leave the actual PM and sine costs. |
| Wrap | `0x891c…0x893c` and preparation | Four state and eight modulated wraps use truncation, subtraction, correction and guards; no `_fmodf` call. Phase advance already uses rounded-down subtraction. |
| Fold active | `0x8b64…0x8b80`, `0x87bc…0x87e0` | Type is clamped again; the blend is computed then selected even above fade-in. This is absent on the dry path. |

The source has two PM helpers; only `prepared_operator_pm_cycles` is hot. The loop filling four safe arrays in the defensive `operator_pm_cycles` is **not** on the render path. Similarly, Tune and four Fine conversions are already shared per frame; V/Oct is per lane. The compiler has hoisted the rate limit division out of the operator loop. Only what survives compilation matters.

## Risk-adjusted opportunities

Ranges below are judgement about **possible incremental full-module time reductions on this Mac in favourable workloads**. They size experiments, not measured gains or confidence intervals. Zero or a regression is possible for every row. Do not add them. Confidence describes payoff; evidence that the listed work actually executes is stronger.

| Rank | Candidate | Favourable payoff | Sonic / regression risk | Complexity | Confidence |
|---|---|---:|---|---|---|
| 1 | Exact-zero feedback bypass | ~1–4% if all four off; no direct saving with all on | Low–medium | Low | Medium |
| 2 | Exploit feed-forward routing and simplify history access | ~1–4% across patches | Medium | Low–medium if kept local | Medium–low |
| 3 | Reuse exact completed phase increments on unchanged pitches | ~3–7% held pitch; zero or negative on continuous pitch changes | Medium–high | Medium | Low–medium |
| 4 | Avoid duplicate bounded-control preparation at the Rack/engine boundary | Low single digits | Medium | Medium | Low |
| 5 | Avoid redundant Fold setup/blending outside the fade | Low single digits on Fold-heavy patches; zero dry | Medium | Low to medium | Low |

**1 — Feedback, not operator suspension** (`src/FourV2/engine.h:161–178,263–276`, `dsp.h:190–200,299–302`). With finite sanitised previous signal and amount exactly zero, the input product is a signed zero. The rational clip maps that product to the same signed zero. Preserve that product and the subsequent addition rather than substituting an arbitrary positive zero, and continue updating the raw waveform history on both passes. No epsilon, no skip based on Output and no external PM shortcut. For nonzero feedback the product is in [−1,1], so the clip's ±3 saturation arms are unreachable here, but **not** in the Fold caller. The compiler may turn a condition into a select retaining the divide. Look for an actual bypass in emitted code. Dynamic feedback crossing zero and all-on patches are the essential counterexamples to a free win.

**2 — Fewer candidate routes, not a graph engine** (`model.h:ALGORITHMS`, `dsp.h:267–296`, `engine.h:243–280`). Every table edge has source > target. Only 6 of 16 matrix positions can ever contribute per pass; the actual tables use 0–4. In algorithm 1 only 6 of 32 candidates contribute across both passes. Limit the internal gather to possible higher sources in the same ascending order. A variable-trip loop can be slower than Clang's fixed selects. Avoid changing the generic helper's contract for arbitrary algorithms, duplicating 16 kernels or pre-rounding weighted outputs. Separately, the only use of `previous[]` is the current operator's own value. It is untouched until that operator is evaluated and already clamped at entry or at the preceding pass's output. Reading that scalar before overwriting it is sufficient. Keep the new raw signal, not the Output-scaled signal. The history simplification alone is probably very small; test changes separately.

**3 — Pitch preparation, not an approximate oscillator** (`engine.h:180–209,238–239`, `FourV2.cpp:454–485`). The same four increments already serve both passes. Across frames, the whole effective pitch key repeated on all 4,096 cyclic lane transitions in each 16-voice P3, P3L and both dynamic sine streams. These workloads modulate timbre, not pitch. The work includes Ratio quantisation, conversions, division, bounds, finite checks and scaling. Reusing the *final* increment bundle for a lane could remove most of that on a hit without changing the PM graph. This is the highest conditional upside but requires exact comparison of sample time, base frequency, all modes, Coarse and effective Fine inputs, proper reset/rate/lane handling and immediate recomputation on change. Tune and V/Oct enter through base frequency. No control-rate clock. Avoid padding comparisons. Pitch vibrato, slides, noisy CV and live edits could make every call miss. A substantial result must survive those workloads, including mono; I would defer persistent state without such evidence.

**4 — Boundary duplication** (`FourV2.cpp:478–540`, `engine.h:216–244`). The Rack adapter already supplies bounded finite values for the 16 operator destinations. The out-of-line public engine clamps all of them again; the current path spends roughly 160 instructions loading/checking/storing those values. Not all can disappear. Consider this only if a single synthesis body and a defensive standalone entry remain obvious. Do not assume finite raw Rack inputs or valid arbitrary engine state. A duplicated trusted engine, changed inter-lane parameter reads or changed Legacy expression placement would be too expensive in maintenance or risk. This is distinct from sharing knob loads.

**5 — Fold** (`dsp.h:236–263`). The measured 20% cost increase above is the entire audible effect and surrounding control flow, not free time. Some setup is per host frame, not per pass. A local separation of fade-in work from full-strength Fold is interesting only if the compiler no longer executes the blend on the full-strength path without introducing more expensive transitions. Re-clamping the prepared type is another small redundancy. Do not rewrite triangle folding with a mathematically equivalent expression or remove the 0.02 fade.

## Bitwise red lines and decision criteria

- Do not replace `sinf` with an approximation, oscillator recurrence, lookup table, new math library or changed range reduction. Unison reuse on P1 is not representative of independently modulated voices. Do not run fewer operators or oversamples, skip idle lanes based on CV/Output, or down-clock controls.
- The emitted Ratio path multiplies Fine × base × numerator **then divides** by denominator (`0x8150…0x8158`, `0x84b0…0x84b8`). With the actual first lane, 261.63f, Fine 1, ratio 2:3, 48 kHz, the increment bits are `0x3aee2435`. Multiplying by a pre-rounded float 2/3 gives `0x3aee2436`. A table of rounded ratios is unsafe. Likewise, pre-scaling routed outputs can split existing fused adds and change bits; feedback amplifies differences. Keep the original reduction order and check the binary.
- A generic floor-based replacement for remainder is not a portable signed-zero proof, especially at negative integral phases. Small negative fractions can round to 1 when corrected. Preserve extreme and non-finite handling. The Apple code generation does not predict other libm/compiler targets, especially MetaModule.
- Fresh `test_sonic.py`: 5/5. Fresh `sonic.py both`: 18 engine and 36 module cases matched the pin, its repeat render and the frozen manifest. These compare every float from startup, including signed zero, across 16 algorithms, three rates, four widths, mode-specific CV schedules and high-feedback mute/re-entry. This is strong regression coverage, not proof for all inputs. The optional historical file was present. Positive activity after re-entry and sparse history probes are not a bytewise comparison of every internal state.
- The additional 26 module workload/width combinations matched the pin and the engine replays scaled to volts for every sample, with matched effective streams. All 13 extra replay-only controls matched the pinned engine; those are not extra independent Rack or native-unit sonic cases. There is no optimisation candidate in these checks.
- For any future authorised trial: compare sonic output to the same immutable pin; compare performance to the current retained build. Include exact ±0 feedback, one active operator's feedback among otherwise zero amounts, on/off transitions after silent periods, all multi-source algorithms and explicit phase/feedback state comparisons. For pitch reuse, force per-frame misses as well as hits, mode and rate switches, resets and lane shrink/re-growth. Preserve existing invalid-state tests. For Fold, test adjacent representable amounts around 0 and 0.02. Reject any unexplained bit change. Require interleaved full-module wins outside variation with no consistent mono or dynamic penalty; profiles and instruction counts alone are insufficient. Rebuild both sides per toolchain. No Windows, MetaModule or listening claim.

**Stop condition:** If another change must save at least as much as the retained Warp optimisation across a broad range of patches, stop here. If modest gains are useful, the first two local ideas merit consideration before introducing any cache or second kernel.

## Evidence locations

See the [original investigation](../../four-v2-performance.md), [Warp results](../../four-v2-warp-results.md), [shared reads](../../four-v2-control-reads.md) and [sonic method](../../four-v2-sonic.md). Raw traces, binaries and ABI-dependent input buffers are not portable fixtures. The archive contains:

- [Diagnostic timings](diagnostic.csv) and [input and voltage hashes](checks.json). For the historical driver, apply [settings.patch](settings.patch) only to a disposable export of `c596ae3`. Build the capture, module and engine executables as in `tests/four_v2/build.py`. Use each record's `case`, `voices`, 48000 Hz and `frames`, setting `FOUR_SETTINGS` to `settings` or **unsetting** it for null. Capture once per key, then run module and engine in that key's directory. `live-module` denotes the Rack-linked benchmark, not a Rack meter. The CSV records only the layers timed. `ns / frames` gives ns per host frame; `rep` and `seq` preserve the round and order.
- [Engine-only timings](probes.csv) and [probe hashes](probe-checks.json). Start with the captured input named below and apply the listed substitutions to every lane and frame. Preserve all other fields and the frame/voice order. These are replay controls, not alternative synthesis implementations.
- [Sonic run manifest](sonic/manifest.json), with local paths replaced by `$ROOT` and `$REVIEW`. This is a run record, not a replacement for [the frozen reference](../sonic.json).
- `otool -tvV` function listings: [engine in the current module benchmark](engine.dis), [Rack adapter](module.dis) and [engine in the original feasibility benchmark](orig-engine.dis). Addresses in the table above omit the `0x100000000` image base. These are compiler outputs, not source dependencies.

| Probe prefix | Starting capture | Substitutions |
|---|---|---|
| `probe-parallel` | `parallel-P1-16` | Fold variants on all operators |
| `probe-last` | `mixed-P1-16` | Set operator 1 Feedback to zero; Fold variants on operator 1 only |
| `probe-normal` | `mixed-P1-16` | Fold variants on all operators |
| `probe-freq` | `dynamic-P3-16` | Base 268.26971435546875 Hz in every lane. `ratio`: all Ratio, Coarse 5. `fixed`: all Fixed, Coarse 8.5. |

For Fold variants, `dry` keeps zero Fold; otherwise use 0.4. `mixed` retains the captured types; `sym`, `asym`, `soft` select 0, 1, 2 respectively on the affected operators. All CSV values are the original measurements, with line endings normalised.
