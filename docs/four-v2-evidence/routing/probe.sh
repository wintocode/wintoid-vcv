#!/bin/bash
set -eu
for tree in "$@"; do
    c++ -std=c++11 -fPIC -g -O3 -funsafe-math-optimizations -fno-omit-frame-pointer -Wall -Wextra -Wno-unused-parameter -I"$tree/src" $FOUR_BUILD_FLAGS probe.cpp -o "$tree/probe" > "$tree/probe.log" 2>&1 || { tail -30 "$tree/probe.log"; exit 1; }
    "$tree/probe" > "$tree/probe.bin"
    python3 -B - "$tree" <<'PY'
from pathlib import Path
from sonic import compare
import struct,sys,hashlib
original,data=[Path(p,'probe.bin').read_bytes() for p in ('original',sys.argv[1])]
split=65536*4
assert struct.unpack_from('<f', original,9*1024*4*4)[0]==2**-26
print(sys.argv[1],hashlib.sha256(data).hexdigest())
bad=False
for block,a,b,n,w in [('PM',original[:split],data[:split],16384,4),('history',original[split:],data[split:],32768,11)]:
    r=compare(a,b,n,w);print(block,r);bad |= bool(r['different'])
sys.exit(int(bad))
PY
done
