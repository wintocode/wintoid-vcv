# Retained FourV2: measurement record

See the [findings and ranking](README.md). This is a measurement of the retained implementation, not another candidate comparison. No production instrumentation, compiler tuning, alternative DSP, cached values or skipped synthesis. All scratch programs, generated buffers and sampling ran outside the checkout. No Rack desktop launch.

## Identity

- Retained `3e17fe63dda820be832b36f630a4fa45a4f46e51` (DSP through `7ffcf22`); immutable original `e92e8540b2064f695b296af97073672923ac5394`. Only `src/FourV2/{dsp,engine}.h` differ under `src`. Reused the [previously verified packages](../rack/README.md), unpacked afresh; checked the original source, manifest and Makefile against Git and both executable text sections against the corresponding unstripped binaries. In each process the driver loads one 2.3.3 library and retrieves `FourV2` under the `wintoid` slug. No loader or sampling hooks in the timed libraries.
- Apple M5 Pro on AC, macOS arm64 27.2.1 (26B131), Apple clang 21.0.0 (clang-2100.4.1.1), Rack SDK 2.6.6, system libm via libSystem, libc++. One calling thread, steady clock, 48 kHz, binary32. Ordinary scheduler, no affinity or background-load control. Use the actual SDK build flags below, not new target flags on another platform.

| Item | SHA-256 |
|---|---|
| Retained `plugin.dylib` | `0b4a9d3f88a40c561da3bd7bca36a845c80a4f86647a93dbb3b35407e4c398f0` |
| Original `plugin.dylib` | `7f2836b149b204025b5c7dc7ff79456b50f3abbce966994e5637c534fddd3075` |
| SDK `libRack.dylib` | `55dd40f7dff09a6ed7b93374b150f33931034d3754c128da7b209ea37b6aaf1c` |
| `src/FourV2/engine.h` | `15582c0aec307a1dc84f17b55618bbc8083482e66c0fca7464657d4761f5b1f0` |
| `src/FourV2/dsp.h` | `797c6c33bb92d855b265fb50660bd4060ef8f5a24efcff513bd7a13c206da11c` |
| Stock package driver | `bba20abf6a73f3e0704ea0f0838be861f39ffc2325e356f03357e427336150ae` |
| Diagnostic capture source | `b5968b527f71cccc8a6be4a5e228f0f3ce83d55e8df6dbc4daf79586ea676ae8` |
| Diagnostic package driver | `3ab3f276d53ab0cbf42002f24248b30f977a3ea179fcd074bccc9983198535d1` |

## Reproduce a row

From the repository root on the measurement Mac, in Bash. Use a new temporary directory. The [stimulus patch](stimulus.patch) applies **only** to a copy of `tests/four_v2/bench.cpp`; the [package loader](../feedback/package-driver.patch) then replaces direct linkage with the registered model. `capture` is a separate untimed executable. Always set all three workload environment variables from [matches.csv](matches.csv) for the diagnostic programs. The stock profiling driver does not need them.

