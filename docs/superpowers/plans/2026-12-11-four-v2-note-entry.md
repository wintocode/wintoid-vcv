# FourV2 Fixed-mode Note Entry Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans for the agreed native execution, task by task. Steps use checkbox (`- [ ]`) syntax for tracking. Work directly on main; do not create a worktree or branch.

**Goal:** Accept musical note names in FourV2 Fixed-mode Coarse text entry while preserving numerical entry, Fine compensation, limits, Ratio mode and serialized state.

**Architecture:** Add one opt-in Rack-independent parser to the existing shared text-entry header. Invoke it only after numerical parsing fails in FourV2 Fixed mode, then use the existing inverse/quantity setter. Reuse the existing pure tests and single Rack-linked executable; no new test framework or production abstractions.

**Tech Stack:** C++11, standard-library parsing/math, Rack 2 SDK, existing ASan/UBSan C++ suites, existing Python contracts and panel checks.

**Spec:** [Approved note-entry design](../specs/2026-12-11-four-v2-note-entry-design.md)

**Status:** approved for native implementation directly on main. Implementation
and Rack user acceptance will be tracked separately; no follow-on work is authorized.

## Global Constraints

- Only FourV2 Fixed-mode text entry gains note support. Keep existing numerical and Ratio parsing unchanged, including other modules' accepted inputs.
- Preserve A4 = 440 Hz, enharmonic semitone arithmetic, signed octaves and the approved full-string/whitespace grammar.
- Bound octave magnitude accumulation at 256 while validating all remaining digits; reject positive float-frequency overflow, map extreme negative underflow to existing lower-end behavior, and never narrow an out-of-range double to float.
- Use the current Fine value and `coarse_from_fixed_frequency()` unchanged; do not reset Fine, add a second frequency clamp or silently repair pre-existing numerical behavior.
- Preserve both modulation modes, every ID/range/default, numeric display precision, parameter representation and patch serialization. Do not modify oscillator/DSP/model behavior.
- Keep the shared parser Rack-independent, C++11-compatible and dependency-free. Do not reuse unsigned MIDI conversion or the approximate 261.63 Hz V/OCT reference.
- No profiling/optimisation, visualization, MetaModule investigation, companions, panel changes, version bump, push or release.
- Use native execution on main with logical verified commits. Leave unrelated `tests/.DS_Store` untouched and unstaged. Commit approved design/plan documentation before production changes.
- Follow `AGENTS.md` for privacy, build/install, full Rack restart and honest normal/isolated-profile verification. User acceptance is required before subsequent work.

## Review Focus

1. Finite near-maximum float Hz with negative Fine may overflow inside the old inverse; Task 1 characterizes the complete numeric quantity path and Task 2 tests the new note path without quietly changing semantics.
2. Saturated octave parsing must still reject junk, extra signs, internal whitespace and embedded NUL; Task 1 pins unchanged output on failure and Task 2 unchanged parameters.
3. Enharmonic spelling can cross octave boundaries; Task 1 tests B#3/C4 and Cb4/B3 and Task 2 verifies actual resulting frequency.
4. Fine-dependent reachable endpoints differ from a hard 1–10000 Hz range; Task 2 compares actual note and numeric entry at both endpoints without changing Fine.
5. Shared infrastructure must not broaden other modules' inputs or change Ratio/display round trips; Tasks 1/2 retain numeric-parser note rejection, Ratio no-op and all existing precision tests.

## File map and size limit

Modify production files `src/text_entry.h` (one new parser, plus necessary standard headers) and the Fixed branch/comment in `src/FourV2/FourV2.cpp` only.

Extend `tests/test_text_entry.cpp` and `tests/test_four_v2_rack.cpp`. Existing Makefile targets already cover both production files and their dependencies; do not create targets, executables, fixtures or frameworks for this feature. Preserve existing source-contract tests; update one only if an intentional integration change genuinely invalidates it.

Update the Fixed-mode README instructions and the status in `docs/future-development.md`/this design/plan. Record concise automated/manual results and limitations in this plan's execution-status section at delivery, rather than adding another tracking system. The approved modulation verification record remains historical and unchanged.

## Task 1: Characterize existing range behavior and add the opt-in parser

**Files:** `tests/test_four_v2_rack.cpp`, `tests/test_text_entry.cpp`, `src/text_entry.h`.

**Interface produced:** `wintoid::text_entry::parse_note_frequency_hz(const std::string& text, float& hz) -> bool`; output is assigned only on success. No existing parser signature/body changes.

