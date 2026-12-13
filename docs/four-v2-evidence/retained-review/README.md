# FourV2: final review of the retained implementation

**Recommendation: close the optimisation workstream and keep `7ffcf22` unchanged.** The strongest remaining general lead is how the engine validates bounded operator controls. The strongest conditional lead is pitch preparation on held notes. Neither has demonstrated a material full-module saving. The latter would introduce state and extra work precisely where continuously changing pitch prevents reuse. No cache, trial optimisation, change of compiler flags or production edit was made.

The [desktop Rack Pro comparison](../rack/README.md#outstanding-desktop-check) is still outstanding. The previous headless engine comparison measured the actual Rack meters. This investigation instead measured the full `process()` of the independently loaded **packaged** plugin and, separately, the standalone engine. These are not desktop readings, listening tests or incremental speedups. [Protocol, controls, raw data and profiling limits](protocol.md).

## All algorithms, conventional sine PM

Median **ns per host frame, all voices**, 48 kHz, M5 Pro, eight fresh-process rounds. S0 and S4 are [dry sine controls](../../four-v2-feedback.md#permanent-sine-pm-workloads): Ratio Coarse 5–8, Fine 0 cents, Output 0.6 on every operator, PM Depth 0.65, Warp and Fold zero, pitch 0.04 V × zero-based lane. Feedback either off or 0.35 on all four. Only the displayed algorithm changes within a sweep. Chain counts operators on the longest feed-forward path; edges exclude self-feedback. No assumption that fewer carriers means less work.

| Algorithm | Chain | Edges | Carriers | S0 mono | S0 ×4 | S0 ×8 | S0 ×16 | S4 mono | S4 ×4 | S4 ×8 | S4 ×16 |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 4 | 3 | 1 | 280 | 1,102 | 2,194 | 4,412 | 289 | 1,131 | 2,252 | 4,484 |
| 2 | 3 | 3 | 1 | 235 | 931 | 1,870 | 3,749 | 250 | 970 | 1,935 | 3,878 |
| 3 | 3 | 3 | 1 | 240 | 944 | 1,879 | 3,755 | 249 | 964 | 1,917 | 3,845 |
| 4 | 2 | 2 | 2 | 183 | 755 | 1,523 | 3,096 | 205 | 813 | 1,635 | 3,319 |
| 5 | 2 | 3 | 3 | 186 | 760 | 1,519 | 3,042 | 208 | 814 | 1,621 | 3,279 |
| 6 | 2 | 1 | 3 | 176 | 716 | 1,438 | 2,903 | 191 | 751 | 1,500 | 3,040 |
| 7 | 1 | 0 | 4 | 137 | 578 | 1,162 | 2,368 | 153 | 600 | 1,204 | 2,455 |
| 8 | 3 | 3 | 2 | 243 | 975 | 1,928 | 3,855 | 262 | 1,021 | 2,033 | 4,109 |
| 9 | 2 | 4 | 2 | 190 | 773 | 1,540 | 3,110 | 209 | 822 | 1,643 | 3,315 |
| 10 | 2 | 3 | 1 | 188 | 760 | 1,516 | 3,077 | 204 | 798 | 1,587 | 3,203 |
| 11 | 3 | 2 | 2 | 240 | 934 | 1,860 | 3,738 | 246 | 954 | 1,903 | 3,801 |
| 12 | 2 | 2 | 2 | 184 | 735 | 1,461 | 2,952 | 194 | 753 | 1,507 | 3,018 |
| 13 | 2 | 2 | 3 | 187 | 733 | 1,454 | 2,923 | 201 | 781 | 1,545 | 3,120 |
| 14 | 3 | 3 | 2 | 242 | 958 | 1,914 | 3,836 | 255 | 997 | 1,986 | 4,015 |
| 15 | 2 | 3 | 2 | 185 | 740 | 1,483 | 2,971 | 203 | 787 | 1,572 | 3,152 |
| 16 | 3 | 4 | 1 | 242 | 971 | 1,936 | 3,879 | 259 | 1,012 | 2,008 | 4,015 |

At each width and feedback setting the **medians** for different chain lengths do not overlap. Algorithms 1 and 10 both have three edges and one carrier but take 4.41 versus 3.08 µs at 16 voices with feedback off. Algorithm 9 has **more** edges than 1 but takes 3.11 µs. The pattern is consistent with overlap of independent operations, not proof of cycle attribution. Algorithm 7 is a different sound, not a shortcut for algorithm 1.

Serial S0 costs 280.3 / 275.5 / 274.2 / 275.8 ns per voice at 1 / 4 / 8 / 16 voices. At 16 voices this is 15.74× mono, or 211.8 ms per audio second. Algorithm 7 costs 136.9 / 144.5 / 145.3 / 148.0 ns per voice and 113.6 ms per audio second at 16 voices. Polyphony does not amortise most of the oscillator work. In the separate [engine replays](replay.csv), mono/16 S0 took 234/3,231 ns serial versus 107/1,971 ns parallel. The ordering by chain length held in both feedback sweeps. S4 serial took 244/3,721 ns in replay. The relative effect of changing feedback differs across layers; neither the S4−S0 difference nor module minus replay isolates a function's cost.

[1,632 package timings](timings.csv), 608 replay timings. Relative scaled MAD across package groups: median 0.65%, maximum 2.92%; replay 0.09% and 0.51%. The control loop was at most 2.04% and 0.84% of the respective group medians. No subtraction or outlier removal. Serial S0 at 16 voices ranged from 4.36 to 4.70 µs. Do not rank near-ties to the last nanosecond. All [204 render pairs](matches.csv) matched the immutable original byte for byte, including 213,909,504 module voltage samples. All 76 full-length replay hashes and all timed digests matched. These comparisons protect the measurement, not a hypothetical change.

## Exact pitch reuse: what actually repeats?

Every pitch test, including the held control, **writes V/Oct every frame** from a precomputed 8,192-frame period. The base pitch is 0.04 V × lane. Notes step a semitone every 1,024 frames, glide rises one octave per period, vibrato is ±0.01 V at 5.86 Hz and audio modulation is ±0.25 V at 187.5 Hz. The two sines have lane offsets. All use algorithm 1. S0 is all Ratio; SM alternates Ratio/Fixed with feedback active; the Fixed control has all four operators Fixed with feedback active. The latter two are not comparisons of pitch mode cost with S0.

| Pitch | S0 mono / 16, ns/frame | Exact input repeat mono / 16 | All four increments repeat, 16 | Individual SM increments repeat, 16 |
|---|---:|---:|---:|---:|
| Hold | 282 / 4,400 | 100% / 100% | 100% | 100% |
| Notes | 282 / 4,393 | 99.90% / 99.90% | 99.90% | 99.95% |
| Glide | 282 / 4,414 | 0% / 0% | 0% | 50% |
| Vibrato | 281 / 4,398 | 0.71% / 0.59% | 0.60% | 50.36% |
| Audio | 283 / 4,399 | 0% / 0% | 0% | 50% |

The four-result column is S0. [Counts](adjacent.csv) are adjacent same-lane observations in repeated periods, not a distribution of real patches or a proposed cache. The first observation after startup or a reset would be cold. Of 131,072 S0 vibrato transitions, 777 repeated the effective pitch inputs bitwise, but 780 repeated all four **results**. Discovering the extra three by computing the results cannot save the computation. Even subtle vibrato is a near worst case. By contrast, SA, SL, SX, P3 and P3L repeat all pitch inputs despite audio-rate **timbre** CV. All 8,442,880 individual increments checked against first-frame phases agreed.

Fixed is the exception: the all-Fixed control produced identical increments and audio for all five pitch streams at each width, even when **no** adjacent base frequencies matched. Including base in a blanket comparison would miss that. In SM only the two Fixed operators reliably repeat during continuous pitch changes. At 16 voices the five SM medians span 4.48–4.50 µs, all Fixed 4.34–4.37 µs. Small differences in these uncached readings are not savings from reuse.

**Scale and overhead.** In [longer offline scans](longer.csv), S0 per-lane medians in ns were:

| Read-only working set | Base word only | Compare equal inputs | Reject changed base | Compute four held increments | Validate 16 units |
|---|---:|---:|---:|---:|---:|
| 18.5 KiB | 0.19 | 0.79 | 0.43 | 8.77 | 1.85 |
| 18.5 MiB | 0.65 | 1.29 | 0.99 | 8.83 | 1.88 |

These are **separate** traversals, not switchable paths. Four held increments cost 9.45–9.53 ns for SM and 10.35–10.43 ns for all Fixed in the same diagnostic. The [initial scans](scans.csv) had noisy short reads and comparisons. Repeating every group with longer batches reduced the maximum relative scaled MAD from 9.59% to 2.59%. Memory footprint and compiler context matter. The isolated loop hoisted rate work; it is neither an upper bound nor a forecast for the plugin. As a scale check, a 5% reduction in serial 16-voice S0 would require **13.8 ns per lane**. The isolated four-increment calculation is smaller. The [earlier estimate of 3–7%](../independent-review/review.md#risk-adjusted-opportunities) for held pitch remains unproven.

For a net benefit, the fraction of exact hits times the *actual avoidable work per hit* must exceed comparison, dispatch, hit loads, miss updates and any lost compiler overlap. A straightforward per-lane representation would have 14 four-byte dependencies (time, base, four modes, four Coarse and four effective Fine values) and four results: 72 bytes per lane, 1,152 bytes for 16, before validity or padding. Shared fields could reduce that footprint, but would require coherent invalidation. Of the overheads, only field comparison was isolated. No lookup state or write-back was built, so neither the in-engine miss penalty nor a net speedup is known. A zero-hit Ratio glide has nothing to offset any added overhead.

**Correctness requirements if ever reconsidered:**

- Compare exact effective bits every sample, including time, not a timer, epsilon, approximate voltage, object padding or hash alone. V/Oct and Tune enter through the finite, tuned base. Checking that base does not avoid computing it. Comparing earlier inputs would also have to account for connection, lane mapping, voltage sanitation and Tune. Preserve the exact Ratio/Fixed selection, Fine multiplier and coarse quantisation or continuous Fixed input, limits, rounding and fallbacks.
- A time/rate change, reset, initialise, lane removal or reactivation must not reuse stale data. Re-evaluate changing controls immediately, including automation, mode changes, restore and return from bypass. The standalone engine also accepts independently changing parameters and sample time. A change to shared settings affects every applicable voice. Fixed operators alone do not require base pitch.
- Output, PM, feedback, Warp and Fold are not increment dependencies. They still run at audio rate. Both oversampled passes use the same four increments **already**; neither phase advancement, actual waveform, feedback history nor a carrier result is reusable on that basis.

## Where the retained package spends work

Fresh profiles sampled the **unmodified package** in a separate host, not the audio application. External macOS `sample` could not examine the running process and `xctrace` did not list Time Profiler. A disposable host recorded its own interrupted program counter. Across 27 five-second holds there were 102,952 wall-timer and 25,364 CPU-timer samples. These are **leaf locations, not estimated CPU costs**. Coverage includes the driver and libraries. The following are percentages of *all* samples. Ranges are the two wall-timer readings, not confidence intervals. Pitch excludes libm and the adapter. Units covers the engine's 16 operator destination checks. Fold excludes its dry bypass.

| Patch, voices | Adapter | Pitch | Units | Active Fold | `sinf` wall | `sinf` CPU timer |
|---|---:|---:|---:|---:|---:|---:|
| S0, 1 | 29.5–30.7 | 6.1–7.6 | 5.3–6.1 | 0 | 16.9–17.1 | 55.7 |
| S0, 16 | 8.0–8.2 | 14.4–15.3 | 10.1–10.2 | 0 | 30.8–32.7 | 63.4 |
| S4, 16 | 5.1–6.3 | 7.6 | 5.0–5.3 | 0 | 55.8–57.3 | 63.7 |
| SM, 16 | 5.3 | 6.4–6.6 | 4.3–5.3 | 0 | 56.4–58.0 | 63.9 |
| SA, 16 | 8.3–8.4 | 5.8–6.3 | 4.9–5.2 | 0 | 59.9–60.1 | 62.6 |
| SF, 16 | 10.7–11.2 | 12.4–13.5 | 7.4–7.6 | 0 | 26.9–28.0 | 53.7 |
| SP, 16 | 11.6–11.9 | 6.8–7.2 | 7.4–7.6 | 0 | 28.6–29.2 | 49.8 |
| P3, 16 | 16.6–16.8 | 2.1–2.5 | 2.7–2.8 | 23.3–23.5 | 24.3–25.5 | 16.8 |
| P3L, 16 | 22.4–24.0 | 3.4–3.6 | 1.9–2.2 | 30.5–30.7 | 5.2–5.8 | 3.6 |

**Sampling bias matters here.** Six additional S0/16 calibrations at 619, 997 and 1,583 µs reproduced the disagreement: 30.8–31.6% `sinf` on the wall timer versus 62.3–62.8% on the CPU timer. One PC alone attracted 42–43% of the CPU-timer samples. Varying the period did not resolve this. Even in the main S0/16 capture the pitch region was 2.7% with the CPU timer versus 14–15% with wall timers. The cause of the delivery bias is unresolved. Neither percentage is a savings estimate; the same number of sine calls can appear in very different proportions. Use the [PC regions and counts](protocol.md#sampling-method-and-limitations) to locate work, disassembly to establish what actually executes and unsampled comparisons to assess scale.

## What survives compilation

Addresses are for the retained packaged image. The compiler remarks came from recompiling the unchanged translation unit with diagnostic output only; its machine text matched the normal object.

- **Once per frame vs once per lane.** `FourV2::process` already shares algorithm, Master, Tune, four Fine conversions, Coarse, frequency modes and Fold types. Five scalar `exp2f` calls for Tune/Fine per frame, plus one for V/Oct per lane (`0x172b4`), not five per lane. The compiler also precomputes the PM Depth normalization reciprocal (`0x171b0`). It does not do this for the 16 operator controls; Legacy can divide per connected destination (`0x17490` etc.). Replacing those divisions with reciprocal multiplies already [changed bits](../../four-v2-control-reads.md). Do not move Rack parameter reads on the strength of a source-level count.
- **Rate and tuning.** One rate-limit division per lane (`0x195e0`), not four or eight. A DC pole per lane (`0x19b10–0x19b68`). Four frequency paths per lane, not per pass. For mixed SM, 32 Fixed `expf` calls at 16 voices have only two distinct operator inputs. Fixed depends on Coarse, Fine and time, not base pitch. Ratio selection also repeats across voices, but the complete Ratio result depends on base. Sharing within a frame avoids cross-frame state, but crossing the host-independent engine boundary for a few constants is not free. Do not factor or pre-round ratios: on this build Fine × base × numerator precedes division (`0x199fc–0x19a04`). With Fine 1, 261.63 Hz, 2:3 at 48 kHz, the increment is `3aee2435`; pre-rounding 2/3 gives `3aee2436`.
- **Repeated work within a lane.** The entry phase wrap runs four times (`0x197e0`, `0x198d8`), even though the preceding second pass advanced by a bounded increment and subtracted floor. That reachable-state argument does not cover arbitrary initial states. The eight wraps *after* PM are different: external PM, negative fractions, integer phases and signed zero rule out casual substitution. All eight `calc_feedback` divisions remain (`0x19de4`), even at zero. The ±3 saturation tests execute, but a sanitised history times a unit amount cannot take either saturation branch. Fold can. Removing the redundant feedback tests would leave the division. The [rejected bypass](../../four-v2-feedback.md) regressed active feedback on Warp; no new bypass was tried here.
- **Independent vs dependent work.** Eight dry sine calls per voice/frame (`0x19f24`) have different arguments in general. Even a muted modulator advances and writes history. Feedback depends on the previous pass; the second pass is not a duplicate. A source may feed several destinations, but `fmadd` at `0x19d90` accumulates directly into each running sum. A stored weighted product rounds before addition. Keep ascending source order, conditional carrier PM, and the per-pass history snapshot. The [failed history experiments](../../four-v2-routing.md#why-the-history-array-stays) changed DC contraction despite identical operator data.

## Portable auto-vectorisation and validation

Clang already combines independent scalar operations into short vectors: shared controls (`0x16fa8–0x170bc`), DC state checks (`0x19aec`), four history clamps (`0x19c68–0x19c94`), part of carrier summation (`0x19bdc`) and downsampling (`0x1a130`). Loops in `FourV2.cpp:463,496` are fully unrolled. Unrolling is not processing multiple voices in parallel. The lane loop (`:478`) has a non-vectorizable call; it still calls `engine_process` at `0x17200` per lane. The small variable-trip gather (`engine.h:174`) and mixed preparation loop (`:237`) were judged unprofitable to vectorise; Clang also cited runtime pointer checks for preparation.

The strongest **portable** compiler lead is the contiguous checks, not a vector oscillator. The adapter has already bounded the 16 effective Output/Warp/Fold/Feedback values. In the out-of-line engine, each still has a scalar load, finite guard, bounds tests and store (four groups of four, about 160 instructions including data movement). The same `engine_unit` calls in an isolated read-only diagnostic over the existing arrays did produce four-wide comparisons and selects. That establishes compiler capability, **not** that separating the loop helps the full engine: the diagnostic ends in a checksum, not array stores and DSP. Splitting traversal can increase register pressure and affect rounding elsewhere. Keeping the checks in simple uniform groups would be safer than adding a trusted second engine entry. Arbitrary standalone inputs still need the individual defaults, including Output 1's fallback of one.

The generated lane copy also writes defaults to fields later overwritten (`0x17230–0x17278`). Operator attenuverters are loaded and bounded even on some unpatched paths; connected paths can bound them again (`0x173f4–0x17440`). These are real instructions, not necessarily stalls. The earlier shared-read loss in mono is a reason not to equate fewer loads with lower module time. No explicit SIMD, loop directives, layout change, reassociation, vector math substitution or extra code paths are justified.

## Controls that separate useful work from possible waste

- **Conventional serial sine.** At 16 voices feedback off / operator 4 / operators 4 and 2 / all four took 4.41 / 4.43 / 4.46 / 4.48 µs. Audio-rate level, feedback, depth and external PM took 4.73 µs Additive and 4.76 µs Legacy. P1 (unison, three Output levels zero) took 4.32 µs; it is not the active PM test. Heavy P3/P3L took 5.43 / 5.19 µs. Different modulation modes change the synthesis inputs, so this does not isolate mode arithmetic.
- **Connections.** Using the same 18-buffer feeder, connect the 17 bounded destinations at zero depth instead of leaving them disconnected. Keep external PM disconnected on both sides: negative voltage × zero produced negative zero in a discarded fixture. The final controls matched effective input and audio bytes. At 16 voices Additive rose from 4,571 to 4,850 ns (+6.10%), Legacy from 4,565 to 4,873 ns (+6.75%), both in 8/8 rounds. Mono increased 3.46% / 4.69%. This measures all extra port and composition work on an extreme patch, not removable validation cost. It offers nothing directly to an unplugged serial patch. A connected 0 V cable at nonzero depth is not this control, especially in Legacy.
- **Fold.** Hold all sine arguments fixed: fold only the last serial carrier (operator 1, no feedback) or all four parallel carriers (no routes or feedback). At 16 voices Symmetric / Asymmetric / Soft Clip at 0.4 took 4,592 / 4,596 / 4,587 ns serial versus 4,412 dry, and 2,638 / 2,675 / 2,656 ns parallel versus 2,368 dry. These increases of ~4% and 11–13% include **audible shaping**. With types 0/1/2/0 in parallel, 0.01 inside the fade took 2,670 ns versus 2,672 at 0.4. This does not show a large fade-specific cost.
- **What could be redundant in Fold?** Dry already branches around it (`0x19f34`). Active Fold re-clamps the prepared type and recomputes the drive factor on both passes (`0x1a090–0x1a0a4`). The compiler computes the blend before selecting the result even above 0.02 (`0x19cd0–0x19cf4`). The drive factor is shared in principle; the driven sample and shaping are not. Hoisting could add work to the dry path; adding a branch could hurt changing amounts. Keep the exact fade, type selection, sign split, saturation and boundary behaviour. No Fold improvement is demonstrated for conventional sine PM.

## Ranked remaining opportunities

Ranked by likely benefit **after** considering coverage and risk, not by sampled percentage. No row is a measured optimisation. All rely on portable C++ if ever revisited.

| Rank | Opportunity | Likely incremental benefit | Complexity | Bitwise risk | Evidence and decision |
|---:|---|---|---|---|---|
| 1 | Group independent validation of the existing operator arrays | Probably small, but applies across polyphonic patches | Low–medium | Medium | Scalar checks in the package, packed checks in isolation. Strong evidence for different code generation, weak evidence for payoff. Do not add a second engine. |
| 2 | Share rate constants and Fixed-only tuning within one frame | Small generally; most relevant with many Fixed voices, little for conventional Ratio | Medium | Medium–high | Repeated computations verified; common settings already partly shared. Unproven benefit across the host boundary. |
| 3 | Exact cross-frame increment reuse | Largest plausible held-note opportunity, likely modest; none or negative on moving Ratio pitch | Medium–high | High | Strong repetition and miss evidence, isolated comparison cost only. Invalidation and continuous misses outweigh the case for a trial. |
| 4 | Remove repeated Fold setup or unused blend | Small subset of active Fold cost; zero dry | Low–medium | Medium | Compiled duplication confirmed, fade/full timings similar. Dry regressions and boundary changes would be unacceptable. |
| 5 | Simplify entry wrapping, unreachable feedback bounds or overwritten defaults | Probably very small | Low–medium | Medium–high | Assembly evidence only; public invalid-state handling and contraction risk. Keep existing checks. |
| 6 | Special cases for zero depth, shared reads or feedback off | Patch-specific; no reliable broad benefit | Medium | Medium–high | Connection stress is real but atypical. Prior alternatives regressed other workloads. No new reason to reopen them. |

Do not change the math library, approximate sine, skip muted operators, reorder reductions or redesign for SIMD. The [immutable reference and adversarial checks](../../four-v2-sonic.md) remain the gate for any future DSP work. A new compiler, Windows or MetaModule needs fresh matched original-versus-candidate verification on that target. Neither target nor listening was tested here. Keep the desktop check open independently of closing optimisation work.