```sh
set -eu
root=$PWD
ev=$root/docs/four-v2-evidence/retained-review
out=$(mktemp -d)
export RACK_DIR="$root/Rack-SDK"
export FOUR_BUILD_FLAGS='-stdlib=libc++ -march=armv8-a+fp+simd -mmacosx-version-min=10.9'
cd "$out"
for tree in original retained; do
  rev=3e17fe63dda820be832b36f630a4fa45a4f46e51
  if test "$tree" = original; then rev=e92e8540b2064f695b296af97073672923ac5394; fi
  mkdir "$tree"
  git -C "$root" archive "$rev" | tar -xf - -C "$tree"
  (
    cd "$tree"
    make
    make install PLUGINS_DIR="$PWD/isolated/plugins"
    mkdir unpacked
    zstd -dc isolated/plugins/*.vcvplugin | tar -xf - -C unpacked
    cmp dist/wintoid/plugin.dylib unpacked/wintoid/plugin.dylib
  )
done
awk '/^    enum ParamId / {print "struct IDs {"; ids=1} /^    enum LightId / {print "};"; exit} ids' \
  retained/src/FourV2/FourV2.cpp > ids.h
cp retained/tests/four_v2/bench.cpp dylib.cpp
patch -p1 dylib.cpp < "$ev/../feedback/package-driver.patch"
cp retained/tests/four_v2/bench.cpp bench.cpp
patch -p1 bench.cpp < "$ev/stimulus.patch"
cp bench.cpp altered.cpp
patch -p1 altered.cpp < "$ev/../feedback/package-driver.patch"
shasum -a 256 dylib.cpp bench.cpp altered.cpp
flags=(-std=c++11 -fPIC -g -O3 -funsafe-math-optimizations -fno-omit-frame-pointer
  -Wall -Wextra -Wno-unused-parameter $FOUR_BUILD_FLAGS -DFOUR_MODULE
  -I"$RACK_DIR/include" -I"$RACK_DIR/dep/include" -I"$out/retained/src" -L"$RACK_DIR" -lRack)
c++ "${flags[@]}" dylib.cpp -o stock
c++ "${flags[@]}" altered.cpp -o host
c++ "${flags[@]}" -DFOUR_CAPTURE bench.cpp -o capture
python3 -B retained/tests/four_v2/build.py bench engine "$out/engine"
export DYLD_LIBRARY_PATH="$RACK_DIR"
export ALGO=1 CONTROL=std PITCH=static
args=(--case S0 --voices 16 --rate 48000)
frames=65536
./capture "${args[@]}" --capture
for tree in original retained; do
  export FOUR_IMAGE="$out/$tree/unpacked/wintoid/plugin.dylib"
  ./host "${args[@]}" --render "$frames" > "$tree.f32"
done
cmp original.f32 retained.f32
shasum -a 256 inputs.bin retained.f32
./host "${args[@]}" --time "$frames"
# Only the static-pitch replay subset uses this unmodified engine driver.
./engine "${args[@]}" --render "$frames" > replay.f32
cmp retained.f32 replay.f32
./engine "${args[@]}" --time "$frames"
```

The example above was replayed from clean exports. Both plugin text sections, the two drivers, capture and engine text matched the measured builds. The input and voltage SHA-256 values matched the S0/16 record and both timed digests were `4f59d232`. Full binary hashes may change when rebuilding. The input hash identifies the captured native 148-byte `ReplayInput` sequence on this ABI. Output hashes identify untrimmed frame-major, lane-minor module **volts**, including startup. At each width the two 16-algorithm sweeps changed only the first four bytes (algorithm index) in each record of their respective S0/S4 controls. The 28 overlaps with the [previous study](../routing/checks.json), including S0 algorithms 7 and 10 as SP and SF, matched historical input and audio hashes and timed digests. All package pairs were compared byte for byte, with shape, finite and activity checks; only the retained build was timed here. For replays use the same input strides, periods and 5 V scale as `bench.cpp`, not the package timing binary.

- [Package](timings.csv): 204 rows per round. Run the jobs in recorded sequence; shuffle, reverse, repeat four times (Python `random.Random(701023)` on the evolving matches order). Warmed with the full render comparisons, then ten untimed batches (zero-based rows 0, 3, 26, 63, 64, 67, 95, 130, 142, 156). Each timed batch is a fresh process with fresh state and 1,048,576 lane samples. `ns` includes the feeder and digest, not construction, waveform generation for CV, loading, file I/O or setup. `control_ns` is a separate feeder/read/digest control, not subtracted. No timers from the profiling experiment.
- [Engine replay](replay.csv): separate run, same batch size, zero-based algorithm in the captured stream. Both widths 1 and 16 for all algorithms with S0/S4 plus S1, SM, SA, SL, P3 and P3L. Validate each full replay against the corresponding package audio SHA-256 and digest before timing. Same shuffle/reversal scheme, seed 2087. These are independent processes and compiler contexts. The replay and offline timing session was later than the package run on the same machine; do not subtract layers or attribute differences between sessions to the adapter.
- For both, verify the digest from raw float words using initial 0 and unsigned 32-bit `(digest ^ bits) * 16777619` each sample. Report the median of `ns / frames`, not the fastest run or a ratio of unmatched layers. Divide by `voices` for ns/lane; multiply ns/frame by 0.048 for ms/audio second. Dispersion is `100 × 1.4826 × median(abs(x − median(x))) / median(x)`. Ranges and individual outliers remain in the raw records.

