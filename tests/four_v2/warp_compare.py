"""Compare FourV2 source trees on identical, interleaved workloads."""
import argparse
import csv
import os
import random
import sys
from pathlib import Path
from statistics import median

import build
from measure import run, timed
from sonic import PIN, compare

CASES = 'P1 W0 W1 W4 W2 W5 W3 W6 WA P2 P3 P3L'.split()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--before', required=True, help='full Git commit of baseline')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--baseline-only', action='store_true')
    mode.add_argument('--controls', action='store_true',
                      help='Compare original, --before and current on the control-read grid')
    mode.add_argument('--feedback', action='store_true',
                      help='Compare original, --before and current on sine PM and controls')
    args = parser.parse_args()
    three_way = args.controls or args.feedback
    out = args.out.resolve()
    out.mkdir(parents=True, exist_ok=False)
    sdk = Path(os.environ.get('RACK_DIR', build.ROOT/'Rack-SDK')).resolve()
    os.environ['DYLD_LIBRARY_PATH' if sys.platform=='darwin' else 'LD_LIBRARY_PATH'] = str(sdk)
    roots = {}
    if three_way:
        roots['original'] = build.extract(PIN, out/'pinned')
    roots['before'] = build.extract(args.before, out/'source')
    if not args.baseline_only:
        roots['after'] = build.ROOT
    for name, root in roots.items():
        for layer in ('capture', 'engine', 'module'):
            build.build(build.HERE/'bench.cpp', root, layer, out/name/layer)
    jobs = []
    cases = ['P1','P2','P3','P3L'] if three_way else CASES
    grid = [(case, (1,4,8,16) if args.controls and case=='P1' else (1,16)) for case in cases]
    if args.feedback:
        # The historical --controls reproduction uses an older measure.py.
        from measure import SINE_GRID
        grid.extend(SINE_GRID)
    for case, widths in grid:
        for voices in widths:
            base = ['--case',case,'--voices',str(voices),'--rate','48000']
            key = f'{case}-{voices}'
            frames = 1048576//voices
            streams = []
            for name in roots:
                cwd = out/name/key
                cwd.mkdir()
                run([cwd.parent/'capture',*base,'--capture'], cwd)
                streams.append((cwd/'inputs.bin').read_bytes())
            if any(stream != streams[0] for stream in streams[1:]):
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
        for rep in range(1 if args.baseline_only else 12 if three_way else 9):
            rng.shuffle(jobs)
            for frames, pair in jobs:
                # Rotate and reverse to cover all six three-build orders equally.
                offset = rep%3 if three_way else 0
                order = pair[offset:]+pair[:offset]
                rows = [timed(job,frames) for job in (order[::-1] if rep%2 else order)]
                if len({row['digest'] for row in rows}) != 1:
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
        medians = {k: median(v) for k,v in times.items()}
        print(meta['case'],meta['voices'],meta['layer'],*[round(t,2) for t in medians.values()], end='')
        if args.feedback:
            for label, base in [('incremental','before'), ('cumulative','original')]:
                print(f" {label}={100*(1-medians['after']/medians[base]):+.2f}%", end='')
        print()


if __name__ == '__main__':
    main()
