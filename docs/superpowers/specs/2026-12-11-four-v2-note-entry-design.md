# FourV2 Fixed-mode musical note entry

Date: 2026-12-11

Status: approved, implemented and accepted after successful user evaluation
in Rack (2026-12-11).
See the [implementation plan](../plans/2026-12-11-four-v2-note-entry.md) for
verification evidence and delivery status. Additional approval-stage
requirement: characterize near-maximum float Hz through the complete quantity
conversion with nonzero Fine, especially negative Fine, without changing
existing numerical semantics or silently fixing pre-existing issues.

## Purpose and scope

Allow a user to enter a musical note such as `C2`, `A4`, `D#5` or `Eb5` in
an operator's Coarse text field while in Fixed mode. Entering a note targets
the resulting fixed frequency, including Fine, just like entering Hz.

This is a small text-entry change, not a new frequency mode or tuning system.
The accepted modulation work remains untouched.

### Goals

- Preserve all currently accepted numerical frequency formats and behavior.
- Accept case-insensitive note names, sharps/flats and signed octaves.
- Use 12-tone equal temperament with A4 = 440 Hz.
- Preserve existing Fine compensation, frequency bounds and numeric display
  precision/round-trip behavior.
- Leave parameters unchanged for invalid or unsupported input.
- Handle arbitrarily long/extreme octave text without integer overflow or
  unsafe non-finite/out-of-range floating-point conversions.
- Test the parser and actual FourV2 quantity without adding a test framework.

### Non-goals

- Note entry in Ratio mode, Four V1, Vortex or other modules.
- Displaying note names instead of the existing frequency readouts.
- Alternate tuning, microtonality, cents suffixes or MIDI input changes.
- Parameter/port identity, serialized state, panel, oscillator or modulation changes.
- Performance profiling/optimisation, visualization, MetaModule investigation,
  companion modules or supporting infrastructure for those projects.
- Version bump, release or push. Development stays on main as requested.

## Existing implementation

`src/FourV2/FourV2.cpp::CoarseParamQuantity::setDisplayValueString()` selects
between `parse_frequency_hz()` in Fixed mode and `parse_ratio()` in Ratio mode.
A successful Fixed parse is passed to
`four_v2::coarse_from_fixed_frequency(hz, fine())` before setting Coarse.

That inverse divides the target Hz by the current Fine multiplier and clamps
Coarse to 0–14. Coarse alone spans approximately 1 Hz–10 kHz. Fine shifts the
reachable endpoints; the resulting range is not a separate fixed 1–10000 Hz
clamp. Do not reset Fine or add a second range policy for note input.

`src/text_entry.h` is shared with Four and both Vortex versions. Its existing
frequency parser accepts bare numbers and optional Hz/k/kHz units using
`strtof`; it rejects non-finite results. Its numeric formatting retains five
significant figures, with existing round-trip tests below 0.1 cent. Compact
panel readouts use separate formatting. None of those behaviors changes.

## Approaches

**Chosen, previously agreed: separate opt-in note parser.** Add
`bool parse_note_frequency_hz(const std::string& text, float& hz)` to
`wintoid::text_entry`. Only FourV2 Fixed-mode entry calls it. Keep it
Rack-independent and C++11-compatible.

**Rejected: extend `parse_frequency_hz()` globally.** That would silently
change accepted input in other modules. Numerical parsing must remain
unchanged.

**Rejected: put parsing into the oscillator/frequency model or introduce a
new note parameter.** This is an alternate text representation of the same
continuous Coarse value; new engine semantics or state are unnecessary.

## Input grammar

After trimming surrounding whitespace using the existing unsigned-character
`isspace` convention:

`note-letter [accidental] [octave-sign] octave-digits`

- Note letter: ASCII A–G, upper- or lower-case.
- Accidental: optional single `#` or `b`/`B`; the uppercase flat spelling
  follows the agreed case-insensitive note-text policy (`EB5` = `Eb5`).
