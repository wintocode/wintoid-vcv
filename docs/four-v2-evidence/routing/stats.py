"""Validate trial rows and report matched wins, dispersion and median savings."""
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path
from statistics import median
import sys

out = Path(__file__).resolve().parent
cases = [(r['case'],int(r['voices'])) for r in json.loads((out/'checks.json').read_text())]
assert len(set(cases))==len(cases)==36
combined = 'routing-clamp'


def load(name, layers, keys, builds, count, expected):
    times = defaultdict(list)
    order = defaultdict(list)
    digests = defaultdict(set)
    with (out/(name+'.csv')).open() as f:
        for r in csv.DictReader(f):
            k = (r.get('case',r.get('algorithm')),int(r['voices']))
            layer,build = r.get('layer','engine'),r['build']
            frames,ns = int(r['frames']),int(r['ns'])
            rep = int(r['round'])
            assert k in keys and layer in layers and build in builds
            assert frames*k[1]==1048576 and ns>0 and int(r['control_ns'])>0
            assert rep==len(times[layer,k,build])
            assert expected is None or expected[k]==r['digest']
            order[layer,k,rep].append(build)
            times[layer,k,build].append(ns/frames)
            digests[k].add((r['digest'],r.get('inputs'),r.get('audio')))
    assert all(len(digests[k])==1 for k in keys)
    print(name,sum(map(len,times.values())),'timings')
    for layer in layers:
        for k in keys:
            block = [order[layer,k,i] for i in range(count)]
            assert all(sorted(b)==sorted(builds) for b in block)
            assert all(set(Counter(col).values())=={count//len(builds)} for col in zip(*block))
            pairs = Counter((x,y) for row in block for x,y in zip(row,row[1:]))
            assert len(pairs)==len(builds)*(len(builds)-1) and set(pairs.values())=={count//len(builds)}
        all_data = [times[layer,k,b] for k in keys for b in builds]
        assert all(len(x)==count for x in all_data)
        def mad(x):
            m = median(x)
            return 148.26*median(abs(t-m) for t in x)/m
        print(layer,'scaled MAD min/median/max',*[round(f(list(map(mad,all_data))),4) for f in (min,median,max)])
        for b,base in [(b,'warp') for b in builds if b!='warp']+([(combined,'routing')] if 'routing' in builds else []):
            diffs = [saving(times,layer,k,b,base) for k in keys]
            wins = [sum(a<b0 for a,b0 in zip(times[layer,k,b],times[layer,k,base])) for k in keys]
            print(layer,b,'vs',base,'median wins',sum(d>0 for d in diffs),'round wins',sum(wins),'of',len(keys)*count,'min,median,max %',*(round(f(diffs),3) for f in (min,median,max)), 'min wins',min(wins))
    return times


def med(data,layer,k,b):
    return median(data[layer,k,b])


def saving(data,layer,k,b,base='warp'):
    return 100*(1-med(data,layer,k,b)/med(data,layer,k,base))


if __name__=='__main__':
    with (out.parent/'feedback/paired.csv').open() as f:
        expected = {(r['case'],int(r['voices'])):r['digest'] for r in csv.DictReader(f)}
    assert set(expected)==set(cases)
    builds = ['original','warp','routing','fixed','clamp',combined,'fixed-clamp']
    pkg = load('package',['package'],cases,builds,14,expected)
    print('| Case | Voices | Original | Warp | Routing Δ | History Δ | Both | Both vs Warp | Both vs original |')
    print('|---|---:|---:|---:|---:|---:|---:|---:|---:|')
    for k in cases:
        def cost(b): return med(pkg,'package',k,b)
        def delta(b,base='warp'): return saving(pkg,'package',k,b,base)
        print(f"| {k[0]} | {k[1]} | {cost('original'):.2f} | {cost('warp'):.2f} | {delta('routing'):+.2f}% | {delta('clamp'):+.2f}% | {cost(combined):.2f} | {delta(combined):+.2f}% | {delta(combined,'original'):+.2f}% |")
    if 'package' in sys.argv:
        sys.exit()
    other = load('repeat',['module','engine'],cases,['warp','routing','clamp',combined],12,expected)
    for k in cases:
        print(*k,*[f'{saving(other,layer,k,b,base):+.2f}' for layer in ('module','engine') for b,base in [('routing','warp'),('clamp','warp'),(combined,'warp'),(combined,'routing')]])
    if 'repeat' in sys.argv:
        sys.exit()
    sweep = [(str(i+1),1) for i in range(16)]+[('switch',1),('switch',16)]
    diag = load('topology',['engine'],sweep,['warp',combined],8,None)
    for k in sweep:
        print(*k,*[round(med(diag,'engine',k,b),2) for b in ['warp',combined]],round(saving(diag,'engine',k,combined),2))
