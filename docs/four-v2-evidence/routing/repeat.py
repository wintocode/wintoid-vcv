"""Independent non-package comparison of the two viable changes and their combination."""
import csv
from pathlib import Path
import random
from trials import cases, job, timed

names = ['warp','routing','clamp','routing-clamp']
orders = [[names[(i+j)%4] for j in (0,1,3,2)] for i in range(4)]
with Path('package.csv').open() as f:
    expected = {(r['case'],int(r['voices'])):r['digest'] for r in csv.DictReader(f)}
assert set(expected)==set(cases)
rng = random.Random(4853)
jobs = [(c,v,layer) for c,v in cases for layer in ('module','engine')]
with Path('repeat.csv').open('x') as f:
    writer = None
    for rep in range(-1,12):
        if rep%4==0:
            rng.shuffle(orders)
        rng.shuffle(jobs)
        for case,v,layer in jobs:
            for name in orders[rep%4]:
                path,cmd,meta = job(layer,name,case,v)
                row = timed((path,cmd+['--time'],meta),1048576//v)
                if row['digest']!=expected[case,v]:
                    raise RuntimeError(row)
                if rep==-1:
                    continue
                row['round'] = rep
                if writer is None:
                    writer = csv.DictWriter(f,fieldnames=list(row),lineterminator='\n')
                    writer.writeheader()
                writer.writerow(row)
        f.flush()
        print('warm-up' if rep<0 else rep+1,flush=True)
