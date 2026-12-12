# Reproducing the FourV2 routing trial

See the [decision and measurements](../../four-v2-routing.md). The patches are alternatives against the **Warp-only** tree `2d7c3e5792841d36a48d98c7d8377d5ccab80684`, not a stack to apply to production. `routing-clamp.patch` is the same change as `routing.patch` plus `clamp.patch`. `history.patch`, `direct.patch` and `once.patch` failed the bitwise gate and are **not** timing inputs.

To audit the recorded data without building, run `python3 -B docs/four-v2-evidence/routing/stats.py` from the repository root. It checks coverage, round and order balance, digests and frame counts, and recomputes the packaged table and independent comparisons. In each CSV the order of rows within a round is execution order. Use the raw `ns` divided by `frames`, not `control_ns` or the best run. The two independent comparison groups in the output are linked module then standalone engine; the four columns in each are routing, history and both versus Warp, then both versus routing. [SHA-256 fingerprints](artifacts.json) identify the measured sources, probe outputs and seven unpacked plugins.

## Matched builds

Run the following blocks in a single Bash shell on the investigation Mac, starting at the repository root. Use a fresh empty directory. The target flags below match the local SDK defaults, not a recommendation for other hosts. Keep exports and their generated files outside the checkout. Do not use an optimised Python interpreter that disables assertions.

```sh
set -eu
root=$PWD
ev=$root/docs/four-v2-evidence/routing
out=$(mktemp -d)
pin=e92e8540b2064f695b296af97073672923ac5394
base=2d7c3e5792841d36a48d98c7d8377d5ccab80684
export RACK_DIR="$root/Rack-SDK"
export FOUR_BUILD_FLAGS='-stdlib=libc++ -march=armv8-a+fp+simd -mmacosx-version-min=10.9'
cd "$out"
for tree in original warp routing fixed clamp routing-clamp fixed-clamp; do
  rev=$base
  if test "$tree" = original; then rev=$pin; fi
  mkdir "$tree"
  git -C "$root" archive "$rev" | tar -xf - -C "$tree"
  case "$tree" in
    original|warp) ;;
    fixed-clamp) git -C "$tree" apply --no-index "$ev/fixed.patch" "$ev/clamp.patch" ;;
    *) git -C "$tree" apply --no-index "$ev/$tree.patch" ;;
  esac
  (
    cd "$tree"
    make -j4
    make install PLUGINS_DIR="$PWD/isolated/plugins"
    mkdir unpacked
    zstd -dc isolated/plugins/*.vcvplugin | tar -xf - -C unpacked
    cmp dist/wintoid/plugin.dylib unpacked/wintoid/plugin.dylib
    shasum -a 256 unpacked/wintoid/plugin.dylib
  )
done
export PYTHONPATH="$out/warp/tests/four_v2"
cp "$ev/probe.cpp" .
bash "$ev/probe.sh" original warp routing fixed clamp routing-clamp fixed-clamp
```

For a clean comparison with the pin, use a temporary index and the real Git object database for each exported candidate. No checkout, branch or modification of the repository index is required. Repeat with `tree=warp`, `routing`, `fixed`, `clamp` or `fixed-clamp` to check the controls. The first two Python test commands exercise the checkers and workload definitions.

```sh
(
  tree=routing-clamp
  unset PYTHONPATH
  export GIT_DIR="$(git -C "$root" rev-parse --absolute-git-dir)"
  export GIT_INDEX_FILE="$out/$tree.index" GIT_WORK_TREE="$out/$tree"
  cd "$tree"
  git read-tree "$base"
  python3 -B tests/four_v2/test_sonic.py
  python3 -B tests/four_v2/test_feedback.py
  python3 -B tests/four_v2/sonic.py both --out "$out/$tree-sonic"
  make -C tests run
  make -C tests -B rack-run RACK_DIR="$RACK_DIR"
)
```

The [frozen](../sonic.json) and [transition](../feedback/sonic.json) records are unchanged. `probe.cpp` writes 65,536 float32 PM values, then 32,768 rows of 11 float32 values (output, four phase/history pairs, DC input and DC output). The complete reference SHA-256 is `a767b3d5effa9c4ffd52f5deefd8862ef8b7766de32794341d5043efc056e559`. To reproduce a rejected history experiment, make a separate export of `$base` named `history`, apply `history.patch` there and run `bash "$ev/probe.sh" history` from `$out` after the reference run. Expect exit status 1, not a timing result. Likewise for `direct` and `once`.

## Timing

Continue from `$out` in the same shell. The [package loader patch](../feedback/package-driver.patch) applies to a copy of the measured driver. Use one SDK-linked executable for every plugin. The driver SHA-256 after patching is `bba20abf6a73f3e0704ea0f0838be861f39ffc2325e356f03357e427336150ae`; `ids.h` is `0b88b0cda93c8e6374fde66c8f5c1a2011adb9445db718e7a34a529e1d42e223`.

```sh
cp warp/tests/four_v2/bench.cpp dylib.cpp
patch -p1 < "$ev/../feedback/package-driver.patch"
awk '/^    enum ParamId / {print "struct IDs {"; ids=1} /^    enum LightId / {print "};"; exit} ids' \
  warp/src/FourV2/FourV2.cpp > ids.h
c++ -std=c++11 -fPIC -g -O3 -funsafe-math-optimizations -fno-omit-frame-pointer \
  -Wall -Wextra -Wno-unused-parameter -stdlib=libc++ -march=armv8-a+fp+simd \
  -mmacosx-version-min=10.9 -DFOUR_MODULE \
  -I"$RACK_DIR/include" -I"$RACK_DIR/dep/include" -I"$out/warp/src" -L"$RACK_DIR" -lRack dylib.cpp -o dylib
python3 -B "$ev/trials.py" prepare
cmp checks.json "$ev/checks.json"
python3 -B "$ev/trials.py" package
python3 -B "$ev/repeat.py"
python3 -B "$ev/topology.py"
```

`prepare` builds capture, module and replay executables for all seven trees, checks the effective inputs and every output sample for each layer, then writes `checks.json`. Run timing phases **sequentially**; allow tens of minutes. `package.csv` covers all seven trees. `repeat.csv` covers the two independent changes and their combination against Warp in linked modules and replays. `topology.csv` is a separate paired replay diagnostic, not a Rack measurement. Do not pool their timings. Hashes of native input records are specific to this ABI. Paths, signatures and binary hashes may change on rebuild.