- [ ] **1. Establish baseline and preserve the approved starting point.** Run `make -C tests -B -j4 run` and `make -C tests -B rack-run RACK_DIR=../Rack-SDK`; inspect exit codes/logs. Commit approved design/plan/future-status documentation separately after review, excluding unrelated files. Do not begin if baseline failures are unexplained.
- [ ] **2. Add a passing characterization test for the actual existing numeric quantity before parser changes.** In the existing Rack executable, use `makeModule()`, `getParamQuantity()` and `setDisplayValueString()`, for each operator in Fixed mode and both modulation modes. Set `quantity->smoothEnabled = false` in this direct-entry test so parameter results can be inspected immediately; do not alter production smoothing. At Fine `{-100,-50,-1,0,50,100}`, submit max float, `nextafter(max,0)`, B123-equivalent Hz (approximately `3.28241755e38`) and half max, formatted with `max_digits10` precision. Assert finite Coarse exactly 14, finite resulting fixed frequency, and unchanged Fine and modulation mode. Also assert numeric overflow `1e999` leaves a prior Coarse value unchanged. Run `make -C tests rack-run` and expect PASS for existing behavior. If it fails, investigate and discuss before any inverse/model change.
- [ ] **3. Record the existing numerical edge, not a new fix.** The planning-stage parser/model probe showed internal positive-infinity division for max Hz at negative Fine, followed by finite upper-end clamping. Do not assert that every intermediate is finite or instrument floating overflow as a newly forbidden numerical semantic. The complete quantity must still remain finite/legal; if there is an unsafe observable outcome, stop and discuss scope rather than broadening this feature.
- [ ] **4. Write failing pure note-parser tests.** Add named cases with literal expectations: C2/C4/A4/D#5/Eb5 within relative tolerance `1e-6`; mixed case including `EB5`; `B#3 == C4`, `Cb4 == B3`; `C-1` approximately 8.1757989156 Hz; `A+4`, `C04` and surrounding spaces/tabs/newlines. Assert old `parse_frequency_hz("A4", ...)` still rejects notes. Reuse the existing assert harness, not another runner.
- [ ] **5. Add failure/extreme tests to that same parser test cycle.** Reject `""`, `H4`, `A`, `C#`, `C 4`, `C# 4`, `C--1`, `C4.5`, `C##4`, `Ebb5`, `A4 Hz`, Unicode accidentals and explicit-length `std::string("A4\0junk", 7)`, leaving a sentinel Hz unchanged. Accept B123 as finite below float max; reject C124 unchanged. Test 10,000-digit positive octave rejection, negative octave success with 0 Hz, long leading-zero octaves still resolving A4, and invalid tails after either saturated sign. No integer wrap, exception or unsafe narrowing is permitted.
- [ ] **6. Verify red.** Run `make -C tests test_text_entry`; expect the missing `parse_note_frequency_hz` API, not a typo or unrelated failure.
- [ ] **7. Implement only the parser.** Trim by bounded string indices using unsigned-character whitespace handling, parse ASCII letter/optional accidental/sign, validate all decimal digits with saturated accumulation, calculate signed semitones within bounded arithmetic and double Hz, guard float representability/underflow, and assign Hz only on success. Do not call or modify numerical parsing from inside this helper. Do not introduce regex, locale objects, exceptions or a generic parser framework.
- [ ] **8. Verify green and commit.** Run `make -C tests test_text_entry && tests/test_text_entry`, `make -C tests rack-run`, and the full portable suite. Confirm all prior numeric/Ratio/round-trip expectations remain unchanged. Commit the parser and its tests, including the existing-quantity characterization, with no model/inverse change.

## Task 2: Integrate and test actual FourV2 quantity entry

**Files:** `src/FourV2/FourV2.cpp`, `tests/test_four_v2_rack.cpp`; `tests/test_four_v2_module.py` only if required for an intentional obsolete contract.

**Interfaces consumed:** Task 1 parser; existing `parse_frequency_hz()`, `coarse_from_fixed_frequency(float hz, float fineCents)` and `ParamQuantity::setValue()`. **Produced:** new accepted Fixed-mode text without new state or public module APIs.

