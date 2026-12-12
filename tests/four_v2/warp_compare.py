"""Compare two FourV2 source trees with identical, alternating Warp workloads."""
import argparse
import csv
import os
import random
import sys
from pathlib import Path
from statistics import median

import build
from measure import run, timed
from sonic import compare

CASES = 'P1 W0 W1 W4 W2 W5 W3 W6 WA P2 P3 P3L'.split()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--before', required=True, help='full Git commit of baseline')
    parser.add_argument('--baseline-only', action='store_true')
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    sdk = Path(os.environ.get('RACK_DIR', build.ROOT/'Rack-SDK')).resolve()
    os.environ['DYLD_LIBRARY_PATH' if sys.platform=='darwin' else 'LD_LIBRARY_PATH'] = str(sdk)
    roots = {'before': build.extract(args.before, out/'source')}
    if not args.baseline_only:
        roots['after'] = build.ROOT
    for name, root in roots.items():
        for layer in ('capture', 'engine', 'module'):
            build.build(build.HERE/'bench.cpp', root, layer, out/name/layer)
    jobs = []
    for case in CASES:
        for voices in (1,16):
            base = ['--case',case,'--voices',str(voices),'--rate','48000']
            key = f'{case}-{voices}'
            frames = 1048576//voices
            streams = []
            for name in roots:
                cwd = out/name/key
                cwd.mkdir()
                run([cwd.parent/'capture',*base,'--capture'], cwd)
                streams.append((cwd/'inputs.bin').read_bytes())
            if streams[0] != streams[-1]:
                raise RuntimeError(key+': different input streams')
            reference = None
            for layer in ('engine','module'):
                pair = []
                for name in roots:
                    cwd = out/name/key
                    cmd = [cwd.parent/layer,*base]
                    data = run(cmd+['--render',str(frames)], cwd)
                    if reference is None:
                        reference = data
                    result = compare(reference,data,frames,voices)
                    if result['different']:
                        raise RuntimeError(f'{key} {layer} {name}: {result}')
                    pair.append((cwd,cmd+['--time'],dict(case=case,voices=voices,layer=layer,build=name)))
                jobs.append((frames,pair))
    print('Full-length bitwise replay checks passed', flush=True)
    rng = random.Random(4816)
    with (out/'paired.csv').open('w') as f:
        writer = None
        for frames, pair in jobs:
            for job in pair:
                timed(job,frames)
        for rep in range(1 if args.baseline_only else 9):
            rng.shuffle(jobs)
            for frames, pair in jobs:
                rows = [timed(job,frames) for job in (pair[::-1] if rep%2 else pair)]
                if rows[0]['digest'] != rows[-1]['digest']:
                    raise RuntimeError(f'Timed digest mismatch: {rows}')
                for row in rows:
                    row['round'] = rep
                    if writer is None:
                        writer = csv.DictWriter(f,fieldnames=list(row),lineterminator='\n')
                        writer.writeheader()
                    writer.writerow(row)
            f.flush()
            print('round',rep+1,flush=True)
    with (out/'paired.csv').open() as f:
        rows = list(csv.DictReader(f))
    for frames, pair in jobs:
        meta = pair[0][2]
        times = {name:[int(r['ns'])/frames for r in rows if r['build']==name and
                       all(r[k]==str(meta[k]) for k in ('case','voices','layer'))] for name in roots}
        print(meta['case'],meta['voices'],meta['layer'],*[round(median(t),2) for t in times.values()])


if __name__ == '__main__':
    main()
