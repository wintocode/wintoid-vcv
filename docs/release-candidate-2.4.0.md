# wintoid 2.4.0 — release candidate verification

**Feature freeze.** The [changelog](../CHANGELOG.md) and [manual](../README.md#fourv2)
describe the Rack changes. Feature-level UI acceptance is not release sign-off.
No further optimisation or modulation range visualisation is planned.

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

## Still open

- [ ] **Musical evaluation and listening.** Cold-launch the candidate, confirm
  its version and normal-profile browser visibility after sync. Compare older
  Legacy patches with the original when available. Check resting envelopes,
  Warp sweeps across waveform boundaries at slow and audio rates, feedback,
  routing transitions and polyphonic patches in both modes. Numerical matches
  do not replace listening.
- [ ] **Desktop performance.** Follow the [simultaneous Rack Pro protocol](four-v2-evidence/rack/README.md#outstanding-desktop-check).
  Verify both builds and advancing meters. The [measured headless comparison](four-v2-performance.md#simultaneous-rack-engine-comparison)
  is original `e92e854` versus retained `7ffcf22`, not a fresh candidate run.
  Earlier desktop comparisons covered different builds. Do not combine gains.
- [ ] **Cross-platform verification.** Repeat [matched reference and candidate checks](four-v2-sonic.md#fresh-verification-on-each-target)
  on each supported target, including Windows (actual packaged DLL) and Linux.
  Check both modes and compare exact audio bits on the same target/toolchain.
  MetaModule remains separate and unverified; it needs real hardware validation
  before any compatibility claim.

Historical plans, fixtures and [modulation verification](four-v2-modulation-verification.md)
retain their original development versions. Do not relabel their results as
2.4.0 release candidate tests.
