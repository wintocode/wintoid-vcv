# FourV2 performance investigation

The two retained changes are introduced in wintoid **2.4.0**. This is a record
of development measurements, not a new benchmark of the release candidate.
The original baseline already includes both modulation modes. Earlier desktop
observations do not verify the final pair. See the [release verification record](release-candidate-2.4.0.md).

**Retained:** [conditional Warp sine evaluation](four-v2-warp-results.md) (`e252ef0`) and [feed-forward routing with one redundant history clamp removed](four-v2-routing.md) (`7ffcf22`). The per-pass history snapshot stays: removing it changed audio bits. The [sonic suite and adversarial checks](four-v2-sonic.md) remain pinned to `e92e8540b2064f695b296af97073672923ac5394`. Require [fresh bitwise verification on each target](four-v2-sonic.md#fresh-verification-on-each-target), including Windows and MetaModule.

[Shared parameter reads](four-v2-control-reads.md) and the [exact-zero feedback bypass](four-v2-feedback.md) were rejected. The [sine PM benchmarks](four-v2-feedback.md#permanent-sine-pm-workloads) extend the [independent review](four-v2-evidence/independent-review/review.md). Musical evaluation passed; dedicated A/B listening results remain unrecorded. Phase-increment caching is deferred.

## Final review of the retained build

[All 16 algorithms, fresh profiling and remaining opportunities](four-v2-evidence/retained-review/README.md). Keep the implementation unchanged. At 16 voices the packaged module took 4.41 µs/frame for conventional serial sine PM and 2.37 µs for parallel carriers. These are different patches, not a before/after comparison or a Rack CPU meter. Exact pitch repetition collapsed during vibrato and continuous CV. No cache or trial optimisation was added.

The [simultaneous desktop Rack Pro comparison](four-v2-evidence/rack/README.md#outstanding-desktop-check) still needs a working, authorised session. Neither the fresh standalone results nor the headless measurements below close that verification gap.

## Simultaneous Rack engine comparison

**Cumulative CPU time saved versus the immutable original**, including both retained changes. Both actual packaged plugins ran in the same Rack 2.6.6 SDK engine at 48 kHz, one thread, on an Apple M5 Pro. These are per-module meter readings before display rounding, not the percentage-point drop in whole-patch CPU. The engine ran headless: the isolated Rack Pro application loaded both builds but stayed at frame zero. No desktop readings were taken from that session.

| Workload | Mono | 4 voices | 8 voices | 16 voices |
|---|---:|---:|---:|---:|
| Default sine (P1) | 11.6% | 11.2% | 12.1% | 11.6% |
| Serial sine PM, no feedback (S0) | 11.0% | 11.6% | 11.5% | 11.4% |
| Serial sine PM, operator 4 feedback (S1) | 10.6% | 11.4% | 11.1% | 11.3% |
| Serial sine PM, feedback on all four (S4) | 11.8% | 11.5% | 10.7% | 11.2% |
| Three sine modulators into one carrier (SF) | 34.3% | 39.1% | 38.6% | 37.4% |
| Four parallel sine carriers (SP) | 46.4% | 52.2% | 51.5% | 51.8% |
| Heavy Additive (P3) | 16.2% | 14.6% | 13.2% | 14.7% |
| Heavy Legacy (P3L) | 16.2% | 15.9% | 14.5% | 16.3% |

The retained build used less CPU in **96/96 paired windows**. At 16 voices the serial patch went from 26.34% to 23.35% on the module meter, compared with 32.88% to 15.86% for parallel carriers. These are different sessions; compare within each pair. Parallel savings are not typical of a serial stack. Mono was more sensitive to module order: serial PM without feedback saved 8.3–13.8% across windows, versus 11.1–11.5% at 16 voices.

[Raw readings, per-window results and reproduction](four-v2-evidence/rack/README.md). Each pair shares controls and sources. For each of three 15-update windows, compute `100 × (1 − retained mean / original mean)`, then weight both module orders equally. This compares both builds directly, not by adding earlier gains. The separate [packaged timings](four-v2-routing.md#packaged-results) isolate the incremental gain over Warp.

## Earlier desktop investigation

### Final simultaneous Rack comparison

**Historical: Warp and shared-read study only.** Rack Pro 2.6.6 on macOS arm64. The original, sine-only and experimental shared-read builds ran side by side, with identical controls, pitch and CV sources within each row. Separate plugin manifest names allowed all three unmodified binaries to load. The installed files were checked by SHA-256. An eight-second sample mapped execution addresses in both `FourV2::process` and `four_v2::engine_process` to each distinct loaded image UUID. Sampling was separate from the meter observations.

Per-module CPU meter snapshots, in percent. Columns are measured readings, not estimates from standalone timings. The two default observations are shown separately.

| Workload | Voices | Original | Retained sine-only | Rejected shared reads |
|---|---:|---:|---:|---:|
| Default sine, first | 1 | 1.9 | 1.8 | 1.8 |
| Default sine, first | 8 | 13.6 | 13.6 | 13.5 |
| Default sine, second | 1 | 1.8 | 1.7 | 1.8 |
| Default sine, second | 8 | 13.1 | 13.1 | 13.1 |
| Heavy Additive | 1 | 2.3 | 2.1 | 2.1 |
| Heavy Additive | 8 | 17.5 | 16.4 | 16.2 |
| Heavy Legacy | 1 | 2.3 | 2.1 | 2.1 |
| Heavy Legacy | 8 | 17.5 | 16.4 | 16.0 |

Rack reported 59.5% average / 69.9% maximum for the Additive patch and 58.5% / 61.9% for Legacy. No displayed peak reached saturation. The heavy patches used one shared Fundamental sine source per row rather than the benchmark's independent phase offsets. At eight voices the retained change reduced each heavy reading by **1.1 percentage points**, or about **6.3% relative** to 17.5%. Default sine showed no visible eight-voice saving. These are snapshots at 0.1-point resolution, not repeated timing distributions, and do not predict other patches, 16-voice Rack savings or other platforms.

In the separate controlled 48 kHz [paired timing runs](four-v2-warp-results.md), the retained change reduced full-module processing time by 6.4% mono / 7.1% at 16 voices for heavy Additive and 9.0% / 9.2% for heavy Legacy. These are measured execution-time reductions, **not** Rack meter readings. The earlier separate-session default readings shifted enough that normalising the heavy readings against them cannot establish a speedup. Use the simultaneous comparison for Rack and the paired runs for precise timing.

The extra shared-read change saved only 0.68% on 16-voice default sine versus sine-only in controlled runs and made mono default 2.76% slower. All four mono workloads regressed. A simpler alternative failed bitwise comparison under feedback. The trade-off does not justify the added complexity. Do not revisit without new evidence that changes that balance.

## Original investigation findings (before optimisation)

FourV2 scales nearly linearly with active voices. In the heavy 16-voice case the engine replay takes 5.48 µs of the module benchmark's 6.36 µs per frame. The priority is **work inside the oscillator**, not choosing a different modulation mode. No production edits or experimental optimisations were made. See the [independent sonic checks](four-v2-sonic.md), [original fingerprints](four-v2-evidence/sonic.json) and [timings](four-v2-evidence/baseline.csv). Windows remains unverified.

### Initial hypotheses (historical, not a backlog)

1. **Avoid unused sine evaluation above the first Warp region.** Strong evidence of redundant work in this build (P3 profiles, compiled call order, W0–W3 below), uncertain savings. Applies in mono and polyphony only to operator passes above 1/3; no expected benefit at default Warp. Preserve the exact boundary and existing arithmetic, including the sine–triangle endpoint. Low code complexity, portable, low maintenance. Compiler motion may negate savings or change rounding; feedback makes even small differences consequential. First verify emitted code and bitwise output, then time the affected and unaffected regions separately. Do not approximate sine or infer savings equal to its sampled share.
2. **Test sharing operator knob and attenuation reads within a host sample.** Moderate confidence in repeated source work, lower confidence in payoff. `FourV2::process` already prepares tuning and Coarse/Fine outside the lane loop, but reads four controls and four attenuators per operator inside it. P1/P3 16-voice module–engine gaps are 0.99/0.88 µs per frame for *all* additional work, not expected savings. Module self shares are 8%/11% in those profiles. Little expected mono benefit. First confirm repeated loads in the relevant compiled paths. Moderate complexity and maintenance; portable. Check Rack parameter update semantics before sharing; retain per-sample updates, connection state and per-lane audio-rate processing. Avoid persistent cache invalidation.
3. **Defer cross-sample caching and disconnected-input fast paths.** Low confidence of material gains. P1 versus P3 changes synthesis too; isolate unpatched, connected zero depth, constant and dynamic CV before reconsidering. Legacy normalization and broadcast make shortcuts risky. `expf`/`exp2f` samples do not justify state tracking for pitch, Fine, frequency mode or sample-rate changes. Higher testing and maintenance burden. Do not suspend operators or change oversampling.

Review each proposal separately. For any approved change compare the same unmodified Git pin, both renderer layers, sanitizer tests and listening, then alternate original/candidate timings with identical inputs. Reject unexplained bit changes and unrepeatable gains. No recommendation to implement visualisation follows from this baseline.

## Rack validation

**Original baseline only.** See the [cumulative Rack engine comparison](#simultaneous-rack-engine-comparison) or [earlier desktop Warp results](#final-simultaneous-rack-comparison).

Rack Pro 2.6.6 macOS arm64, 48 kHz, one engine thread. Six simultaneous FourV2 instances in the normal profile; readings are per-module meters to 0.1 percentage point. Three settled snapshots separated by 153 and 22 seconds, **not** continuous 15-second averages. The observed spread is not a confidence interval.

| Case | Voices | Reading 1 | Reading 2 | Reading 3 | Observed range |
|---|---:|---:|---:|---:|---:|
| Default | 1 | 1.5% | 1.5% | 1.4% | 1.4–1.5% |
| Heavy Additive | 1 | 1.8% | 1.8% | 1.8% | 1.8% |
| Heavy Legacy | 1 | 1.8% | 1.9% | 1.8% | 1.8–1.9% |
| Default | 16 | 21.8% | 22.3% | 21.6% | 21.6–22.3% |
| Heavy Additive | 16 | 28.3% | 28.8% | 28.2% | 28.2–28.8% |
| Heavy Legacy | 16 | 28.4% | 29.1% | 28.3% | 28.3–29.1% |

Reproduction: default, heavy Additive and heavy Legacy columns; mono and 16-lane rows. Use the P1/P3 controls below. Leave mono pitch unpatched. Feed two Fundamental 8vert banks (unpatched, gains 0.004 × lane index 0–15) through Merge to the lower row pitch inputs and lower VCO pitch. Per row fan one default Fundamental VCO sine output to all 17 destinations and external PM on both heavy modules. No Audio module or output cables; device/buffer not applicable to this patch. Merge indicated 16 channels. Stock sources and cable scheduling are outside the FourV2 readings. Shared sine CV differs from the independent phase-offset benchmark streams, and host metering differs from batch timing. The trends agree; the meter cannot separate mode cost from the synthesis changes or establish a reliable mode advantage.

Normal profile inaccessible from the sandbox. `make` and `make install PLUGINS_DIR=<isolated profile>/plugins` succeeded. After restoring the missing SDK library alias and cold launching with `--dev`, log and autosave confirmed wintoid 2.3.3 and six instances. Packaged and isolated loaded plugin SHA-256 `4c610e686b9f6a55f221c4fbc2f9d2dc217acdf3dd7fec47b40bcd77ff8af8e0`. Isolated display/login prevented meter collection there. The normal session loaded the same patch, but its binary hash, post-sync whitelist and browser visibility were not independently verified. This is a representative meter check, not browser verification or proof of identical binaries.

## Initial 48 kHz baseline

[Raw records](four-v2-evidence/baseline.csv), code `0526616`, Apple M5 Pro on AC power, OS/compiler/SDK and flags as below. Background scheduling uncontrolled. From the repository root set `RACK_DIR` and `FOUR_BUILD_FLAGS` as in the manual check, then run `python3 -B tests/four_v2/measure.py initial --out "$(mktemp -d)"`. The standalone engine replays effective parameters generated by a separate untimed capture build. Each module/engine pair matched in volts for the full longer calibrated batch, including startup. No capture wrapper in the timed module. This test is independent of the sonic suite.

Median ns per host frame (all lanes), nine fresh-process batches per row and layer. Budget is module wall time as a percentage of a single real-time core, **not Rack CPU**.

| Case | Voices | Engine | Module | Difference | Budget |
| --- | ---: | ---: | ---: | ---: | ---: |
| P1 | 1 | 274.6 | 311.2 | 36.7 | 1.49% |
| P1 | 16 | 3806.2 | 4795.0 | 988.8 | 23.02% |
| P2 | 1 | 345.8 | 379.1 | 33.4 | 1.82% |
| P2 | 16 | 5350.6 | 5835.3 | 484.7 | 28.01% |
| P3 | 1 | 351.0 | 401.8 | 50.8 | 1.93% |
| P3 | 16 | 5479.9 | 6362.0 | 882.1 | 30.54% |
| P3L | 1 | 341.2 | 396.5 | 55.3 | 1.90% |
| P3L | 16 | 5320.7 | 6190.0 | 869.3 | 29.71% |

P1 initial Additive settings, V/Oct 0.04 V × zero-based lane. P2 retains that pitch and algorithm 1, alternating Ratio/Fixed with Coarse 5–8, Output 0.6, Warp 0.22/0.42/0.62/0.82, Fold 0.4 (types 0/1/2/0), Feedback 0.35 and PM depth 0.65. P3 adds 18 polyphonic inputs (17 destinations plus external PM), 3 V peak with lane/port phase offsets and 1–3 cycles per 256 frames, alternating ±0.6 operator attenuation, PM attenuation 0.5 and external PM 0.4. P3L switches only to Legacy. Exact signal order and phases: `tests/four_v2/bench.cpp`, `Work::init`. Same-build temporary replay streams span 148–606,208 bytes. Their hashes identify inputs, not portable fixtures.

Calibration warmed the system for ≥2 s and each case ≥250 ms before seeded shuffled/reversed rounds. Scaled MAD 0.012–0.314%; earlier trial medians agreed within 0.2%. Controls sample feed/read and digest costs (not full parameter access): P3 module 5.7/78.6 ns mono/16, engine 0.9/14.5 ns. No subtraction of controls. Replay memory traffic and compiler context differ. Module minus engine is approximate. P3L module costs 1.3%/2.7% less than P3 here, but effective synthesis also changes; this cannot be assigned to modulation arithmetic. These timings alone do not establish hotspots.

## Sampling and diagnostic selection

External macOS `sample`, revision `e1efa50`, same flags. Run `measure.py initial --prepare-only --out "$out"` with an absolute output path. In each `$out/Patch-Voices-48000` directory run `"$out/$layer" --case "$patch" --voices "$voices" --rate 48000 --hold 20` in the background with the SDK library path set. After 1 s run `sample "$pid" 15 -file "$out/$patch-$voices-$layer.txt"`. Eight unsampled checks using `--time` with 1,048,576/voices frames agreed with baseline medians within 1.4%. All eight external replay preparations matched. Driver includes recurring batch setup every 65,536 frames; no generation or process launch in the sampled interval.

Main-thread samples. I/S = inclusive / self counts for the actual module and engine symbols. Count outermost occurrences once per stack; self is the leaf count. `sinf` excludes stubs. Driver column is `Work::run` self, not all harness overhead. Counts overlap; never sum inclusive columns.

| Case | Voices | Layer | Total | Module I/S | Engine I/S | sinf self | Driver self |
|---|---:|---|---:|---:|---:|---:|---:|
| P1 | 1 | engine | 12698 | — | 12362/10265 | 2330 | 19 |
| P1 | 1 | module | 12684 | 12517/3532 | 8538/7251 | 1462 | 38 |
| P1 | 16 | engine | 12608 | — | 12302/10029 | 2490 | 20 |
| P1 | 16 | module | 12638 | 12559/1042 | 11122/9402 | 1900 | 10 |
| P3 | 1 | engine | 12078 | — | 11899/4542 | 7338 | 12 |
| P3 | 1 | module | 12122 | 11854/1820 | 9707/3160 | 6560 | 183 |
| P3 | 16 | engine | 12067 | — | 11890/4331 | 7527 | 15 |
| P3 | 16 | module | 12022 | 11787/1338 | 10273/3438 | 6860 | 210 |

P3 module `sinf` self is 54–57%, P1 12–15%. These are statistical samples, not recoverable time. In particular P1 mono engine inclusive share in the module is 67% versus 88% by isolated timing ratio; sampling bias and different compiled contexts preclude exact decomposition. `otool -tvV` on the optimised engine shows a call to `_sinf` **before** testing Warp. `wave_warp_blep` only uses that result through Warp ≤ 1/3. Test P2 mono with all Warp controls 0, 0.25, 0.5 and 0.9, otherwise unchanged. Stop after comparing regions; feedback alters phase trajectories so this cannot isolate the benefit of changing the call. No trial DSP edits.

Scaling questions: does cost per lane flatten between 1 and 16 voices, and does time per audio second track rate? Add only missing P1/P3 anchor points, holding the 256-frame modulation sequence fixed (physical CV frequency scales with rate). Stop at these points unless they contradict the baseline. The P3 versus P3L difference also appears in replay, so do not infer a mode-arithmetic bottleneck. Exponential functions individually account for under 2% self in these module captures; no broad cache sweep justified.

## Scaling and Warp results

Run the initial command with `scaling` instead of `initial`. Revision `3c34bcc`, 288 additional rows in the same CSV. All 16 matched pairs passed full render checks. Scaled MAD ≤0.89%. Values below are full module medians, not meter readings.

| Patch | 48 kHz ns/frame at 1 / 4 / 8 / 16 voices | 16 voices ns/frame at 44.1 / 48 / 96 kHz | 16 voices ms/audio second at those rates |
|---|---|---|---|
| Default | 311 / 1215 / 2432 / 4795 | 4826 / 4795 / 4832 | 213 / 230 / 464 |
| Heavy | 402 / 1601 / 3196 / 6362 | 6439 / 6362 / 6410 | 284 / 305 / 615 |

16 voices cost 15.4× and 15.8× mono. Per-voice time is nearly flat from four voices (304→300 ns and 400→398 ns). Standalone engine at 4/8 voices: 963/1918 ns default, 1387/2770 ns heavy. Rate changes barely move per-frame costs: mono 313/311/313 ns default and 404/402/405 ns heavy. Matched input hashes agree across rates. Small differences between runs and binary revisions are not evidence of rate-specific work. Doubling rate roughly doubles CPU time per second.

Warp-only W0–W3 (0, 0.25, 0.5, 0.9) produced module medians 384, 395, 356, 375 ns; engine 351, 363, 323, 337 ns. Capture comparison confirmed only four Warp values changed. Cost is non-monotonic. The optimised binary computes sine even at 0.5 and 0.9 where its result is unused. That is an opportunity to evaluate separately, not an estimate of savings. No alternative DSP was run.

## Feasibility checkpoint

Production tree at `ac289869824e0c81315119527ba381869f1faa23` unchanged from the sonic pin. Darwin 27.2.0 arm64, macOS 27.2.1 (26B131), Apple clang 21.0.0 (clang-2100.4.1.1), SDK changelog 2.6.6. `make -Bn plugin.dylib` showed C++11, libc++, PIC, debug symbols, `-O3 -funsafe-math-optimizations -fno-omit-frame-pointer` plus the SDK target flags below. The executable replaces plugin shared linking with normal executable linking; only the module links `-lRack`. libc++ warned about the SDK's old deployment target. No sanitizer flags. The engine recipe also works without SDK headers or library; omit `FOUR_BUILD_FLAGS` for portable standalone checks, not comparison with this Mac build.

## Probe only, not a matched baseline

Default mono, 48 kHz, fresh state, steady clock nominal tick 1 ns, 2 s warm-up, calibration, nine batches of 1,048,576 frames per launch. All 36 batches produced varying finite samples and stable within-layer digests. Values are median ns/frame and scaled MAD as a percentage of median.

| Layer | Launch 1 | Launch 2 | Median drift | Digest |
| --- | --- | --- | --- | --- |
| Engine | 281.773 (0.34%) | 282.589 (0.15%) | +0.29% | 7e014e54 |
| Rack-linked | 319.391 (0.15%) | 321.062 (0.32%) | +0.52% | 7cebb942 |

Both usable for timing; no loader failures. One module batch reached 339.570 ns/frame. Do not subtract these probes: the engine uses default parameters and oscillator units, not captured module inputs. The digest and validity checks are inside the loop.

- `xctrace`: unavailable here. Record exited 33 with MAC policy diagnostics and no matching Time Profiler; `xcrun xctrace list templates` omitted it. No trace, export or attribution verified. Cause outside this environment unknown.
- `sample`: restricted. Could not examine the running engine process during its 20 s hold. No privilege escalation attempted.
- Running Rack: no `Rack` PID visible via `pgrep -x Rack`. Attachment, FourV2 attribution and module meter unverified, not confirmed denied.

## External confirmation (1695b1c)

The same build outside the sandbox (Xcode 27.2, 27B52) produced median 278.600 ns/frame and digest `7e014e54` in all nine batches. `sample` resolved `batch(int)` and `four_v2::engine_process` with source lines. Time Profiler saved a trace despite a nonzero recording status. Both TOC and time-profile exports below succeeded inside the sandbox (exit 0); 9,999 rows, with both workload symbols resolved. Check saved traces before interpreting record status. External capture and local analysis are usable. At `4b6de28`, external `sample` (5 s) and Time Profiler (10 s, exit 0) both resolved `FourV2::process` and `four_v2::engine_process` in Rack 2 Pro. The exported table contains 1,042 process-wide rows, not a module CPU reading. Rack attachment and attribution are usable externally. The module meter and representative patch measurements remain for Rack validation.

## Manual feasibility check

Use the revision introducing this document, from the repository root. No elevated privileges or sandbox changes. In a normal terminal:

```sh
cd /Users/simon/Code/wintoid-vcv
out=$(mktemp -d)
echo "$out"
export RACK_DIR="$PWD/Rack-SDK" DYLD_LIBRARY_PATH="$PWD/Rack-SDK"
export FOUR_BUILD_FLAGS='-stdlib=libc++ -march=armv8-a+fp+simd -mmacosx-version-min=10.9'
(git rev-parse HEAD; sw_vers; c++ --version; xcodebuild -version) > "$out/environment.txt"
python3 tests/four_v2/build.py bench engine "$out/engine"
# Optional timing reproduction: also build module with the same command replacing engine twice.
"$out/engine" --probe
"$out/engine" --hold 20 & pid=$!
sample "$pid" 5 -file "$out/probe.txt"
wait "$pid"
xcrun xctrace list templates > "$out/templates.txt"
xcrun xctrace record --template 'Time Profiler' --time-limit 10s --output "$out/probe.trace" --launch -- "$out/engine" --hold 20
xcrun xctrace export --input "$out/probe.trace" --toc > "$out/toc.xml"
```

Only if the TOC lists `time-profile` in run 1, try:

```sh
xcrun xctrace export --input "$out/probe.trace" --xpath '/trace-toc/run[@number="1"]/data/table[@schema="time-profile"]' > "$out/profile.xml"
```

For an authorised Rack session with FourV2 audible, confirm exactly one expected Rack PID before attachment:

```sh
pgrep -x Rack
# Replace 12345 with that confirmed PID.
rack_pid=12345
sample "$rack_pid" 5 -file "$out/rack.txt"
xcrun xctrace record --template 'Time Profiler' --attach "$rack_pid" --time-limit 10s --output "$out/rack.trace"
xcrun xctrace export --input "$out/rack.trace" --toc > "$out/rack-toc.xml"
```

Return environment, errors, available templates, relevant TOC tables, sample counts and symbolised benchmark/Rack stack excerpts (batch, engine_process, FourV2::process or inlined DSP). Note whether the Rack module CPU meter is available. Keep raw traces and unrelated process data local. If blocked, report the error and skip dependent exports. Verify external evidence before relying on it. External captures are required for subsequent profiling.
