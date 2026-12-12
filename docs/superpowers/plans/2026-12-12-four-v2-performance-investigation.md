# FourV2 Performance Investigation Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Establish a permanent bitwise sonic check and a reproducible, evidence-led performance baseline without changing FourV2 production code.

**Architecture:** Build small test-only executables against isolated source roots. Share deterministic inputs, not timing dependencies, between the sonic suite and the measurements. Gate later work on feasibility, reproducibility and observed costs.

**Tech Stack:** Portable C++ matching the plugin build, Python 3 standard library, Git, Rack SDK, optional external macOS Instruments and `sample`.

**Spec:** [Approved investigation design](../specs/2026-12-12-four-v2-performance-investigation-design.md). Read it and `AGENTS.md` before execution. Plan awaits separate approval.

## Global Constraints

- Execute natively and sequentially on main; no branches, worktrees, delegation, push, version change or release. Leave `tests/.DS_Store` untouched. Commit only listed paths.
- Immutable original: `e92e8540b2064f695b296af97073672923ac5394`. Never advance it after an optimisation. No production edits, instrumentation or optimisation experiments.
- Preserve Rack independence, 2x timing, continuous operation of all four operators including zero Output, routing, feedback, external PM, audio-rate controls, both modulation modes and patch sound.
- No SIMD work, engine restructuring, new architecture flags, dependencies, visualisation, MetaModule or companion work. No sandbox changes or bypasses.
- Match production optimisation and floating-point settings; keep sanitizer correctness runs separate. No arbitrary tolerance. Follow the spec's evidence and stop conditions.

## Review Focus

1. A missing Git object or leaked candidate header must fail, not compare the candidate with itself (Task 2).
2. Signed zero, one-bit changes, non-finite or incomplete streams must not pass (Task 2).
3. Disconnected Rack output or missing SDK must not produce a silent combined pass (Task 3).
4. A muted operator must actually become audible with retained history, even in a feedback case (Task 3).
5. Timed work must exclude capture hooks; unmatched replay must not yield an overhead estimate (Task 4).

---

## Files and conventions

All commands run at repository root. Set `D=tests/four_v2`, `R=docs/four-v2-performance.md`, `S=docs/four-v2-sonic.md`, `E=docs/four-v2-evidence`, `export RACK_DIR="$PWD/Rack-SDK"` and `out=$(mktemp -d)`; use an accessible temporary directory. Recreate temporary artifacts from recorded commands after reboot. Use `git add -- <paths> && git commit -m '<message>' -- <paths>` for each listed commit after `git diff --cached --check` on those paths. No changes to default test targets.

- `$D/build.py`: shared compilation and source isolation only. `$D/cases.h`: deterministic inputs. `$D/drive.h`: conditional engine or Rack adapter, no timer.
- `$D/sonic.py`, `$D/render.cpp`, `$D/test_sonic.py`: comparison/manifest CLI, rendering and contract tests. `$S` documents independent use.
- `$D/bench.cpp`: timed batches and sustained workload. `$D/measure.py`: opt-in runs, controls and CSV summaries. `$R` records commands, feasibility, profiles and conclusions. `$E` holds compact manifests and CSV only.
- Reuse `tests/test_four_v2_rack.cpp` patterns for construction, port setup and **separate untimed** capture. Do not include its test main. Keep helpers local; no framework, fixture audio, binaries or trace bundles in Git.

### Task 1: Establish feasibility before building the suite

**Files:** Create `$D/{build.py,bench.cpp}` and `$R`. **Interface:** `build.py: build(source: Path, root: Path, layer: str, output: Path) -> Path`; layer `engine` or `module`. CLI `python3 "$D/build.py" bench LAYER OUTPUT`. Executable accepts `--probe` and `--hold SECONDS`.