- Octave sign: optional `+` or `-`; no sign means nonnegative.
- Octave digits: one or more ASCII decimal digits. Leading zeros are accepted.
- No internal whitespace, suffixes, fractional octaves, multiple accidentals
  or trailing characters. Validate the entire string, including any embedded
  NUL, rather than stopping early at a C-string terminator.

Examples accepted: `C2`, `a4`, `D#5`, `Eb5`, `eb5`, `C-1`, `A+4`,
`C04`, and surrounding spaces/tabs/newlines.

Examples rejected: empty input, `H4`, `A`, `C#`, `C 4`, `C# 4`, `C--1`,
`C4.5`, `C##4`, `Ebb5`, `A4 Hz`, Unicode sharp/flat symbols and trailing junk.

A single accidental is an arithmetic semitone adjustment, including octave
crossings: `B#3` = `C4` and `Cb4` = `B3`. No enharmonic spelling table or
special-casing is needed.

The parser assigns its output argument only on success. A failed parse must
leave both the output argument and, through the quantity, the parameter alone.

## Pitch calculation and extreme-input policy

For pitch class C=0, D=2, E=4, F=5, G=7, A=9, B=11 and accidental -1/0/+1:

`semitone = 12 * (octave + 1) + pitchClass + accidental`

`Hz = 440 * 2^((semitone - 69) / 12)`

Use signed bounded arithmetic and double-precision calculation before
producing float Hz. Do not reuse the `uint8_t` MIDI helper (it cannot represent
negative notes), or the rounded 261.63 Hz V/OCT reference (which would slightly
mistune the requested A4-based equal temperament).

### Approved safe parsing policy

- Accumulate octave magnitude with saturation at 256, while consuming and
  validating every remaining digit. This is a computation guard, not a
  musical range limit. Values beyond that magnitude cannot return to the
  float-frequency range through a single accidental.
- Apply the sign after bounded magnitude parsing. Even intermediate signed
  semitone arithmetic stays small and cannot overflow.
- Recognized positive-frequency notes that are finite as float Hz are accepted,
  even outside the oscillator's reachable range. The existing inverse then
  handles endpoint clamping, including Fine.
- Reject frequencies above `float`'s maximum before narrowing; leave the
  parameter unchanged. This matches numerical Hz input that overflows `strtof`
  and is rejected as non-finite.
- Extremely low notes that round/underflow to 0 float Hz are accepted as zero
  for conversion purposes, giving the existing lower Coarse endpoint. This
  follows current numerical underflow handling: `strtof` can return finite
  zero, which the existing parser accepts. It does not create a zero-Hz
  oscillator; Coarse still clamps normally and Fine remains in effect.
- Avoid evaluating a huge exponential: saturated positive octaves are known
  overflow and rejected; saturated negative octaves map to zero. For other
  bounded exponents, check representability before narrowing and handle
  underflow deliberately. Never cast an out-of-range double to float.
- Malformed text is rejected regardless of how extreme the octave is. For
  example, an enormous negative octave followed by junk must not clamp Coarse.

This policy distinguishes a syntactically valid but out-of-oscillator-range
frequency (normal clamping) from an unrepresentable positive frequency
(ignored, like equivalent numeric overflow). There is no arbitrary musical
octave cutoff and no exception to established numerical entry semantics.

## Quantity integration and invariants

In Fixed mode:

1. Try the existing numerical `parse_frequency_hz()` unchanged.
2. If it fails, try `parse_note_frequency_hz()`.
3. If either succeeds, call the existing inverse with the same current Fine,
   then `setValue()` as today. Otherwise return without changing the parameter.

Ratio mode continues to call only `parse_ratio()`.

Entering `A4` with Fine at +50 cents changes Coarse so that the resulting
fixed frequency is 440 Hz, not 440 Hz raised another 50 cents. Fine remains
+50 cents. If the requested target is outside the range attainable at that
Fine setting, clamping is exactly the same as numerical entry.

