# wintoid 2.4.0 — release verification

**Accepted for final release.** FourV2 2.4.0 passed musical evaluation after
feature-level Rack testing. The accepted candidate is the final build target;
there are no further production changes. See the [changelog](../CHANGELOG.md)
and [manual](../README.md#fourv2). Acceptance does not imply every diagnostic
comparison below was performed.

## Final local checks

- [x] Musical evaluation and release acceptance.
- [x] macOS arm64: full regression suite and Rack-linked tests, including
  compatibility, selection history and menu dismissal.
- [x] [Sonic regression](four-v2-sonic.md): 54 bitwise matches against `e92e854`
  (18 engine, 36 module), three audio/history transition matches and 6,144
  matching prepared PM values. These are local renders, not listening results
  or tests of other platforms.

## Compatibility and regression checks

Run `make -C tests run` and `make -C tests rack-run` with the matching Rack
SDK. Build with `make && make dist`. Follow [the installation procedure](../AGENTS.md#installing-changes-into-vcv-rack)
for the distinction between staging an isolated package and testing the normal
profile. Check the embedded manifest, not just the archive name.

- Preserve model and parameter IDs. Algorithm 1–16 uses the panel parameter
  and Rack parameter history. Fixed notes reuse numeric Coarse storage; neither
  the menu nor note spelling adds saved state.
- A fresh instance uses Additive. On **every** complete restore, including
  presets applied to configured modules, only `data.modulationMode` equal to
  `"additive"` selects Additive. Absent or unknown values select Legacy.
- `data.randomizationDisabled` is an optional array of excluded parameter IDs.
  Restore the original eligible set before applying valid exclusions. No array
  or no `data` means all 54 currently eligible controls, independent of mode.
  Preserve the [old-format fixtures](../tests/fixtures/four_v2/README.md).
- Rack's `randomizeEnabled` flags drive all menu scopes. Each edit records
  changed IDs only. Test mixed undo, repeated clicks, outside dismissal, clone
  independence, Initialize and Rack's separate Randomize history. Neither
  command changes the mode or selection.

## Follow-up checks not certified by release acceptance

- [ ] **Normal-profile discovery.** Confirm installed version and browser
  visibility after a cold launch, Library sync and whitelist check.
- [ ] **Targeted listening comparisons.** No separate results recorded for
  historical Legacy patch A/B, resting envelopes, slow and audio-rate Warp
  sweeps, feedback, routing transitions or polyphony in both modes.
- [ ] **Desktop performance.** Follow the [simultaneous Rack Pro protocol](four-v2-evidence/rack/README.md#outstanding-desktop-check).
  Verify both builds and advancing meters. The [measured headless comparison](four-v2-performance.md#simultaneous-rack-engine-comparison)
  is original `e92e854` versus retained `7ffcf22`, not a fresh candidate run.
  Earlier desktop comparisons covered different builds. Do not combine gains.
- [ ] **Cross-platform verification.** Repeat [matched reference and candidate checks](four-v2-sonic.md#fresh-verification-on-each-target)
  on each supported target, including Windows (actual packaged DLL) and Linux.
  Check both modes and compare exact audio bits on the same target/toolchain.
  MetaModule is a separate project, not a requirement for this Rack release.

Historical plans, fixtures and [modulation verification](four-v2-modulation-verification.md)
retain their original development versions. Do not relabel their results as
2.4.0 release candidate tests.
