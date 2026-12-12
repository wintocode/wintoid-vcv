# FourV2 routing trial: adversarial sonic audit

**No differing bit found between the immutable original and the proposed patch in any matched build.** This is evidence for the tested builds, not a guarantee for arbitrary compilers. The original **does** change when compiled with other arithmetic settings. Keep the original Git object, current build flags and exact-bit gate. Do not promote the [trial](../routing-clamp.patch) or a new reference on the strength of timing results.

Scope: `e92e8540b2064f695b296af97073672923ac5394` versus `2d7c3e5792841d36a48d98c7d8377d5ccab80684` plus `routing-clamp.patch`, not just Warp versus trial. Source hashes match the [timed trees](../artifacts.json). This compares the retained Warp change too. Apple M5 Pro, macOS 27.2.1 arm64, Apple clang 21.0.0 (clang-2100.4.1.1), Rack SDK 2.6.6, default floating-point environment. Isolated packages, no browser or listening claim.

## Why the entry clamp is redundant

Let `C` be `engine_signal`, **not** `engine_unit` or the DC blocker's separate `prevOutput`. The following refers to the unpatched `src/FourV2/engine.h`.

1. `C(x)` first replaces a non-finite value with the lower bound, −1. It returns −1 for values below −1, +1 for values above +1 and otherwise returns the input itself (`engine_clamp`, `engine_signal`, lines 68–81). Thus its range is finite `[−1,+1]`. On that interval it selects the input without arithmetic: endpoints, subnormals and both signs of zero included. In particular `C(C(x)) = C(x)` bit for bit at source level.
2. **Base case.** Construction and `reset` create four +0 histories (lines 14–29). Module construction, reset and sample-rate changes clear runtime state. Voice-count changes reset just the entering or leaving lanes; untouched lanes keep their histories (`src/FourV2/FourV2.cpp:186–227,367–381`, `src/polyphony.h:22–31`). Saved modulation mode is not an operator-state restore.
3. **Induction step.** Both oversampled passes evaluate every operator, regardless of routing, carrier status, gain or Master. Each unconditional history write stores `C(wave_fold(...))` *before* Output weighting (lines 251–280). Every operator therefore leaves every completed pass in the interval. Bypassed or idle lanes that receive no call cannot leave it. Switching algorithms, tuning, CV or modulation mode adds no writer. This proves the invariant for all reachable valid histories, without assuming a bound on the upstream waveform or the filter state.
4. **Use before overwrite.** The removed assignment at line 244 preceded the read into `previous[]` at line 257. No other operation reads those history slots in between. The original snapshot saw `C(C(h))`; the candidate sees `C(h)`. Self-feedback reads only that snapshot. Both passes still overwrite every raw history slot. Even an externally supplied out-of-range initial history still meets the read clamp before feedback. The argument assumes normal single-owner processing, not concurrent state corruption or trapping FP exceptions.

As a separate compiler check, [clamp.cpp](clamp.cpp) passed **all 2,130,706,434 binary32 encodings** in `[−1,+1]` (two signs × `0x3f800001` magnitudes) through both the scalar function and a four-element loop compiled at plugin flags. Every returned bit matched its input. The two source trees emitted identical helper disassembly. An independently compiled integer checker called external functions without LTO; the compiler could not optimise away the input/return comparison. This checks these compiled forms of `C`, not every possible compiled engine.

## Differential evidence

The [existing suite](../../../four-v2-sonic.md) passed again: 54 frozen renders, three transition renders including state, 6,144 direct PM values and the historical fingerprint checks. The portable sanitizer and Rack-linked tests also passed. The following is **additional** coverage, not a replacement. [challenge.cpp](challenge.cpp) uses fixed xorshift32 streams, independent builds and real time-varying inputs. The two schedules ran separately at the engine and at the Rack-linked module in both Additive and Legacy. Each module schedule was also repeated through a common SDK loader calling `Module::process` in each actual unpacked plugin, checking modulation mode before rendering.

