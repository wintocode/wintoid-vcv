"""One-off comparison. Run from the export directory with tests/four_v2 on PYTHONPATH."""
import csv
import hashlib
import json
import os
from pathlib import Path
import random
import sys

import build
from measure import SINE_GRID, run, timed
from sonic import compare

root = Path.cwd()
names = 'original warp routing fixed clamp routing-clamp fixed-clamp'.split()
grid = [(c, (1,16)) for c in ('P1','P2','P3','P3L')] + SINE_GRID
cases = [(c,v) for c,widths in grid for v in widths]
os.environ['DYLD_LIBRARY_PATH'] = os.environ['RACK_DIR']


def job(layer, name, case, voices):
    tree = root/name
    path = tree/f'{case}-{voices}'
    if layer == 'package':
        os.environ['FOUR_IMAGE'] = str(tree/'unpacked/wintoid/plugin.dylib')
        binary = root/'dylib'
    else:
        binary = tree/layer
    cmd = [binary,'--case',case,'--voices',str(voices),'--rate','48000']
    meta = dict(case=case,voices=voices,layer=layer,build=name)
    return path, cmd, meta


def sha(data):
    return hashlib.sha256(data).hexdigest()


def prepare():
    # All three layers use the same frame/voice sequence. Check before timing.
    for name in names:
        for layer in ('capture','module','engine'):
            build.build(build.HERE/'bench.cpp',root/name,layer,root/name/layer)
        if b'capture_engine_process' in run(['nm',root/name/'module'],root):
            raise RuntimeError('capture hook in timed code')
    checks = []
    for case,v in cases:
        frames = 1048576//v
        stream = audio = None
        for name in names:
            path,cmd,_ = job('capture',name,case,v)
            path.mkdir(exist_ok=True)
            run(cmd+['--capture'],path)
            data = (path/'inputs.bin').read_bytes()
            if stream is None:
                stream = data
            if not stream or data != stream:
                raise RuntimeError((case,v,name,'capture'))
            for layer in ('module','package','engine'):
                path,cmd,_ = job(layer,name,case,v)
                data = run(cmd+['--render',str(frames)],path)
                if audio is None:
                    audio = data
                    compare(audio,audio,frames,v)  # shape and finiteness
                if data != audio:
                    raise RuntimeError((case,v,name,layer,compare(audio,data,frames,v)))
        checks.append(dict(case=case,voices=v,frames=frames,inputs=sha(stream),audio=sha(audio)))
        print(case,v,'matched',flush=True)
    Path('checks.json').write_text(json.dumps(checks,indent=2)+'\n')


def measure(layer):
    # Seven cyclic shifts and their reversals balance position and immediate predecessor.
    offsets = [0,1,-1,2,-2,3,-3]
    shifts = [[names[(i+j)%7] for j in offsets] for i in range(7)]
    orders = shifts + [order[::-1] for order in shifts]
    rng = random.Random(dict(package=8103,engine=4829,module=3711)[layer])
    rng.shuffle(orders)
    with (build.ROOT/'docs/four-v2-evidence/feedback/paired.csv').open() as f:
        expected = {(r['case'],int(r['voices'])):r['digest'] for r in csv.DictReader(f)}
    assert set(expected)==set(cases)=={(c['case'],c['voices']) for c in json.loads(Path('checks.json').read_text())}
    jobs = list(cases)
    with Path(layer+'.csv').open('x') as f:
        writer = None
        for rep,order in enumerate([names]+orders,-1):
            rng.shuffle(jobs)
            for case,v in jobs:
                for name in order:
                    path,cmd,meta = job(layer,name,case,v)
                    row = timed((path,cmd+['--time'],meta),1048576//v)
                    if row['digest']!=expected[case,v]:
                        raise RuntimeError(row)
                    if rep==-1:
                        continue
                    row['round'] = rep
                    if not writer:
                        writer = csv.DictWriter(f,fieldnames=list(row),lineterminator='\n')
                        writer.writeheader()
                    writer.writerow(row)
            f.flush()
            print(layer,'warm-up' if rep<0 else rep+1,flush=True)


if __name__ == '__main__':
    for part in sys.argv[1:]:
        if part == 'prepare':
            prepare()
        else:
            measure(part)
