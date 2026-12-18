# Four V2 Coarse Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Raise pitch clockwise through 27 ratios without retuning saved operators.

**Architecture:** Keep raw Coarse continuous and centralise index conversion in the model. Ship the mapping and Rack restore conversion atomically so no intermediate build silently retunes patches.

**Tech Stack:** C++, Rack SDK, Jansson, Make, Python source checks.

**Spec:** `docs/superpowers/specs/2026-12-18-four-v2-coarse-design.md`

## Global Constraints

- Four V2 only; no V1 edits. Preserve parameter IDs, 0–14 range, Fixed curve, Fine and existing module data.
- No normal-profile installation. Keep legacy fixtures unchanged.

## Review Focus

- Half-step legacy values round before reversing.
- A missing Coarse entry must not convert an existing live value.
- A marked preset loaded twice must not drift.
- Non-finite Ratio input must fall back to unison, not raw 9.
- Typed ratios must target knob positions, not table indices.

---

### Task 1: Correct Coarse and migrate existing saves together

**Files:**
- Modify `src/FourV2/model.h` (mapping), `src/FourV2/engine.h` (defaults), `src/FourV2/FourV2.cpp` (Rack integration), `README.md` (user behaviour).
- Test `tests/test_four_v2_model.cpp`, `tests/test_four_v2_engine.cpp`, `tests/test_text_entry.cpp`, `tests/test_four_v2_module.py`, `tests/test_four_v2_rack.cpp`.

**Interfaces:** Consume `int ratio_index(float)`, `float coarse_from_ratio(float)` and `void FourV2::fromJson(json_t*)`. Add `four_v2::DEFAULT_COARSE`, `float four_v2::coarse_from_index(int)` and `float four_v2::legacy_ratio_coarse(float)`.

- [ ] Replace descending model assertions with `TEST(ratios_ascend_and_round_trip)` and register it. Use independent expected labels from the spec and corresponding numeric fractions. For each i=0…26 use `float c=14.f*i/26.f; ASSERT(ratio_index(c)==i); ASSERT_NEAR(coarse_from_ratio(expectedValue[i]),c,1e-6f); ASSERT(strcmp(ratio_label(c),expectedLabel[i])==0);` in namespace four_v2 scope. Check both sides of each midpoint ±0.0001, clamps, `ASSERT(ratio_value(NAN)==1.f)` and unison at 126/26. Update engine and text-entry expectations for the same musical inputs, retaining Fixed assertions.
- [ ] Add and call `static void coarse_restore()` in the Rack suite. Use the old README's 15 labels as an independent oracle for IDs 6–9, modes 30–33 (use named frequency-mode IDs). For every old index k assert `CHECK(strcmp(four_v2::ratio_label(restored),oldLabels[k])==0);` for k and k±0.49 within bounds; k+0.5 selects k+1 for k<14. Load a mixed unmarked preset with raw `{14,5.123,0,7}`, modes `{0,1,0,1}`; assert ratios 1:8 and 4:1, exact Fixed values, unchanged Fine and Fixed Hz. Repeat without data and with additive mode and disabled randomization; verify those fields retain existing semantics. Omit one Coarse ID on a reused module and check its raw value stays put. Check saved `data.coarseMappingVersion` is integer 2 and two marked restores keep all four raw values identical. Exercise both existing fixture types. Check Initialize gives 1:1 and quantity entry `16:1` gives raw 14.
- [ ] Extend the Rack history test after restoring an unmarked preset with only OP1 Coarse enabled. Assert `CHECK(enabled(id)==(id==FourV2::OP1_COARSE_PARAM));` for every randomizable ID before and after save/reload. Repeat in Ratio and Fixed modes, using the existing 32-draw isolation loop and `history::ModuleChange` snapshots. Require at least one changed Coarse value, all draws within 0–14, every excluded parameter unchanged, and exact pre/post raw values and selections on undo/redo. Do not change Rack randomisation or assert probabilistic distribution thresholds.
- [ ] Run `make -C tests test_four_v2_model && tests/test_four_v2_model` and separately `make -C tests rack-run`. Require behavioural failures for ascending ratios and legacy restore before editing production code.
- [ ] In `model.h` set count 27, unison index 9, `DEFAULT_COARSE=14.f*9/26`, ascending spec table. Convert index i to `14.f*i/26`; clamp raw c before `floorf(c*26.f/14.f+0.5f)`. Return raw positions from nearest-log-distance typed lookup and fallback. Keep Fixed conversion intact. Legacy helper uses `coarse_from_index(14 - (int)floorf(clampedOld + 0.5f))` with old fallback 5.
- [ ] In engine and module replace raw unison defaults, browser preview and Ratio fallbacks with `DEFAULT_COARSE`, not index 9. Retain Fixed fallback 5 where previously used. Update stale source checks in `test_four_v2_module.py` to enforce the shared default. Check `rg -n 'opCoarse|DEFAULT_RATIO_INDEX|RATIO_COUNT' src/FourV2 tests` for remaining index assumptions.
- [ ] In `FourV2.cpp` write integer 2 in `dataToJson()`. After `Module::fromJson(root)` only when marker absent, iterate four operators once; require a numeric saved Coarse entry by parameter ID and restored Ratio mode before applying the legacy helper to that parameter. Do not mutate input JSON or bypass existing modulation/randomization restore.
- [ ] Update README Four V2 list, endpoints, default, typed examples and migration note: knob angles, later mode switches and external automation can differ; raw Fixed mapping unchanged.
- [ ] Run `make -C tests run && make -C tests rack-run` expecting both suites to exit 0, including existing legacy audio equivalence. Do not regenerate legacy fixtures.
- [ ] Run `make && make dist && ls dist/*.vcvplugin` and `git diff --check`; expect a package and no whitespace errors. Report package path and outside-sandbox `make install` plus full Rack restart, not normal-profile verification.
- [ ] Review `git diff --stat`, stage only changed files listed above and commit `fix: raise Four V2 Coarse pitch clockwise and migrate legacy ratios`.