No note text is persisted. No new IDs, parameters, JSON fields, tuning state
or mode flags are introduced. Both modulation modes behave identically for
text entry and retain their selected mode.

Reference frequencies (approximate, not exact decimal equality requirements):

| Input | Hz |
| --- | ---: |
| C2 | 65.406391 |
| C4 | 261.625565 |
| A4 | 440 |
| D#5 / Eb5 | 622.253967 |

Keep all numeric output formatting and existing precision tests unchanged.
A note's converted float and an appropriately precise equivalent numerical
frequency must select the same Coarse value through the same inverse. The
rounded six-decimal reference values above need frequency tolerance, not
bit-identical parsing expectations.

## Verification and delivery

Extend existing tests, not infrastructure:

- `tests/test_text_entry.cpp`: reference frequencies (relative tolerance
  1e-6), case/accidentals/enharmonic crossings, whitespace, signed/negative
  octaves, leading zeros, full-string validation, unchanged output on failure,
  extreme positive rejection and extreme negative lower-end behavior. Include
  very long digit strings and invalid tails under ASan/UBSan.
- Preserve the current numerical parser, Ratio and all existing <0.1-cent
  numeric display round-trip regressions; explicitly retain note rejection
  by the old numeric parser.
- `tests/test_four_v2_rack.cpp`: use the existing actual `CoarseParamQuantity`
  via `getParamQuantity()` for all four operators. Compare note and numerical
  entry, current Fine at -100/0/+50/+100 cents, unchanged Fine and mode,
  invalid-input no-op, Ratio-mode no-op for note names, and both range ends.
  Exercise both Legacy and Additive module states without changing their DSP.
- Test reachable negative octaves (e.g. C-1), ordinary out-of-range notes
  (C-10 and C20), huge positive/negative octave strings and embedded NUL.
  Do not merely test conversion helpers in place of actual quantity entry.
- Characterize existing numerical entry at `FLT_MAX`, its next smaller float,
  and the finite frequency of B123, at Fine -100/-50/-1/0/+50/+100 cents. Then
  test B123 through actual note entry, the same inverse and quantity setter.
  Assert finite legal Coarse, finite resulting fixed Hz and unchanged Fine/mode;
  compare note and precise equivalent numerical entry. C124 is above float Hz
  range and must be ignored before inverse conversion, regardless of Fine.
- A planning-stage probe of the current parser and model helper observed that
  near-maximum finite Hz divided by a negative-Fine multiplier can overflow
  internally to positive infinity, after which the existing clamp returns
  Coarse 14 and finite resulting Hz. This is existing numerical behavior,
  not a new parser defect or proof of the complete quantity path. Preserve
  it unless separately discussed; if actual quantity tests reveal unsafe or
  unexpected behavior, stop and discuss before expanding implementation scope.
- Run the full portable suite, focused Rack-linked suite and normal plugin
  build. Follow `AGENTS.md` for `make install`, full Rack restart and honest
  normal-profile or isolated-profile installation evidence.
- User evaluation: enter the example notes in Fixed mode, compare numeric
  entry with nonzero Fine, check invalid text and range endpoints, and confirm
  Ratio entry remains unchanged. User acceptance precedes the performance pass.

Parser and actual quantity regressions are now implemented, including the
complete near-float-limit conversion path with nonzero Fine. Current results
and installation/user-acceptance status are recorded in the implementation
plan. No frequency-model or DSP change was required. Windows remains unverified;
MetaModule is outside scope. Keep all repository text technical/musical without
external attribution or private sources.

## Approval gate

The focused design, extreme-octave policy and implementation/testing plan are
approved. No profiling or unrelated follow-on work is authorized; Rack user
evaluation and acceptance, followed by separate authorization for the next
stage, are required before the performance investigation.
