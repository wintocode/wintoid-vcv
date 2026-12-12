# FourV2 performance investigation and sonic regression design

**Status: proposed for review.** Design only. Approve this specification before preparing an implementation plan. Neither feasibility probes nor investigation work begin until the plan is approved. Findings and individual optimisation proposals require separate review and approval before production changes.

## Purpose and boundaries

Establish what FourV2 costs in mono and polyphony, where that time goes, and which improvements could be justified without changing the sound of existing patches. Establish a permanent sonic regression suite first. The accepted modulation and Fixed-mode entry work is not reopened.

No production changes, instrumentation, runtime switches or DSP refactoring in this investigation. Preserve the Rack-independent engine, two oversampled passes and their timing, continuous advancement of all four operators per active voice even at zero Output, routing, feedback history, external PM, audio-rate controls, Legacy and Additive semantics and backwards compatibility. No explicit SIMD, vectorised engine redesign, intrinsics, new architecture-specific flags or dependencies. Oversampling changes require separate design. Visualisation, MetaModule and companion modules are excluded.

Use portable C++ and existing test/build conventions. Keep macOS profiling tools external. Work sequentially on main, without branches or worktrees. No release, version change or push.

## Approaches and measurement boundaries

- Engine-only timing is portable but misses modulation and input handling. Module-only timing includes those costs but makes attribution difficult. Use **both**, with sampling profiles and selected checks in Rack.
- `src/FourV2/engine.h` supplies `engine_process()` for one voice per host sample, including frequency preparation, two operator passes, downsampling, DC blocking and Master. Drive independent states for polyphony.
- `FourV2::process()` in `src/FourV2/FourV2.cpp` prepares shared settings, derives voice count from V/Oct, reads per-lane parameters and CV, applies 17 modulation destinations and external PM, calls the engine and writes output and overload indication. Exercise this actual path using the Rack-linked arrangement in `tests/test_four_v2_rack.cpp`, not a copy of its calculations. This excludes host scheduling and cable propagation.
- Use a small initial timing set rather than a full factorial sweep. In contrast, sonic regression coverage must not depend on performance findings.
- Retaining duplicate production sources risks drift; committed audio fixtures are bulky and toolchain-dependent. Regenerate original renders from a fixed Git object. The trade-off is that the object and a compatible build environment must be available.

## 1. Feasibility checkpoint

After authorisation, start with the smallest useful steady workload at each layer, reusing existing test arrangements. Do not build the full suite first. Record the command, environment, observed result and limitation for each capability separately:

1. Compile, link, launch and time both optimised executables. Verify live, deterministic output, timer resolution, batch stability and repeatability across launches. Distinguish loader failures from noisy timing.
2. Use Instruments Time Profiler via `xctrace` on a benchmark. Verify capture, export and analysis of actual samples with identifiable workload frames; an installed tool or a trace directory alone is insufficient.
3. Independently try `sample` on a benchmark and inspect the stacks for useful symbols.
4. Check whether profiling an authorised running Rack instance works and whether FourV2 work can be identified. Distinguish access to the application, attachment permission, attribution and availability of Rack's module CPU display.

Classify each as usable, restricted or unavailable. Do not change sandbox policy, request elevated privileges or bypass restrictions. Where blocked, provide exact commands for manual execution outside the sandbox, including working directory, revisions, build inputs, target selection, expected files and how to return timing records, symbolised exports or stack reports and environment metadata. Validate returned evidence before use. Keep unrelated process data private. Continue independent work only where valid; pause dependent measurements for missing evidence. If neither profiler yields usable samples, report the gap and seek review rather than claiming bottlenecks from timings alone.

## 2. Permanent sonic regression suite

### Immutable source and build identity

The original accepted source is Git commit **`e92e8540b2064f695b296af97073672923ac5394`**. Pin the full object ID in the suite. Never resolve it from HEAD, the previous commit, a moving tag or the last passing candidate. It remains fixed throughout optimisation. Missing history is a hard diagnostic, not permission to substitute another revision.

Extract the pinned tracked source tree with `git archive` into temporary storage. Build separate original and candidate executables for each layer using the **same** test driver and input definitions. Isolate include paths and build products so each executable uses only its own production sources and transitive project headers. Verify dependency paths. Use the same external SDK and libraries for both module builds. Record candidate revision and any local source differences; published baselines require identifiable clean sources.

Provide a documented standalone sonic check, with engine-only and complete-module selections and a combined run. No benchmark, profiler, running Rack application or timing result is required. The engine check must work without Rack; the module check requires the SDK and runtime library. Missing module prerequisites must not count as combined success.

