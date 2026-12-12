"""Opt-in FourV2 measurements. Never used by sonic.py."""
import argparse
import csv
import hashlib
import math
import os
from pathlib import Path
import random
from statistics import median
import struct
import subprocess
import time

import build


SINE_GRID = [(case, (1, 4, 8, 16) if case in ('S0', 'S1', 'S2') else (1, 16))
             for case in 'S0 S1 SC S2 S4 SM SP SF SA SL SX'.split()]


def budget_percent(ns, rate):
    return ns*rate/10000000


def overhead(matched, module, engine):
    return module-engine if matched else None


def run(cmd, cwd):
    return subprocess.check_output(cmd, cwd=cwd)


def prepare(out, grid):
    for name in ('module', 'capture', 'engine'):
        build.build(build.HERE/'bench.cpp', build.ROOT, name, out/name)
    if b'capture_engine_process' in run(['nm',str(out/'module')],out):
        raise RuntimeError('Capture hook in timing binary')
    jobs = []
    for case, voices, rate in grid:
        path = out/f'{case}-{voices}-{rate}'
        path.mkdir(exist_ok=True)
        args = ['--case',case,'--voices',str(voices),'--rate',str(rate)]
        run([out/'capture',*args,'--capture'],path)
        signal = (path/'inputs.bin').read_bytes()
        audio = [run([out/l,*args,'--render'],path) for l in ('module','engine')]
        for data in audio:
            assert len(data)==4096*voices*4 and any(data)
            assert all(math.isfinite(x) for x, in struct.iter_unpack('<f',data))
        matched = audio[0]==audio[1]
        assert overhead(audio[0]==bytes([audio[0][0]^1])+audio[0][1:],1,1) is None
        print(path.name, 'matched' if matched else 'UNMATCHED', len(signal), flush=True)
        for layer in ('module','engine'):
            row = dict(case=case,mode='Legacy' if case in ('P3L','SL') else 'Additive',voices=voices,
                       rate=rate,layer=layer,matched=int(matched),stream_bytes=len(signal),
                       inputs=hashlib.sha256(signal).hexdigest())
            jobs.append((path,[out/layer,*args,'--time'],row))
    return jobs


def timed(job, frames):
    path, cmd, row = job
    ns, digest, control, sink = run(cmd+[str(frames)],path).decode().split()
    assert int(ns)>0 and int(control)>0
    return dict(row,frames=frames,ns=int(ns),digest=digest,control_ns=int(control),sink=sink)


def measure(jobs, out):
    sizes = []
    for job in jobs:
        start = time.monotonic()
        n = 8192
        while True:
            ns = timed(job,n)['ns']
            if ns>=250000000 and (sizes or time.monotonic()-start>=2):
                break
            if ns<250000000:
                n *= 2
        sizes.append(n)
    # Check every sample through the longer calibrated batch, outside timing.
    for i in range(0,len(jobs),2):
        n = max(sizes[i:i+2])
        audio = [run(cmd[:-1]+['--render',str(n)],path) for path,cmd,_ in jobs[i:i+2]]
        if audio[0] != audio[1]:
            jobs[i][2]['matched'] = jobs[i+1][2]['matched'] = 0
        for data in audio:
            assert all(math.isfinite(x) for x, in struct.iter_unpack('<f',data))
    revision = run(['git','rev-parse','HEAD'],build.ROOT).decode().strip()
    rows = [[] for _ in jobs]
    order = list(range(len(jobs)))
    rng = random.Random(4816)
    with (out/'raw.csv').open('w') as f:
        for rep in range(9):
            if rep%2==0:
                rng.shuffle(order)
            else:
                order.reverse()
            for seq,i in enumerate(order):
                row = dict(timed(jobs[i],sizes[i]),revision=revision,rep=rep,seq=seq)
                rows[i].append(row)
                if rep==seq==0:
                    writer = csv.DictWriter(f,fieldnames=list(row),lineterminator='\n')
                    writer.writeheader()
                writer.writerow(row)
            f.flush()
            print('round',rep+1,flush=True)
    costs = {}
    for group in rows:
        r = group[0]
        key = (r['case'],r['voices'],r['rate'],r['layer'])
        times = [x['ns']/x['frames'] for x in group]
        assert len(times)==9 and len({x['digest'] for x in group})==1
        m = costs[key] = median(times)
        mad = 148.26*median(abs(t-m) for t in times)/m
        ctl = median(x['control_ns']/x['frames'] for x in group)
        print(*key, 'ns,lo,hi,MAD%,ctl,perVoice,ms/s,budget%:',
              *(round(x,3) for x in (m,min(times),max(times),mad,ctl,m/r['voices'],
                                     m*r['rate']/1e6,budget_percent(m,r['rate']))))
        if r['layer']=='engine':
            print('estimated difference',overhead(r['matched'],costs[key[:3]+('module',)],m))
        mono = costs.get((key[0],1,*key[2:]))
        if mono and key[1]!=1:
            print('mono multiple',m/mono)
        if key[0]=='P3L':
            print('Legacy/Additive',m/costs[('P3',*key[1:])])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('suite',choices=['initial','scaling','sine'])
    parser.add_argument('--out',type=Path,required=True)
    parser.add_argument('--prepare-only',action='store_true')
    args = parser.parse_args()
    out = args.out.resolve()
    out.mkdir(parents=True,exist_ok=True)
    os.environ['DYLD_LIBRARY_PATH' if os.sys.platform=='darwin' else 'LD_LIBRARY_PATH'] = str(
        Path(os.environ.get('RACK_DIR',build.ROOT/'Rack-SDK')).resolve())
    grid = [(p,v,48000) for p in ('P1','P2','P3','P3L') for v in (1,16)]
    assert len(grid)==8 and budget_percent(1000,48000)==4.8
    if args.suite=='sine':
        grid = [(p,v,48000) for p,widths in SINE_GRID for v in widths]
    elif args.suite=='scaling':
        grid = [(p,v,r) for p in ('P1','P3') for r in (48000,44100,96000)
                for v in ((4,8) if r==48000 else (1,16))]
        grid += [('W'+str(i),1,48000) for i in range(4)]
    jobs = prepare(out,grid)
    if not args.prepare_only:
        measure(jobs,out)


if __name__=='__main__':
    main()