- [ ] Record `git status -sb`, `git rev-parse HEAD`, `uname -a`, `sw_vers`, compiler/SDK versions and `make -Bn plugin.dylib` compile/link commands. Verify `git diff --exit-code e92e854 HEAD -- src Makefile`. Resolve unexpected production differences before measuring.
- [ ] Define probe acceptance: `assert len(times)==9 and min(times)>0 and len(set(digests))==1` for nine equal, fresh-state batches per launch. Run `python3 "$D/build.py" bench engine "$out/engine"`; expect missing builder before implementation.
- [ ] Implement only the builder and a mono default loop in `bench.cpp` using `engine_process()` or actual `FourV2::process()`. Use the SDK include/link arrangement in `tests/Makefile:114–122`, not its sanitizer flags. Compile from the selected `root/src`, emit dependencies and commands. Save an explicit portable engine compile recipe independent of the SDK, derived from the verified settings. Keep engine free of SDK includes. Export `DYLD_LIBRARY_PATH="$RACK_DIR"` for local Rack-linked runs. Consume varying, finite, non-silent output; reject a dead loop. Use the timing protocol in Task 4 for the probe, not the complete matrix.
- [ ] Run `for l in engine module; do python3 "$D/build.py" bench "$l" "$out/$l" && "$out/$l" --probe && "$out/$l" --probe; done`. Record clock resolution, digest agreement, dispersion, cross-launch drift and loader errors separately. Recheck unstable timings before treating them as usable.
- [ ] Try `xcrun xctrace record --template 'Time Profiler' --time-limit 10s --output "$out/probe.trace" --launch -- "$out/engine" --hold 20`; export `xcrun xctrace export --input "$out/probe.trace" --toc > "$out/toc.xml"`. Select the actual time-profile table from the TOC, export via `--xpath`, and identify workload frames and sample counts. Record the exact successful selector, not just trace creation.
- [ ] Run `"$out/engine" --hold 20 & pid=$!; sample "$pid" 5 -file "$out/probe.txt"; wait "$pid"`. Verify identifiable stacks. Separately check an authorised running Rack PID with FourV2 active using `sample "$rack_pid" 5 -file "$out/rack.txt"` and, where permitted, `xcrun xctrace record --template 'Time Profiler' --attach "$rack_pid" --time-limit 10s --output "$out/rack.trace"`. Verify attribution and meter availability separately. No unrelated targets.
- [ ] Record each capability as usable/restricted/unavailable. At any restriction notify the operator with exact reproducible commands, build revision, working directory, PID selection, expected files and minimal metadata to return. Never rely on sandbox-only paths for external reruns. Check returned revision, symbols, workload and timing validity. Pause dependent work if evidence is missing; if neither sampler works, seek review. Commit listed files: `test: establish FourV2 measurement feasibility`.

### Task 2: Pin the original and prove standalone engine comparison

**Files:** Create `$D/{cases.h,drive.h,render.cpp,sonic.py,test_sonic.py}`, `$S`; extend `$D/build.py`. **Interfaces:** `Case caseFor(int id, int rate, int voices)`; `Driver(const Case&)`, `void Driver::step(int frame, float* outputs)` in the selected layer. `sonic.py: compare(a: bytes, b: bytes, frames: int, voices: int) -> dict` returns `different`, `first` (zero-based frame/lane or None), peak, RMS and window errors; malformed data raises `ValueError`. CLI `sonic.py engine|module|both --out DIR` exits nonzero on any discrepancy.

- [ ] Write `test_sonic.py` standard-library tests with these assertions (two interleaved lanes, one frame); run `python3 -B "$D/test_sonic.py"` and confirm missing comparator.

```python
z = bytes(8)
assert compare(z, z, 1, 2)['different'] == 0
for bit in (1, 0x80000000):
    r = compare(z, struct.pack('<II', 0, bit), 1, 2)
    assert (r['different'], r['first']) == (1, (0, 1))
for bad in (z[:-1], z+b'0', struct.pack('<ff', 0, float('nan')), struct.pack('<ff', float('inf'), 0)):
    with self.assertRaises(ValueError): compare(z, bad, 1, 2)
```

- [ ] Implement strict length, shape and finite checks outside unsafe-math compilation. Compare little-endian float32 bytes frame-first then lane; calculate errors in double, including per-second windows and peak location. Report original and candidate bits and values at first disagreement. Save failures outside Git; never normalise, align or discard startup.
- [ ] Add `test_missing_pin` and `test_foreign_header`: `with self.assertRaises(RuntimeError): extract('0'*40, tmp)` and `with self.assertRaises(RuntimeError): check_deps(original, [candidate/'src/FourV2/engine.h'])`. Confirm red, then implement `extract(rev: str, dest: Path) -> Path` and `check_deps(root: Path, deps: list) -> None` in `build.py`. Check Git object type, archive the full pinned tree into an empty directory, reject project dependencies outside the chosen source root except shared test files; allow declared SDK/system paths. No pin override in CLI. Rebuild both binaries in separate paths; verify expected engine header present.
- [ ] Implement engine driver and render CLI. Use fresh states, one call per lane/frame, identical explicit frame-indexed events and host dt. Emit per-case shape, actual inputs (hash explicitly serialised fields, never struct padding), output digest and build manifest per spec §2. Compare two independent original launches, then candidate. Reject mismatched input hashes or build conditions before interpreting a waveform difference.
- [ ] Start with one second of 48 kHz sine, mono and four distinct pitches; require finite changing output and different lanes. Run `python3 -B "$D/test_sonic.py"` and `env -u RACK_DIR python3 -B "$D/sonic.py" engine --out "$out/e"`; expect zero differences without Rack. Document commands in `$S`. Commit listed files: `test: compare FourV2 engine renders against immutable Git source`.