| Schedule per layer | Frames | Active lane samples | Conditions |
|---|---:|---:|---|
| Continuous, seed 49979687 | 8,388,608 | 8,388,608 | 174.76 s, 48 kHz mono, no reset. First 4,194,304 frames at maximum feedback and PM Depth, 262,144 frames per algorithm; then rapid and sustained routing changes. |
| Changing, seed 67867967 | 786,432 | 6,684,672 | Six 131,072-frame blocks: 44.1, 48, 88.2, 96, 192, 32 kHz. Change width every 2,048 frames, visiting all widths 1–16. The module performs its real lane and rate resets. The standalone engine deliberately preserves state across changes and resumes paused lanes. |

Both schedules reach all 256 ordered algorithm pairs, including holds, all three Fold types and both tuning modes. They stress audio-rate parameters, silent Master windows, muted operator re-entry, extreme pitch including increment limiting, external PM, bipolar CV up to ±24 V, disconnection, mono broadcast and short/full polyphonic CV. Stimuli include ±0, subnormal and near-unity levels and the floats immediately below, at and above Warp ⅓ and ⅔ and the 0.02 Fold fade boundary. CV composition may move a module control off a boundary; the direct engine supplies these values without CV remapping.

- **45,219,840 primary lane samples** (15,073,280 per layer). At each active lane after each host frame, compare audio and 11 state floats: phase and unscaled previous waveform of each operator, DC input, DC output and pole. That's **497,418,240 state comparisons**. The loader checks the 30,146,560 module voltages separately; it does not inspect private plugin state. These are comparisons within a layer, not between engine units and volts. The first oversampled pass is not separately instrumented.
- **4,194,304 additional direct prepared PM values** (seed 32452843). Independent signs, differing source gains, exact/near cancellation, negative subnormal products, signed zero feedback and nonzero feedback. Detect changes before adding phase or filtering. A one-bit edit from +0 to −0 in the saved stream failed `cmp` at byte 16.
- **Sensitivity control.** The [known bad history rewrite](../history.patch) with the same inputs first differed in DC output at frame 1 (`b8beec00` vs `b8beed60`), while Master was zero. Audio first differed at frame 512 (`bf17cc6e` vs `bf17cc70`). The actual candidate matched both files. No negative-control result counted as a passing trial.

The comparator uses complete raw little-endian float32 files, frame then active lane then field, **not** just digests. Metadata and renderer checks cover shape, input fingerprints, non-finite outputs/state and the history bound. [Recorded checks](checks.json) retain the input fingerprints and SHA-256 of the equal streams, not replacement fixtures. No numerical tolerance, sign exception, skipped startup interval, alignment correction or RMS criterion.

## Arithmetic audit

[Original disassembly](original.dis) and [candidate disassembly](../routing-clamp.dis) are from the unstripped plugin builds. Each packaged executable text section matched its corresponding build. Within each source tree, the optimized engine and linked-module probes also matched the plugin's `engine_process` instruction mnemonics and floating-point operands. Different registers, branches and inlining across source trees were reviewed by data flow, not by equating total instruction counts.

