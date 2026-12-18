# wintoid changelog

## 2.4.1

### FourV2

- Turning Coarse clockwise now raises pitch in Ratio mode, just as it does in
  Fixed mode. The original 15 ratios remain available, with 12 new harmonics
  from `5:1` through `16:1`.
- Older patches and presets automatically retain their saved tuning. Ratio
  knob positions may move. External automation that sets Coarse directly can
  produce different pitches. Randomising Coarse now favours higher harmonics.

## 2.4.0

### FourV2

- **Modulation mode:** New modules use Additive CV, so a resting 0 V envelope
  leaves the knob value alone. Patches and presets without a saved mode use
  Legacy, preserving the previous response. Switch modes per module.
- **Fixed frequency:** Enter notes such as `C2`, `A4` or `Eb5` on Coarse as
  well as numerical frequencies. Fine stays where you set it.
- **Algorithm:** Choose 1–16 directly from the context menu. The checkmark,
  knob and routing diagram follow the same selection, including undo and redo.
- **Selective randomisation:** Choose what Rack's Randomize changes globally,
  under General, across All operators or on OP1–OP4. The menu stays open for
  multiple edits and shows mixed selections with a dash. Settings are undoable,
  saved with patches and presets, copied on duplication and preserved by
  Initialize and Randomize. Older saves default to all parameters enabled.
- **Performance:** FourV2 spends less time computing waveforms and routing
  operators in tested patches. In a headless Rack 2.6.6 comparison at 48 kHz
  on an Apple M5 Pro with one engine thread, 16-voice module CPU time fell by 11.4%
  for serial sine PM without feedback, 14.7% and 16.3% for heavy Additive and
  Legacy patches respectively, and 51.8% for four parallel sine carriers.
  These are relative savings against the pre-optimisation development build,
  not whole-patch savings or a comparison with the published 2.3.3 binary.
  Parallel carriers are a particularly favourable case. Results depend on
  patch, hardware and host; desktop and other-platform results remain unverified.

See the [FourV2 manual](README.md#fourv2) for the CV calculations, compatibility
rules and examples of randomising just one aspect of a sound.
