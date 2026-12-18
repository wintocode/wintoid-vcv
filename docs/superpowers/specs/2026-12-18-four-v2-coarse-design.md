# Four V2 Coarse direction and range

Clockwise movement should raise operator pitch in both modes. Give higher harmonics more positions without losing any saved ratio. Leave Four V1 untouched.

## Approaches

Reversing the existing table fixes direction but still favours subharmonics. Extending to 8:1 balances the range; 32:1 approaches V1's reach but makes selection finer. Choose 16:1 for harmonic range and knob usability. Keep the raw 0–14 parameter range so Fixed mode needs no rescaling.

## Behaviour

Use 27 ascending positions: 1:8, 1:7, 1:6, 1:5, 1:4, 1:3, 1:2, 2:3, 3:4, 1:1, 4:3, 3:2, then every integer ratio from 2:1 through 16:1. Position i maps to 14 × i / 26, counting from zero. Round to the nearest position for playback and display. Typed ratios use the same mapping. Default to 1:1 (position 9). Fixed mode retains its continuous frequency curve and typed entry.

## Compatibility and acceptance

On patch or preset restore without data.coarseMappingVersion, interpret each saved Ratio operator using the original rounding and descending table, then set the new position for that same ratio. Leave Fixed values and Fine untouched. Save coarseMappingVersion: 2 in module data and do not remigrate marked saves. Preserve existing modulation and randomization settings.

Check all 15 legacy ratios, fractional positions including rounding boundaries, mixed modes, absent data, save/reload, all 27 new positions and Fixed frequency equivalence. Saved tuning is the compatibility target, not knob angles or the other mode's pitch after switching. External automation driving raw Coarse positions can produce different ratios; document this limitation.
