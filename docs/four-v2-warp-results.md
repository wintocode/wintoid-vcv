# FourV2: skip unused sine above the first Warp segment

**Status: accepted and retained.** Automated checks, timings and Rack meter comparison complete; listening evaluation deferred. Only `wave_warp_blep` changed. Production `9f34756` → `e252ef0` moves the existing sine evaluation inside the first interpolation branch. No change to sine itself, the zero path, either comparison, interpolation, folding, oversampling, operator advancement or feedback. No other optimisation.

## Matched measurements

Apple M5 Pro, macOS arm64, Apple clang 21, Rack SDK 2.6.6, 48 kHz. Medians in ns per host frame, including all lanes. Positive percentages mean less time, calculated from unrounded medians. **Not Rack meter readings.** Engine replay costs differ from module costs; compare before/after within each column.

| Case | Module mono | Module 16 | Engine mono | Engine 16 |
|---|---:|---:|---:|---:|
| P1 default sine | 322→321 (+0.3%) | 4951→4944 (+0.1%) | 283→282 | 3919→3919 |
| W0 Warp 0 | 397→397 (−0.1%) | 6104→6116 (−0.2%) | 363→362 | 5580→5553 |
| W1 Warp 0.25 | 408→409 (−0.1%) | 6285→6304 (−0.3%) | 374→374 | 5780→5760 |
| W4 Warp 1/3 | 409→411 (−0.4%) | 6290→6307 (−0.3%) | 375→375 | 5789→5789 |
| W2 Warp 0.5 | 368→348 (+5.5%) | 5722→5376 (+6.1%) | 333→309 | 5157→4522 |
| W5 Warp 2/3 | 381→347 (+8.8%) | 5886→5380 (+8.6%) | 348→310 | 5390→4569 |
| W3 Warp 0.9 | 385→373 (+3.1%) | 6011→5775 (+3.9%) | 348→335 | 5370→4933 |
| W6 Warp 1 | 387→372 (+3.8%) | 5997→5765 (+3.9%) | 346→334 | 5318→4904 |
| WA audio-rate Warp | 421→393 (+6.6%) | 6582→6093 (+7.4%) | 378→347 | 5933→5266 |
| P2 static complex | 395→373 (+5.7%) | 6067→5763 (+5.0%) | 361→338 | 5588→5202 |
| P3 heavy Additive | 420→393 (+6.4%) | 6643→6174 (+7.1%) | 367→339 | 5745→5175 |
| P3L heavy Legacy | 415→378 (+9.0%) | 6477→5880 (+9.2%) | 357→317 | 5571→4728 |

P1–P3L use the [investigation workloads](four-v2-performance.md). W0–W6 set all four P2 Warps to the listed value. WA uses P2 with Warp 0.5 and only the four Warp CVs connected, unity attenuation and phase-offset 5 V peak sines (187.5, 375 or 562.5 Hz). The driver feeds the same 18 input buffers as P3 but inactive ports remain disconnected. Different effective Warp trajectories explain why mode results need not coincide.

[Raw paired rows](four-v2-evidence/warp-paired.csv): 12 cases × two widths × two layers × two builds × nine rounds. One warm-up batch per build/case/layer; deterministic shuffled case order and alternating build order, fresh processes, 1,048,576 mono or 65,536 poly frames. No overhead subtraction. Scaled MAD under 0.7% throughout. All affected module workloads improved in at least eight of nine pairs, including all nine for both heavy patches. At or below 1/3 the largest module median slowdown was 0.44% (mono exact 1/3; slower in eight pairs). Small costs there cannot be excluded; no substantial default-sine regression observed. Results are specific to this compiler and machine, not predictions for Windows.

```sh
export RACK_DIR="$PWD/Rack-SDK"
export FOUR_BUILD_FLAGS='-stdlib=libc++ -march=armv8-a+fp+simd -mmacosx-version-min=10.9'
out=$(mktemp -d)
python3 -B tests/four_v2/warp_compare.py --before 9f347569d04ff0c328b7c6aa34458b1fb67de38d --out "$out/pairs"
python3 -B tests/four_v2/sonic.py both --out "$out/sonic"
```

The timing comparator also checks captured inputs and every rendered sample across both layers (engine scaled to volts) and builds before timing. All 48 comparisons and timed digests agreed. Separately, **54/54** [sonic checks](four-v2-sonic.md) matched the immutable `e92e8540b2064f695b296af97073672923ac5394` and stored fingerprints. Portable sanitizer and Rack-linked tests passed. The DSP test covers ten Warp values at 257 phases, including both adjacent floats at 1/3 and 2/3. A temporary mutation excluding equality at 2/3 failed that test.

## Compiled evidence and Rack handoff

`otool -tvV` on the paired module executables shows the original `four_v2::engine_process` calling `_sinf` before its Warp comparisons. In the candidate `plugin.dylib` the zero test branches at `0x19f0c` to the call block at `0x19fc0`; the comparison with float `0x3eaaaaab` branches on less-than-or-equal at `0x19f20` to `0x19fe8`. Above 1/3, execution continues to the 2/3 test and bypasses both `_sinf` sites (`0x19fd0`, `0x19ff8`). No sine approximation or change in boundary ownership.

`make install` staged the existing-version package in an isolated development profile. Packaged plugin SHA-256 `e5f1405b1181911b83c220731f55f1870f5f2e04aaf3611f37c281992da89ff1`. The normal-profile installation matched that hash and passed the whitelist check. The first post-change 48 kHz, one-thread Rack session showed 23.5–23.8% default, 28.7–29.1% heavy Additive and 28.4–28.9% heavy Legacy at 16 voices. The default baseline changed between sessions, so these ranges do not isolate the optimisation. The [final simultaneous comparison](four-v2-performance.md#final-simultaneous-rack-comparison) removed that session difference. Listening to slow and audio-rate sweeps across the morph boundaries with feedback remains deferred; the numerical checks are not a listening result.