To recompute the per-algorithm medians directly from the records, use this in the same shell. `std,static` identifies the main algorithm sweeps, not the additional Fold or per-frame pitch controls.

```sh
python3 -B - "$ev" <<'PY'
import csv, statistics, sys
from pathlib import Path
for name, widths in [('timings', (1, 4, 8, 16)), ('replay', (1, 16))]:
    with (Path(sys.argv[1]) / (name + '.csv')).open() as f:
        rows = list(csv.DictReader(f))
    def cost(case, algorithm, voices):
        group = [r for r in rows if r['case'] == case and r['control'] == 'std'
                 and r['pitch'] == 'static' and int(r['algorithm']) == algorithm
                 and int(r['voices']) == voices]
        assert sorted(int(r['round']) for r in group) == list(range(1, 9))
        assert len({r['digest'] for r in group}) == 1
        return round(statistics.median(int(r['ns']) / int(r['frames']) for r in group))
    for algorithm in range(1, 17):
        print(name, algorithm, *(cost(c, algorithm, v) for c in ('S0', 'S4') for v in widths))
PY
```

## Sampling method and limitations

`sample` on the confirmed running 16-voice S0 package host exited 255: “cannot examine process ... for unknown reasons, even though it appears to exist”. `xcrun xctrace list templates` returned successfully but omitted Time Profiler. No privileged access, policy changes, Rack attachment or fresh Instruments export. Do **not** substitute a historical profile of the original.

[Fresh PC counts](profile.csv) are a different, weaker measurement. A disposable single-process diagnostic host used the stock loader and `--hold 5` (65,536-frame batches) with one native interval timer at a time. A `SA_SIGINFO` signal handler recorded the interrupted PC from the context in preallocated lock-free atomic storage; no stack walk, symbol resolution or logging in the handler. Stop the timer, count PCs and use `dladdr` to identify image, offset and symbol. The plugin was unchanged. Wall timer (`real`, SIGALRM) periods 619 and 1,583 µs bracketed the CPU timer (`prof`, SIGPROF) at 997 µs. Six additional four-second S0 calibrations crossed both timers with all three periods. Periods are requests, not the delivery rate. Includes host setup/teardown and driver samples. No attempt to infer caller-inclusive samples, cycles or savings. Platform-specific sampling code and raw addresses are not plugin dependencies.

Exclusive buckets use **image-relative hex offsets**, lower bound inclusive, upper exclusive. `adapter` is `16d2c:184f0`; engine is `19514:1a238`. `sinf`, `exp2f`, `expf` are library leaf symbols, not their stubs. Other images, setup and unclassified plugin PCs outside those functions are `other`. Remaining engine PCs are `other_engine`. The compiler interleaves work; treat these as regions, not exact source-line attribution.

| Region | PC ranges in the measured retained binary |
|---|---|
| pitch preparation | `195b0:195fc 1964c:19664 196a8:19770 19974:19a6c 1a1f0:1a234` |
| 16 operator unit checks | `195fc:1964c 19778:197c8 19870:198c0 19924:19974` |
| entry phase wrap | `197e0:1981c 198d8:19914` |
| history, phase advance, route | `19c50:19c98`, `19d34:19d5c`, `19d5c:19d98` |
| feedback, PM, modulated wrap | `19d98:19de8`, `19de8:19e20`, `19e20:19e58` |
| Warp including sine call sites | `19e58:19f2c 19f3c:1a030 1a040:1a07c` |
| active Fold only | `19ca4:19cf8 1a088:1a0fc` |
| carrier mix, signal/history tail | `19bd4:19c3c`, `19cf8:19d34` |

Verify addresses rather than carrying offsets to a new build. Used `nm -n -C`, `xcrun llvm-objdump --disassemble --no-show-raw-insn --demangle` and `atos` with matching dSYM. The measured image UUID was `AD8B5F53-F1D3-39CD-A4D5-803173902D4E`. Recompile **only** the normal `FourV2.cpp` object in scratch using its `make -Bn plugin.dylib` command with `-Rpass='(slp-vectorizer|loop-vectorize|loop-unroll)' -Rpass-missed='(slp-vectorizer|loop-vectorize)' -Rpass-analysis='(slp-vectorizer|loop-vectorize)'`. Compare `otool -s __TEXT __text` after the first two header lines: identical to the retained object here. These remarks do not time the reported transformations.

