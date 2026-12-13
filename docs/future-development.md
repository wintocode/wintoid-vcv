# Future development

This is a record of follow-on work and exploratory possibilities, not an
implementation plan. Status is explicit for each section. Nothing here
authorizes implementation, prototyping, supporting infrastructure, or
architectural refactoring. Promote an item to a design specification under
`docs/superpowers/specs/` only after discussion and approval; approve that
design before preparing an implementation plan.

## 2.4.0 release scope

FourV2's [Additive and Legacy modes](superpowers/specs/2026-12-11-four-v2-modulation-design.md),
Fixed note entry, Algorithm menu and selective randomisation are implemented
and accepted in Rack. This includes All operators, mixed indicators and menus
that stay open during edits. See the [manual](../README.md#fourv2).

Optimisation is closed and modulation range visualisation has been dropped.
The candidate passed musical evaluation and was accepted for final release.
[Release verification](release-candidate-2.4.0.md) distinguishes that acceptance
from targeted listening comparisons, simultaneous desktop measurement and
cross-platform checks still outstanding. No further optimisation is authorised.

MetaModule integration and companion modules remain separate longer-term
projects. Keep the workstreams separate. Acceptance of one does not authorize
implementation of the next; each requires its own approved design and plan.

## Completed in 2.4.0: Fixed-mode musical note entry

**Status:** [focused design](superpowers/specs/2026-12-11-four-v2-note-entry-design.md)
approved, including extreme-octave handling and complete quantity testing near
float limits with nonzero Fine. The [implementation/testing plan](superpowers/plans/2026-12-11-four-v2-note-entry.md)
is implemented on main with parser and actual-quantity regression coverage,
and accepted in Rack on 2026-12-11. The original requirements below are
historical, not outstanding tasks.

- Add an opt-in note parser in `src/text_entry.h`, used only by FourV2's
  Fixed-mode frequency quantity. Keep existing numerical parsing unchanged
  and avoid changing entry behavior in other modules or Ratio mode.
- Accept case-insensitive A–G, an optional single sharp (`#`) or flat (`b`),
  and a required signed integer octave. Accept surrounding whitespace, not
  internal whitespace or trailing text.
- Use 12-tone equal temperament with A4 = 440 Hz. Examples: C2 = 65.406391 Hz,
  C4 = 261.625565 Hz, A4 = 440 Hz, D#5 = Eb5 = 622.253967 Hz.
- Support negative octaves. Parse extreme octave numbers safely without
  integer overflow, non-finite conversions, or unintended parameter changes.
- Note entry must behave like equivalent numerical frequency entry,
  including Fine compensation and existing out-of-range clamping. Invalid
  or unsupported text must leave the parameter unchanged.
- Preserve parameter representation, serialization, numeric display
  precision and round-trip behavior. Add parser and actual quantity tests.

## Closed: FourV2 performance investigation and optimisation

**Status:** [conditional sine evaluation](four-v2-warp-results.md) and the
[feed-forward routing and history change](four-v2-routing.md) are retained.
See the [cumulative Rack engine comparison](four-v2-performance.md#simultaneous-rack-engine-comparison).
Keep the [sonic and adversarial checks](four-v2-sonic.md) and benchmarks.
[Sharing operator reads](four-v2-control-reads.md) and the [zero-feedback
bypass](four-v2-feedback.md) were rejected. Specific A/B listening results
remain unrecorded.
Phase-increment caching is deferred. No further optimisation is planned.
The original scope below records constraints and hypotheses, not open tasks.

### Original objective and investigation candidates

Reduce CPU usage wherever reasonably possible without compromising sound
quality, synthesis capabilities, portability, maintainability or backwards
compatibility. Establish reproducible CPU benchmarks for 1, 4, 8 and 16 voices
at representative sample rates, comparing unmodulated and heavily modulated
patches and different synthesis configurations. Measure Legacy versus Additive
modulation and profile actual bottlenecks rather than relying on assumptions.

Candidate investigations, not prescribed optimisations:

- Eliminate redundant calculations, particularly values common across voices.
- Cache frequency calculations and other values that do not change each sample,
  with correct invalidation that preserves audio-rate behavior.
- Examine waveform generation, phase wrapping, waveshaping, wavefolding,
  feedback and CV-processing costs.
- Consider fast paths for inactive modulation or waveshaping only where
  existing behavior is preserved.

Let profiling results determine priorities. Review the findings and discuss
and approve proposed optimisations before modifying the DSP implementation.
Measure each optimisation's benefit independently wherever practical; do not
accept sound, compatibility or maintainability trade-offs solely to improve
benchmarks without explicit approval.

### Portability and implementation boundaries

Prefer straightforward, portable C++ changes within the existing DSP
architecture. Keep the oscillator engine Rack-independent and understandable.
Development and testing are primarily on macOS; avoid unnecessary platform
branches or architectural differences that cannot readily be verified elsewhere.

Explicit SIMD, processor-specific intrinsics and restructuring the engine for
vectorised polyphonic processing are out of scope. Normal compiler
auto-vectorisation is acceptable; do not add architecture-specific flags or
dependencies. If profiling identifies substantial explicit-SIMD potential,
bring it to a separate design discussion covering cross-platform testing,
maintainability and future MetaModule implications.

### Sonic and compatibility invariants

Preserve:

- Existing 2x internal oversampling, including its feedback and timing behavior.
- Continuous advancement of all four operator phases for every active voice,
  including operators whose Output is zero.
- Audio-rate modulation capabilities, existing feedback and routing.
- Both Legacy and Additive modulation semantics and existing patch sound.

Do not reduce oversampling or add selectable oversampling factors in this
pass. Internal-rate changes can affect feedback and saved patches, so require
separate design discussion and approval even if profiling motivates them.

Accompany optimisations with appropriate DSP regression tests, numerical
comparisons and listening tests. Keep before/after measurements reproducible
and report platform coverage honestly. Eventual MetaModule resource constraints
are worth remembering, but MetaModule-specific investigation, testing and
optimisation remain separate work.

## Dropped: FourV2 modulation range visualisation

Modulation range arcs, clipping indicators and their supporting DSP measurements
are no longer planned.

## Exploratory companion module ecosystem

**Status:** unapproved possibilities; names and feature sets are provisional.
Recording them does not authorize detailed design or any implementation.

### Shared musical principles

- FourV2 remains an independent, continuously running Eurorack-style complex
  oscillator, with sound available at its outputs.
- Do not turn its panel into a conventional self-contained synthesizer with
  four sets of envelope controls or an embedded performance matrix.
- Additional capabilities are optional. Companion modules should be useful
  independently wherever practical, with conventional CV connections.
- Optional Rack expander docking could reduce patch cables without removing
  modular flexibility. Indicate an active docking connection clearly.
- Preserve existing patches. Polyphony, performance and future MetaModule
  compatibility matter, but do not justify premature abstraction.

### Four Env — quad polyphonic envelope companion

The most developed concept, but still exploratory:

- Four independently configurable polyphonic envelopes.
- A common polyphonic gate input, potentially individual gate overrides.
- Four independent polyphonic CV outputs for standalone use.
- Possible automatic internal connection when docked beside FourV2, with a
  clear connection indication.
- Explore multiplying operator levels when docked rather than simply feeding
  additive Output CV. Output knobs would establish relative peak levels;
  envelopes would shape their evolution. Existing CV inputs remain available
  for additional modulation.

Open questions: envelope architecture (ADSR or more compact alternatives),
retriggering, gate routing, voice mapping, external CV interaction, docking
activation, disconnect behavior and MetaModule support.

### Four Mod — modulation generator companion

Possible directions: multiple LFOs, tempo synchronization, random/stepped
signals, correlated sources, configurable internal destinations and ordinary
CV outputs for standalone use. Routing and docking remain open questions.

### Four Matrix — dynamic PM routing companion

Explore voltage control of individual operator-to-operator PM routes and
strengths, allowing the algorithm itself to evolve. A later design must
investigate the existing immutable routing architecture, feedback topology
and cycle handling; do not change these now.

### Four Performance — expressive control companion

Possible sources: velocity, polyphonic pressure, MPE-style expression,
timbre/slide and key tracking, with configurable routing to operator
parameters. Aim for expressive controller integration without expanding
FourV2 into a complete performance modulation matrix.

### Future multi-expander considerations

Before implementing the first companion, discuss whether multiple companions
must coexist and whether chaining is needed. Topics for that later design:

- A common, versioned communication protocol and expander discovery.
- Additive and multiplicative contributions, ownership and precedence.
- Polyphonic channel mapping.
- Safe communication across audio threads and deterministic latency.
- Connection/disconnection during playback and defined fallback behavior.
- Rack and MetaModule support and backwards compatibility.

These are discussion prompts, not a framework specification. Do not build
transport abstractions, messages or docking infrastructure in advance of an
approved concrete companion design.

## MetaModule follow-up

**Status:** separate future compatibility work, not a blocker for Rack.
Known modulation-mode persistence, selection and lifecycle questions are
recorded in [the compatibility handoff](metamodule-compatibility.md#deferred-fourv2-modulation-mode-compatibility).
Do not investigate or modify the sibling consumer as part of the Rack
modulation project.