- The 16 immutable routing tables use only higher-numbered sources. The only source computed with a standalone multiply in the original gather is operator 1, which is never selected. The other three candidate contributions use ascending `fmadd` operations and selects (`0x19e14`, `0x19e30`, `0x19e44`). The trial skips absent edges and uses `fmadd` at `0x19d90` in the same ascending order, starting from +0. There is no different grouping or pre-rounded gain product. This argument does not cover a future non-feed-forward table.
- The self-feedback product is bounded by one. The changed lowering of the ±3 saturation arms therefore cannot select saturation. Both builds round the square before adding 27, fuse the denominator multiply/add, divide even at zero feedback, add feedback **after** routed PM, then fuse depth with carrier-only external PM. The final depth/offset operations are at `0x19eb8` / `0x19e0c` respectively.
- Ratio and Fixed preparation, phase wrapping, Warp interpolation/PolyBLEP, Fold drive and fade, carrier mixing and downsampling showed no new rounding boundary on the contributing paths. Warp no longer calls `sinf` for a discarded result. Both builds combine the first carrier pair with `fmul.2s`/`faddp` and use the same later fused contributions. The DC recurrence uses separate product and add (`0x1a1d0`/`0x1a1d4` vs `0x1a160`/`0x1a164`), unlike the failed history rewrite.
- **The compiler risk is real.** The SDK invocation enables `-funsafe-math-optimizations`; `c++ -###` reported `-ffp-contract=fast` and `-fno-signed-zeros`. Two extra engine-only controls changed one setting at a time: `-O2` in place of `-O3`, or `-ffp-contract=off` appended to the normal flags. Each was paired with the pin compiled identically, with **zero differing bits** on the shorter schedules below. They are diagnostics, not recommended flags.
- **Across flags, even the pin is not bitwise stable.** With the same switching inputs, the original at `-O2` first differed from itself at `-O3` in DC output at frame 2, then in audio at frame 512. At `-O2` both builds used a fused filter recurrence; each of the first 2,048 mono steps matched that recurrence for the original, while `-O3` matched separate rounding. `-O2` also fused the feedback numerator's `x*x + 27`. With contraction off, the first state difference against the SDK pin was operator 1's waveform at frame 1. The `-O2` hold control first differed in audio at frame 79: `80000000` versus `00000000`, a signed-zero mismatch. Even the direct PM streams differed across settings. These are **failed cross-configuration comparisons**, not candidate mismatches under matching settings. An initial contraction-off stimulus also changed fine multipliers; the recorded driver uses explicit `std::fma` for that input alone and all three recorded input fingerprints agree per schedule. No DSP code or production flags changed.

The clamp invariant is general. Full sonic equivalence is evidenced only for the compared binaries and inputs. Re-run against the original on each actual compiler/target or after any source change affecting code generation. No Windows, MetaModule, other compiler, arbitrary environment or live Rack result is inferred.

## Reproduction

Bash on the investigation Mac, from the repository root. Use a fresh temporary directory; the uncompressed comparison files take several GB. `drive.h` is the same fixed driver header for both source trees. The loader must put the SDK include directory before `warp/src` to avoid shadowing the SDK's `<plugin.hpp>`.

```sh
set -euo pipefail
root=$PWD
ev=$root/docs/four-v2-evidence/routing/adversarial
out=$(mktemp -d)
export RACK_DIR="$root/Rack-SDK"
base=2d7c3e5792841d36a48d98c7d8377d5ccab80684
pin=e92e8540b2064f695b296af97073672923ac5394
cd "$out"
for tree in original warp candidate negative; do
  rev=$base
  if test "$tree" = original; then rev=$pin; fi
  mkdir "$tree"
  git -C "$root" archive "$rev" | tar -xf - -C "$tree"
done
git -C candidate apply --no-index "$ev/../routing-clamp.patch"
git -C negative apply --no-index "$ev/../history.patch"
cp "$ev/challenge.cpp" "$ev/clamp.cpp" .
awk '/^    enum ParamId / {print "struct IDs {"; ids=1} /^    enum LightId / {print "};"; exit} ids' \
  warp/src/FourV2/FourV2.cpp > ids.h
common=(-std=c++11 -fPIC -g -fno-omit-frame-pointer -Wall -Wextra -Wno-unused-parameter
        -MMD -Iwarp/tests/four_v2 -stdlib=libc++ -march=armv8-a+fp+simd -mmacosx-version-min=10.9)
flags=(-O3 -funsafe-math-optimizations)
sdk=(-I"$RACK_DIR/include" -I"$RACK_DIR/dep/include" -L"$RACK_DIR" -lRack)
for tree in original candidate negative; do
  c++ "${common[@]}" "${flags[@]}" -I"$tree/src" challenge.cpp -o "$tree/engine"
  if test "$tree" = negative; then continue; fi
  c++ "${common[@]}" "${flags[@]}" -I"$tree/src" -DFOUR_MODULE "${sdk[@]}" challenge.cpp -o "$tree/module"
  (cd "$tree"; make -j4; make install PLUGINS_DIR="$PWD/isolated/plugins"; mkdir unpacked
   zstd -dc isolated/plugins/*.vcvplugin | tar -xf - -C unpacked
   cmp dist/wintoid/plugin.dylib unpacked/wintoid/plugin.dylib)
done
c++ "${common[@]}" "${flags[@]}" -DIMAGE "${sdk[@]}" -Iwarp/src challenge.cpp -o image
c++ -std=c++11 -O2 -c clamp.cpp -o checker.o
c++ "${common[@]}" "${flags[@]}" -Icandidate/src -DCALLEE -c clamp.cpp -o callee.o
c++ checker.o callee.o -o check-clamp
./check-clamp
```