### Task 3: Complete sonic coverage and freeze original fingerprints

**Files:** Extend Task 2 drivers, suite, tests and `$S`; create `$E/sonic.json`. **Interface:** same CLI and driver; `Case` adds explicit algorithm, mode, event sequence, duration and stable case ID. No profiler or benchmark dependency.

- [ ] Add `test_coverage` against the emitted case manifest: for each layer `assert algorithms == set(range(1,17)) and rates == {44100,48000,96000} and lanes == {1,4,8,16}`; require `fold_types == {0,1,2}`, module modes `{'Legacy','Additive'}`, 17 exercised destinations and all event classes below. Run tests; expect incomplete coverage.
- [ ] Add negative integration checks: `assert run_both_with_missing_sdk.returncode != 0` using a nonexistent `RACK_DIR`; `assert actual_channels == requested` on every frame. Confirm failure for an intentionally disconnected output during test development. Set the Rack test output connected, populate pitch input channel count, use `modelFourV2->createModule()`, explicit mode, actual ports, controls and `ProcessArgs`; consume volts directly. No engine interception in sonic renders.
- [ ] Implement a rotating set, not a cross product: 16 two-second cases per layer, one per algorithm (map display number to zero-based index), cycle rates, lane counts and fold types independently; run each module case in both modes. Start at frame zero, use deterministic phase-offset inputs, first quarter static, then slow CV, audio-rate CV and pitch/frequency changes. Include mixed Ratio/Fixed, Tune/Coarse/Fine steps, Warp sweep including endpoints, fold zero/fade-in/active, internal and external PM. Alternate mono broadcast and independent poly CV; include unplugged, connected zero, zero depth, signed depths and clipping. Engine gets effective parameter schedules, not synthetic mode logic. Freeze exact events and waveform definitions in versioned cases; verify exercised values from input records.
- [ ] Add an eight-second high self-feedback case at 48 kHz per layer with one carrier muted for two seconds then audible, other carriers silent, no state reset. Assert `assert pre_peak == 0 and post_peak > 0` and check phase advances while muted from test-visible engine state at multiple frames. Include muted modulator re-entry on a routed algorithm. Check error windows through the end; on divergence retain aligned samples, investigate first cause and optionally compare same-window spectra. Listening cannot waive a failure.
- [ ] Run `python3 -B "$D/test_sonic.py"`, `python3 -B "$D/sonic.py" module --out "$out/m"` and `python3 -B "$D/sonic.py" both --out "$out/all"`. Expect complete coverage, identical reference repeats and no candidate differences. Run `make -C tests run` and `make -C tests -B rack-run RACK_DIR="$RACK_DIR"` separately for correctness. Resolve discrepancies before baseline timing.
- [ ] Save only compact original hashes, coverage, input identity, full pin and environment in `$E/sonic.json`. On subsequent runs compare rebuilt original hashes against the manifest separately from local paired comparisons. Test with an altered temporary historical hash: require a drift diagnostic even when the local pair matches. Document toolchain drift and never overwrite fingerprints automatically. Commit named files: `test: freeze engine and full-module FourV2 sonic coverage`.

### Task 4: Measure the compact baseline

**Files:** Extend `$D/{bench.cpp,drive.h,cases.h,build.py}`; create `$D/measure.py`, `$E/baseline.csv`; update `$R`. **Interface:** `python3 -B "$D/measure.py" initial --out DIR` builds and runs the grid. `bench --case ID --voices N --rate HZ --hold SECONDS` repeats the selected workload for profiling. Preserve probe mode.

