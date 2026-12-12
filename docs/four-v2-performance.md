# FourV2 performance investigation — feasibility checkpoint

Production tree at `ac289869824e0c81315119527ba381869f1faa23` unchanged from the sonic pin. Darwin 27.2.0 arm64, macOS 27.2.1 (26B131), Apple clang 21.0.0 (clang-2100.4.1.1), SDK changelog 2.6.6. `make -Bn plugin.dylib` showed C++11, libc++, PIC, debug symbols, `-O3 -funsafe-math-optimizations -fno-omit-frame-pointer` plus the SDK target flags below. The executable replaces plugin shared linking with normal executable linking; only the module links `-lRack`. libc++ warned about the SDK's old deployment target. No sanitizer flags. The engine recipe also works without SDK headers or library; omit `FOUR_BUILD_FLAGS` for portable standalone checks, not comparison with this Mac build.

## Probe only, not a matched baseline

Default mono, 48 kHz, fresh state, steady clock nominal tick 1 ns, 2 s warm-up, calibration, nine batches of 1,048,576 frames per launch. All 36 batches produced varying finite samples and stable within-layer digests. Values are median ns/frame and scaled MAD as a percentage of median.

| Layer | Launch 1 | Launch 2 | Median drift | Digest |
| --- | --- | --- | --- | --- |
| Engine | 281.773 (0.34%) | 282.589 (0.15%) | +0.29% | 7e014e54 |
| Rack-linked | 319.391 (0.15%) | 321.062 (0.32%) | +0.52% | 7cebb942 |

Both usable for timing; no loader failures. One module batch reached 339.570 ns/frame. Do not subtract these probes: the engine uses default parameters and oscillator units, not captured module inputs. The digest and validity checks are inside the loop.

- `xctrace`: unavailable here. Record exited 33 with MAC policy diagnostics and no matching Time Profiler; `xcrun xctrace list templates` omitted it. No trace, export or attribution verified. Cause outside this environment unknown.
- `sample`: restricted. Could not examine the running engine process during its 20 s hold. No privilege escalation attempted.
- Running Rack: no `Rack` PID visible via `pgrep -x Rack`. Attachment, FourV2 attribution and module meter unverified, not confirmed denied.

## External confirmation (1695b1c)

The same build outside the sandbox (Xcode 27.2, 27B52) produced median 278.600 ns/frame and digest `7e014e54` in all nine batches. `sample` resolved `batch(int)` and `four_v2::engine_process` with source lines. Time Profiler saved a trace despite a nonzero recording status. Both TOC and time-profile exports below succeeded inside the sandbox (exit 0); 9,999 rows, with both workload symbols resolved. Check saved traces before interpreting record status. External capture and local analysis are usable. At `4b6de28`, external `sample` (5 s) and Time Profiler (10 s, exit 0) both resolved `FourV2::process` and `four_v2::engine_process` in Rack 2 Pro. The exported table contains 1,042 process-wide rows, not a module CPU reading. Rack attachment and attribution are usable externally. The module meter and representative patch measurements remain for Rack validation.

## Manual feasibility check

Use the revision introducing this document, from the repository root. No elevated privileges or sandbox changes. In a normal terminal:

```sh
cd /Users/simon/Code/wintoid-vcv
out=$(mktemp -d)
echo "$out"
export RACK_DIR="$PWD/Rack-SDK" DYLD_LIBRARY_PATH="$PWD/Rack-SDK"
export FOUR_BUILD_FLAGS='-stdlib=libc++ -march=armv8-a+fp+simd -mmacosx-version-min=10.9'
(git rev-parse HEAD; sw_vers; c++ --version; xcodebuild -version) > "$out/environment.txt"
python3 tests/four_v2/build.py bench engine "$out/engine"
# Optional timing reproduction: also build module with the same command replacing engine twice.
"$out/engine" --probe
"$out/engine" --hold 20 & pid=$!
sample "$pid" 5 -file "$out/probe.txt"
wait "$pid"
xcrun xctrace list templates > "$out/templates.txt"
xcrun xctrace record --template 'Time Profiler' --time-limit 10s --output "$out/probe.trace" --launch -- "$out/engine" --hold 20
xcrun xctrace export --input "$out/probe.trace" --toc > "$out/toc.xml"
```

Only if the TOC lists `time-profile` in run 1, try:

```sh
xcrun xctrace export --input "$out/probe.trace" --xpath '/trace-toc/run[@number="1"]/data/table[@schema="time-profile"]' > "$out/profile.xml"
```

For an authorised Rack session with FourV2 audible, confirm exactly one expected Rack PID before attachment:

```sh
pgrep -x Rack
# Replace 12345 with that confirmed PID.
rack_pid=12345
sample "$rack_pid" 5 -file "$out/rack.txt"
xcrun xctrace record --template 'Time Profiler' --attach "$rack_pid" --time-limit 10s --output "$out/rack.trace"
xcrun xctrace export --input "$out/rack.trace" --toc > "$out/rack-toc.xml"
```

Return environment, errors, available templates, relevant TOC tables, sample counts and symbolised benchmark/Rack stack excerpts (batch, engine_process, FourV2::process or inlined DSP). Note whether the Rack module CPU meter is available. Keep raw traces and unrelated process data local. If blocked, report the error and skip dependent exports. Verify external evidence before relying on it. External captures are required for subsequent profiling.