Continue in that shell. A mismatch or nonzero renderer exit must fail the comparison. `cmp` is the acceptance check, not just a hash comparison.

```sh
export DYLD_LIBRARY_PATH="$RACK_DIR"
compare() {
  cmp "$1.meta" "$2.meta"
  cmp "$1.audio" "$2.audio"
  if test "$3" = state; then cmp "$1.state" "$2.state"; fi
}
for tree in original candidate negative; do
  "$tree/engine" 1 8192 15485863 0 "$tree/control" > "$tree/control.meta"
done
compare original/control candidate/control state
cmp original/control.meta negative/control.meta
for ext in state audio; do
  if cmp original/control.$ext negative/control.$ext; then exit 1; else test "$?" = 1; fi
done
for tree in original candidate; do
  "$tree/engine" 2 1048576 32452843 0 "$tree/pm" > "$tree/pm.meta"
done
compare original/pm candidate/pm audio
for args in '0 8388608 49979687' '1 786432 67867967'; do
  set -- $args
  for tree in original candidate; do
    "$tree/engine" "$@" 0 "$tree/e$1" > "$tree/e$1.meta"
    export FOUR_IMAGE="$PWD/$tree/unpacked/wintoid/plugin.dylib"
    for mode in 0 1; do
      id=$mode-$1
      "$tree/module" "$@" "$mode" "$tree/m$id" > "$tree/m$id.meta"
      ./image "$@" "$mode" "$tree/p$id" > "$tree/p$id.meta"
      compare "original/m$id" "$tree/p$id" audio
    done
  done
  compare original/e$1 candidate/e$1 state
  for mode in 0 1; do compare "original/m$mode-$1" "candidate/m$mode-$1" state; done
done
for variant in sdk o2 no-contract; do
  opt=("${flags[@]}")
  case "$variant" in
    o2) opt=(-O2 -funsafe-math-optimizations) ;;
    no-contract) opt+=(-ffp-contract=off) ;;
  esac
  for tree in original candidate; do
    bin=$tree/$variant
    c++ "${common[@]}" "${opt[@]}" -I"$tree/src" challenge.cpp -o "$bin"
    "$bin" 0 262144 104395301 0 "$bin-hold" > "$bin-hold.meta"
    "$bin" 1 262144 86028121 0 "$bin-switch" > "$bin-switch.meta"
    "$bin" 2 262144 32452843 0 "$bin-pm" > "$bin-pm.meta"
  done
  for name in hold switch pm; do
    testtype=state
    if test "$name" = pm; then testtype=audio; fi
    compare "original/$variant-$name" "candidate/$variant-$name" "$testtype"
    cmp "original/sdk-$name.meta" "original/$variant-$name.meta"
  done
done
```

For the independent historical suite, use the temporary-index instructions in the [parent reproduction notes](../README.md) with `tree=candidate`. For disassembly use `otool -tvV` on each unstripped `plugin.dylib`, `engine` and `module` and locate `four_v2::engine_process`. Use `otool -s __TEXT __text` to compare the packaged and local code sections. Keep transient audio and state files out of Git.