- [ ] Define checks `assert len(module_cases)==8`, `assert len(times)==9`, `assert all(t>0 for t in times)` and `assert overhead(unmatched_pair) is None`. Run initial command; expect missing runner. Freeze P1 default, P2 mixed static complex and P3 heavy per spec §3, 1/16 voices at 48 kHz, Additive throughout plus Legacy P3. Log parameter values and signal hashes.
- [ ] Prepare matched engine inputs in a **separate untimed build** using the capture pattern in `tests/test_four_v2_rack.cpp:7–24`. Replay effective `EngineParams` and external cycles per lane; check same startup and every output after ×5 scaling against the uncaptured module. Deduplicate identical streams. Verify timed module dependencies/symbols contain no capture wrapper. Introduce a one-sample replay discrepancy in a test and require an unavailable overhead result. If matching fails, report independent measurements only.
- [ ] Time batches with `steady_clock`; precompute input data, apply it in the loop, consume each lane. Time matched feed/read/sink controls separately. Exclude allocation, generation, formatting and validation. Use a documented bounded input period spanning modulation cycles; repeat without resetting state inside a batch. Record memory footprint and stream-read cost. Use 2 s warm-up, ≥250 ms per case, calibrated 250–500 ms batches, nine balanced repetitions with recorded ordering and equal starting conditions. Record deviations justified by Task 1.
- [ ] Implement `measure.py` with standard-library CSV and statistics. Keep raw elapsed ns, frames, case, layer, rate, voices, mode, repetition, controls and build/workload IDs. Report median, range, scaled MAD/median, ns/frame, ns/voice/frame, ms/audio second, mono scaling, mode delta and single-core equivalent per spec. Check `assert budget_percent(1000,48000)==4.8`. Aim ≤1% variability; rerun above 3%, flag unresolved noise. Confirm material differences in a new process.
- [ ] Run initial command, verify all checks and re-run combined sonic CLI after shared driver edits. Commit code first: `test: add opt-in matched FourV2 timing workloads`. Repeat initial run at that clean tracked revision; publish raw CSV and build/environment record in `$E/baseline.csv` and `$R`: `docs: record compact FourV2 performance baseline`.

### Task 5: Profile and expand only where justified

**Files:** Update `$R`, `$D/measure.py`, `$E/baseline.csv`; extend `$D/cases.h` only for justified diagnostics. **Interface:** `python3 -B "$D/measure.py" scaling --out DIR` uses Task 4 output schema.

- [ ] Repeat Task 1's usable capture commands with sustained default and heavy workloads at 1 and 16 voices, both layers, 15–30 s each. Verify optimised symbols and timing consistency. Record sample counts, self/inclusive shares, startup exclusion, driver overhead and ambiguous inlining; do not treat sampled timings as baseline. Inspect compiler output only to resolve attribution questions.
- [ ] Before adding cases, record each hypothesis, comparison and stopping rule in `$R`. Assert `assert widths48 == {1,4,8,16} and rates_at_extremes == {44100,48000,96000}` over merged default and heavy Additive results per layer. Run scaling command; expect unsupported before extending runner.
- [ ] Add missing 4/8 voice points at 48 kHz and 44.1/96 kHz at 1/16 for those anchors. Run scaling command, verify merged coverage and compare both cost/frame and cost/audio second. Keep new clean revision IDs. For evidenced questions use the comparison table in spec §5, one variable at a time; stop when supported or explicitly inconclusive. Verify input differences and matched controls before attributing costs.
- [ ] Commit measured driver changes separately before final recorded runs: `test: add focused FourV2 scaling cases`. Recheck sonic CLI if shared cases changed. Commit recorded profiles, raw rows and findings: `docs: document FourV2 profiles and scaling evidence`.

### Task 6: Validate in Rack and stop for review

**Files:** Update `$R` only. **Interface:** report links to `$S` and `$E` with reproducible commands and a ranked decision table.

- [ ] Follow `AGENTS.md` for build, `make install`, full restart, browser and post-sync whitelist verification or isolated development profile. Confirm loaded binary identity. Record actual profile and constraints. If blocked, request specific manual readings using Task 1's handoff, not a claimed pass.
- [ ] At 48 kHz reproduce P1 and P3 at 1/16 voices including heavy Legacy. Record patch settings, CV sources, device, buffer, engine threads, UI and Rack version. Observe three settled 15 s intervals per case; report ranges and display resolution. Separate generator costs and corroborate with permitted Rack samples. Explain discrepancies or mark unresolved.
- [ ] Audit `$R` against spec §7. For each opportunity link timing rows and profile evidence, distinguish observed cost from recoverable benefit, state mono/poly impact, confidence, complexity, sonic/compatibility risk, invalidation needs, portability and maintenance. Recommend order, deferrals and no-change options. Label missing evidence and Windows coverage honestly.
- [ ] Verify `git diff --exit-code e92e854 HEAD -- src res Makefile plugin.json`, `git status -sb` and path-scoped whitespace checks. Commit `$R`: `docs: report FourV2 Rack validation and optimisation opportunities`. Stop for review; no DSP changes or follow-on work.