- [ ] **1. Write failing actual quantity tests before changing the Fixed branch.** For all four operators in both modulation modes, set Fixed mode and Fine `{-100,0,50,100}`. Compare note and numeric entry for C2/C4/A4/D#5/Eb5/C-1 and enharmonic crossings. Use the same parsed float Hz formatted with `max_digits10` for the numeric equivalence check, not the compact display or rounded reference table. Reset Coarse to a sentinel before each entry, assert the new note actually changes it, then require identical resulting Coarse for equivalent Hz and unchanged Fine/mode. For reachable targets require resulting frequency within 0.1 cent; keep numeric display/readout formatting and existing round-trip expectations unchanged.
- [ ] **2. Test no-op/range/serialization behavior through that quantity.** Submit invalid strings and embedded NUL and require exact prior Coarse/Fine/other parameters/mode. In Ratio mode, notes must be ignored and existing `3:2`/numeric ratio entry must still work. Compare `C-10`, `C20` and `C-4` with numeric equivalents at nonzero Fine to pin both range ends, including C-4 below the Fine=+100 lower endpoint. Huge positive notes leave Coarse unchanged; huge negative notes match numeric `0` lower clamping. After note entry, save/restore through existing module JSON and require the same numeric parameter values/mode with no note field or identity changes.
- [ ] **3. Extend the upper-range characterization to note entry.** For every operator and both modes, enter B123 with Fine `{-100,-50,-1,0,50,100}` and compare it with precise numeric Hz through the actual quantity. Assert finite Coarse 14, finite resulting Hz and unchanged Fine/mode, including the known internal overflow at -100. Enter C124 at the same Fine values and require no change, since the numeric source-frequency range is checked before Fine compensation. Keep the max/next-down/half-max numeric cases from Task 1. If the new path differs from existing numerical semantics, diagnose it; if a pre-existing unsafe outcome is uncovered, discuss before changing the inverse.
- [ ] **4. Verify red.** Run `make -C tests rack-run`; expect note-entry assertions to fail because the current Fixed branch ignores musical text. Confirm the numeric boundary characterization still passes.
- [ ] **5. Integrate minimally.** In the existing Fixed branch, try numerical parsing first and then the opt-in note parser on failure. On success invoke the unchanged inverse with current Fine and existing setter; otherwise return. Update the nearby input-format comment. Leave Ratio handling, display formatting, all modulation and oscillator code unchanged.
- [ ] **6. Verify green and commit.** Run `make -C tests rack-run` and `make -C tests -B -j4 run`. Review the diff: no `model.h`, `engine.h`, modulation DSP, IDs, JSON schema or other-module edits. Commit only the integration and its regression tests.

## Task 3: Document, verify, install and obtain Rack acceptance

**Files:** `README.md`, `docs/future-development.md`, this plan and its approved design (status/evidence updates only).

- [ ] **1. Document user entry and boundaries.** Explain that users right-click the Coarse knob's editable value in Fixed mode to enter notes; frequency displays stay numeric/read-only. Include A4, sharp/flat equivalence, negative octaves, Fine compensation, normal range clamping, invalid/overflow no-op and unchanged Ratio behavior. Do not advertise support in other modules.
- [ ] **2. Run final verification and scope review.** Run `git diff --check`, `make -C tests -B -j4 run`, `make -C tests -B rack-run RACK_DIR=../Rack-SDK` and `make -B -j4`. Reuse the existing SDK-linked tests for all numerical extremes; report SDK/internal-constructor/deployment warnings and sanitizer limitations honestly. No CPU timing, profiling, benchmarking or new infrastructure. Review all changes against the approved scope and record any remaining gap.
- [ ] **3. Install and fully restart Rack.** Run `make install`; if the sandbox again blocks the normal user directory, report that and use the `AGENTS.md` isolated-profile route without claiming normal installation. Fully quit/relaunch the relevant Rack instance; verify the current package was loaded. Respect the normal post-sync whitelist gate or the documented isolated-profile exception. Do not overwrite user presets/settings or introduce package/linker changes for this feature.
- [ ] **4. Give the user a short interactive checklist and record only confirmed outcomes.** In Fixed mode try C2, A4, D#5/Eb5, C-1 and whitespace/case variants; compare `A4` with `440` at Fine +50 and -100 without moving Fine. Try C-4/+100, C20 and B123/-100 endpoint behavior, then invalid H4/C124 and Ratio-mode note rejection. Save/reopen to confirm numeric state persists. Do not infer UI success or listening results from headless tests. Windows remains unverified unless actually tested; MetaModule remains out of scope.
- [ ] **5. Commit evidence and stop for acceptance.** Keep verified logical commits on main. Mark technical delivery separately from user acceptance. No performance investigation or other follow-on work starts until the user has evaluated and accepted note entry and separately authorized the next stage. Do not push, bump version or release.

## Current evidence and pre-existing behavior

A temporary planning-stage probe exercised the existing numerical parser and
model helper, not the complete Rack quantity: max float, next-smaller float,
B123-equivalent Hz and half max at Fine -100/-50/-1/0/+50/+100. All returned
Coarse 14 and finite resulting Hz. Max/next-down with negative Fine and B123
with Fine -100 produced intermediate positive infinity in division, safely
clamped by the current inverse. No source change was made for that probe.
Complete quantity verification is explicitly Task 1/2 work, not a result
already established by this plan. No note parser or feature tests exist yet.

## Execution handoff

Native execution on main is already selected. Review this plan before
implementation; no execution-method choice needs reopening. Preserve the
approved extreme-octave policy and discuss any material departure or unsafe
pre-existing outcome before expanding scope. This feature needs two modified
production files, the two existing C++ test files and short documentation—not
another Rack test framework or a frequency-model refactor.
