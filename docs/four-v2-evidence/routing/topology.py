"""Check topology dependence with the existing engine replay executables."""
import csv
import hashlib
import json
from pathlib import Path
import random
import struct

from measure import run, timed
from sonic import compare

root = Path.cwd()
out = root/'topology'
out.mkdir()
checks = {(r['case'],r['voices']):r for r in json.loads(Path('checks.json').read_text())}
jobs = {}
rng = random.Random(7519)
switch = list(range(16))*16
rng.shuffle(switch)
for label,case,v,schedule in ([(str(i+1),'S0',1,[i]) for i in range(16)] +
                               [('switch','SA',v,switch) for v in (1,16)]):
    path = out/f'{label}-{v}'
    path.mkdir()
    data = bytearray((root/'warp'/f'{case}-{v}'/'inputs.bin').read_bytes())
    # This build's native ReplayInput starts with the zero-based algorithm index.
    assert len(data)==148*v*len(schedule)
    for frame,idx in enumerate(schedule):
        for lane in range(v):
            offset = 148*(frame*v+lane)
            assert struct.unpack_from('<i',data,offset)==(0,)
            struct.pack_into('<i',data,offset,idx)
    (path/'inputs.bin').write_bytes(data)
    n = 1048576//v
    args = ['--case',case,'--voices',str(v),'--rate','48000']
    audio = None
    for name in ('original','warp','routing-clamp'):
        cmd = [root/name/'engine',*args]
        render = run(cmd+['--render',str(n)],path)
        if audio is None:
            audio = render
        assert compare(audio,render,n,v)['different']==0
        if label in ('1','7','10'):
            check = checks[{'1':'S0','7':'SP','10':'SF'}[label],v]
            assert hashlib.sha256(data).hexdigest()==check['inputs']
            assert hashlib.sha256(audio).hexdigest()==check['audio']
        row = dict(algorithm=label,voices=v,build=name,inputs=hashlib.sha256(data).hexdigest(),
                   audio=hashlib.sha256(audio).hexdigest())
        jobs.setdefault((label,v),{})[name] = (path,cmd+['--time'],row)
print(len(jobs),'full renders matched in all three engines',flush=True)
with Path('topology.csv').open('x') as f:
    writer = None
    keys = list(jobs)
    for rep in range(8):
        rng.shuffle(keys)
        for key in keys:
            order = ['warp','routing-clamp']
            if rep%2:
                order.reverse()
            rows = [timed(jobs[key][name],1048576//key[1]) for name in order]
            assert rows[0]['digest']==rows[1]['digest']
            for row in rows:
                row['round'] = rep
                if writer is None:
                    writer = csv.DictWriter(f,fieldnames=list(row),lineterminator='\n')
                    writer.writeheader()
                writer.writerow(row)
        f.flush()
        print(rep+1,flush=True)
