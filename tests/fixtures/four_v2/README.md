# Pre-modulation-mode FourV2 fixtures

`legacy-module.vcvm` was captured from the actual Rack-linked FourV2 module
at production revision `90d5ac3` (the approved-documents commit, identical DSP
to `4bf19c4`), before adding any modulation-mode code. Rack SDK 2.6.6 on
macOS ARM64 serialized the module with ID 101, OP1 Output = 0.2 and its
attenuverter = 0.75. There is deliberately no `data` object.

`legacy-patch.vcv` is an assembled uncompressed Rack patch, not a historical
user patch. It contains two copies of that captured module. The source has
ID 100, Algorithm 7, OP1 Output = 1 and Output CV depth = 0; its Main output
feeds the target's OP1 Output CV. Positions and cable metadata were assembled
using Rack's patch JSON schema. It exercises old-patch loading with a connected
source, while the standalone fixture exercises old module/preset restoration.

Tests must not rewrite these files. Explicit-mode and malformed-data test
variants are made in memory. Both files are safe to load as copies in an
isolated development profile; begin with the output attenuated.
