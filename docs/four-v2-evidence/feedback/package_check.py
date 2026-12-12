"""One-off check on packaged libraries, with one executable for all builds."""
import csv
import itertools
import os
from pathlib import Path
import random
import subprocess

from measure import SINE_GRID, timed
from sonic import compare

p = Path.cwd()
images = dict(original=p/'paired4/pinned', before=p/'paired4/source', after=p/'trial')
os.environ['DYLD_LIBRARY_PATH'] = os.environ['RACK_DIR']
jobs = []
grid = [(c,(1,16)) for c in ('P1','P2','P3','P3L')] + SINE_GRID
with (p/'paired4/paired.csv').open() as f:
    expected = {(r['case'],int(r['voices'])):r['digest'] for r in csv.DictReader(f) if r['layer']=='module'}
for case, widths in grid:
    for voices in widths:
        frames = 1048576//voices
        args = ['--case', case, '--voices',str(voices),'--rate','48000']
        render = args+['--render',str(frames)]
        reference = subprocess.check_output([p/'paired4/original/module',*render])
        for key, root in images.items():
            os.environ['FOUR_IMAGE'] = str(root/'unpacked/wintoid/plugin.dylib')
            raw = subprocess.check_output([p/'dylib',*render])
            result = compare(reference, raw, frames, voices)
            if result['different']:
                raise RuntimeError((case,voices,key,result))
        jobs.append((case, voices, args, frames))
print(len(jobs), 'full-length three-way package checks passed', flush=True)
orders = list(itertools.permutations(images))
rng = random.Random(8161)
rng.shuffle(orders)
with (p/'packages.csv').open('x') as f:
    writer = None
    for rep in range(-1,12):
        rng.shuffle(jobs)
        for case, voices, args, frames in jobs:
            for name in orders[rep%6]:
                os.environ['FOUR_IMAGE'] = str(images[name]/'unpacked/wintoid/plugin.dylib')
                job = (p,[p/'dylib',*args,'--time'],dict(case=case,voices=voices,layer='package',build=name))
                row = timed(job,frames)
                if row['digest'] != expected[case,voices]:
                    raise RuntimeError(row)
                if rep<0:
                    continue
                row['round'] = rep
                if not writer:
                    writer = csv.DictWriter(f,fieldnames=list(row),lineterminator='\n')
                    writer.writeheader()
                writer.writerow(row)
        f.flush()
        print('warm-up' if rep<0 else f'round {rep+1}',flush=True)