For external corroboration where ordinary profiling is available, continue in the reproduction shell with the retained `FOUR_IMAGE`. This is optional **benchmark** profiling, not a Rack launch:

```sh
./stock --case S0 --voices 16 --rate 48000 --hold 20 & pid=$!
sleep 1
sample "$pid" 15 -file "$out/S0-16.txt"
wait "$pid"
xcrun xctrace list templates
# Only if Time Profiler is available:
xcrun xctrace record --template 'Time Profiler' --time-limit 15s --output "$out/S0-16.trace" \
  --launch -- "$out/stock" --case S0 --voices 16 --rate 48000 --hold 20
xcrun xctrace export --input "$out/S0-16.trace" --toc > "$out/toc.xml"
```

Confirm the workload and plugin symbols, UUID and nonempty time-profile table before interpreting an export. Compare S0 mono, SP, S4 and P3/P3L separately. Record environment, sample totals, symbolised workload-only frames and limitations. The [desktop Rack verification](../rack/README.md#outstanding-desktop-check) remains a separate requirement.

## Pitch and validation diagnostics

[Adjacent observations](adjacent.csv) compare successive records for **the same lane**, including the last-to-first edge of the repeated input period. These are steady-state opportunities, not hits in a running cache. The 30 pitch controls use 8,192 frames each; SA, SL, SX, P3 and P3L use their normal 256 frames each. Compare the bit representations of `baseFreq`, four `opCoarse`, four `opFine` and four `opFreqMode` values. Time is fixed here. Verify common controls are invariant and count changed base words independently. Separately evaluate the stock `engine_frequency` then `engine_phase_increment` for both observations, counting equal four-result tuples and individual equal operators. As a check on compiler context, start an unmodified standalone engine at zero for **each** input record and verify that each final phase bit pattern equals the increment added to itself. The test pitches give increments in [0, 0.5), so no wrap occurs in this one-frame cross-check. It is not a stateful render or a substitute for comparing the full audio.

[Offline scan timings](scans.csv) deliberately do not implement reuse. With the same flags and `engine.h`, traverse the *read-only* captured S0, SM and all-Fixed S4 streams for held and gliding 16-voice cases. Separately cycle over the first 128 records (18.5 KiB) or all 131,072 (18.5 MiB). Each fresh process loads input before timing and performs **one** of the following scans, summing unsigned 32-bit words modulo 2³² to keep work observable. No DSP state, cached results, key construction, conditional synthesis or stores to the inputs. One discarded warm-up per combination, then eight shuffled/reversed rounds, seed 25767.

1. `read`: add only the `baseFreq` word.
2. `compare`: add 1 for equality, 0 otherwise. Compare the base word first, then the three arrays separately by bytes, short-circuit on inequality. On this compiler a changed base exits after two loads and a compare/branch; equal inputs also visit three pairs of 16-byte regions. No comparison of padding or unused modulation data.
3. `frequency`: for each of the four operators add the bits of `engine_phase_increment(engine_frequency(p, op, p.baseFreq), dt * 0.5f)`; actual inputs have finite positive bases. The isolated loop unrolled; rate work moved outside the scan. This is not the full engine's instruction schedule.
4. `units`: add the result bits of `engine_unit` on Output, Feedback, Warp and Fold in operator order, each with its existing fallback. Integer checksumming permits grouping independent operations. It does not test vectorising the real floating-point synthesis reduction.

Use the runtime sample period `1.f / 48000.f` and unsigned record indices `i & (size-1)` and `(i-16) & (size-1)`. Divide each `ns` by `count` (4,194,304 lane visits in the first run) and take the median. Seven of 48 initial scan groups exceeded 3% relative scaled MAD, all reads or comparisons on the larger stream. [Longer repeat](longer.csv): all 48 groups, eight new rounds (seed 4778 on the first round's order), counts 2²⁸, 2²⁷, 2²⁴, 2²⁶ respectively. Check the new sums against the scaled first-run sums modulo 2³². Keep both datasets separate. These are isolated throughput probes, **not** a cache overhead measurement in situ. The read scan has a different instruction schedule too. Do not subtract the scans from package or engine timings.