Record OS, CPU/architecture, compiler identity/version and target, SDK, linked runtime and math libraries, effective compile/link flags, optimisation and floating-point settings, sample format, workload revision and input hashes. Use matched production-equivalent optimised builds for comparisons. Keep sanitizer correctness runs separate. Capture original fingerprints before any optimisation: compact per-case hashes of specified raw float bytes in channel/sample order, with environment and workload manifests. Retain these and regeneration instructions in Git, not source copies, large renders or traces.

On a new platform or compiler, rebuild **both** sides locally. Compare the rebuilt original to historical fingerprints separately from the local original-versus-candidate comparison. Investigate mismatches with the same source across environments before attributing them to code. Do not silently replace historical evidence, change the pin or waive a local mismatch. A changed workload gets a distinct identity.

### Deterministic coverage

Use a compact, versioned set of musical scenarios with a coverage map, not every permutation. Feed identical recorded or deterministically generated input samples and sample-indexed events to each pair. Specify voltage scales, phase offsets, channel order, rates, durations, parameter values, connection state and event ordering. Start each case with fresh identically initialised states, matching sample times and frame counters, explicit modes, channel counts and identical pre-roll. Compare from startup, including transitions; never realign, rescale or discard divergent samples.

- Exercise all 16 algorithms at both layers. Cover Warp endpoints, interior morphs and crossings, all three fold types including zero and fade-in, internal PM, external PM and combined modulation.
- Include demanding sustained self-feedback and extended runs after a change to expose delayed divergence. Include zero-Output intervals followed by audible re-entry, including operators on modulation routes. Preserve history across events.
- Exercise static, slow and audio-rate changes, pitch steps and sweeps, Ratio and Fixed settings, Coarse, Fine and Tune changes where applicable. Use 1, 4, 8 and 16 voices across the suite, with distinct pitches, at 44.1, 48 and 96 kHz across representative cases.
- Engine cases drive effective parameters and external PM in engine units. Module cases drive actual controls and ports, covering both modes, all 17 destinations, disconnected versus connected zero, zero attenuation, signed depths, boundary excursions, mono broadcast and distinct polyphonic CV. Verify actual output channel counts. Never emulate a mode inside the engine.

### Comparison and acceptance

Compare every output sample for each voice against its corresponding original at the same layer (engine units or module volts). Reject missing frames, channel mismatches and non-finite data. Compare raw float bits, including signed zero. Verify independent original runs agree, verify the unoptimised candidate against the pin, and prove the checker catches a deliberate one-bit test-data change and truncated output. Confirm workloads actually exercise intended transitions and produce the expected audible sections. Keep these checks outside performance timing.

Bitwise equality is the default pass criterion. Any mismatch blocks automatic acceptance. Report case, channel, first differing frame and values, differing count, maximum absolute error and location, RMS error and windowed error over time, especially after feedback or reactivation events. Use aligned spectral comparisons with documented windows where useful. Distinguish isolated rounding from increasing or persistent divergence. Preserve failing artifacts for investigation outside Git. No blanket epsilon or spectral similarity override. Any exception requires explicit review; listening supplements automated checks for future candidates.

## 3. Compact performance baseline

At **48 kHz**, run **1 and 16 voices** for each of:

| Workload | Definition |
| --- | --- |
| Default | Initialised settings, pitch input establishing voice count, no modulation cables |
| Static complex | Four audible operators, mixed Ratio/Fixed, internal PM, shaping, fold and feedback, no external CV modulation |
| Heavy | Complex synthesis, distinct pitches, all 17 destinations driven at audio rate with meaningful nonzero depths, external PM and limited saturation |

Use Additive for the first two module workloads and both modes for heavy with identical controls and input streams. Engine cases consume matched effective parameters, not mode labels. Reuse identical streams. Obtain dynamic streams outside timing using test-only preparation and validate matching output against the module after accounting for voltage scaling. If matching cannot be demonstrated, do not present a subtraction as module overhead.

Use small dedicated opt-in executables and simple machine-readable output, not a benchmarking framework. Reuse deterministic case data where useful without coupling sonic checks to timing. Freeze exact workload definitions before recording results.

### Timing protocol

- Record actual plugin compiler commands and match optimisation, floating-point and target settings, not just `-O3`. Use no sanitizers for timings. Keep existing correctness tests separate. Record hardware, power conditions, background load, versions and workload identifiers.
- Use `std::chrono::steady_clock` around calibrated batches, not individual samples. Exclude construction, allocation, signal generation, logging and file I/O. Consume and verify all lanes' results to prevent dead-code removal. Characterise unavoidable input feeding, parameter-stream reads and result consumption with control runs; report material overhead rather than subtracting it blindly.
- Start with 2 s process warm-up, at least 250 ms per case warm-up, 250–500 ms timed batches and nine repetitions. Ensure sufficient simulated duration to cover modulation cycles. Use equivalent starting states and reproducibly balanced ordering. Adjust from feasibility evidence and record changes. Confirm important differences in a fresh process.
- Retain raw runs, median, range and relative scaled median absolute deviation (1.4826 × MAD / median). Aim for ≤1%; repeat noisy cases above 3%. Treat unresolved differences comparable to run variability as inconclusive. Use paired alternating baseline/candidate measurements for later approved changes, not fastest-run comparisons.
- Report ns per host sample across all voices, ns per voice/sample, ms per second of audio, scaling versus mono and relative mode differences. Estimated single-core real-time budget percentage = ns/host sample × sample rate / 10,000,000. This is not Rack's CPU meter. Matched module minus engine time is only an estimate: compiler context, memory traffic and harness overhead differ.

## 4. Sampling profiles

Profile sustained versions of the initial workloads separately from timing. Start with contrasting mono and polyphonic, default and heavy cases at both layers. Use optimised symbolised builds, initially 15–30 s captures, extending when sample counts are inadequate. Prefer Time Profiler; use `sample` as corroboration or fallback. Record tool, duration, useful sample counts, inclusive/self attribution and symbol or inlining limitations. Exclude startup and distinguish driver work from synthesis. Check optimised compiler output if needed to establish whether apparently repeated work survives compilation. No production counters or disabling inlining to manufacture attribution.

## 5. Evidence-led expansion

Complete a small scaling series at 4 and 8 voices for selected reference workloads and compare 44.1 and 96 kHz against 48 kHz at representative voice counts. Report per-sample and per-second costs. Do not cross all axes. Beyond these anchors, record the question and evidence motivating each diagnostic and stop when the decision is supported or the remaining uncertainty is explicit.

| Observation | Focused comparison |
| --- | --- |
| Large module overhead or mode difference | Unpatched, patched zero attenuation, connected 0 V, constant nonzero, slow and audio-rate CV; single versus many destinations, broadcast versus polyphonic. Match effective synthesis where possible to separate mode arithmetic from changed sound. |
| High frequency/preparation cost or unexpected scaling | Ratio versus Fixed, identical versus distinct pitches, static versus moving controls. Identify dependencies per rate, sample, operator and voice; verify actual repetition and required invalidation. |
| Waveform or fold hotspot | Sine, triangle, saw, pulse and morph regions, fold off/fade-in/active and fold types. |
| Routing or feedback hotspot | Serial, parallel and shared routes, feedback levels, internal/external PM and zero-output cases without skipping operator advancement. |

Consider redundancy, common work, caching and behaviour-preserving fast paths only as hypotheses. Do not implement trial optimisations in this investigation.

## 6. Rack validation

Use the production plugin and follow `AGENTS.md` for installation, full restart, browser and post-sync whitelist checks or isolated development-profile verification. Record the actual profile and limitations. Compare default and heavy patches at 1 and 16 voices at 48 kHz, including a heavy mode comparison; add cases only to validate material findings. Record Rack version, audio device, buffer, sample rate, threads, UI settings, patch recipe and CV sources. Observe settled module CPU readings over repeated documented intervals, reporting range and meter resolution. Separate generator and host costs. Use running-Rack samples if available. If blocked, request manual readings and distinguish missing validation from successful standalone timings.

## 7. Deliverables and stop condition

Retain documented independent sonic commands, immutable reference and environment manifests, coverage and checker validation, reproducible benchmark commands and compact raw baseline data. Report feasibility, uncertainty, profile evidence, representative Rack readings, unexplained discrepancies and platform gaps. Do not claim Windows coverage without testing.

Rank evidenced opportunities by observed cost, plausible recoverable benefit (not promised speedup), workloads affected, confidence, implementation complexity, sonic and compatibility risk, portability and maintainability. For caching include invalidation and audio-rate implications. Recommend a sequence, including deferral or no change where appropriate. Mark unverified conclusions explicitly. Stop for review. No performance target justifies changing sound, and no finding authorises a production change.
