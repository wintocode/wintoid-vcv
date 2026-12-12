"""Reproduce or audit the simultaneous Rack 2.6.6 engine meter comparison."""
import csv
import itertools
import json
import math
import os
from pathlib import Path
import random
from statistics import mean
import struct
import subprocess
import sys

ORIGINAL, CURRENT = 'wintoidOriginalCheck', 'wintoid'
CASES = ('P1', 'S0', 'S1', 'S4', 'SP', 'SF', 'P3', 'P3L')
FIELDS = ('job round case voices first update frame index block original_s retained_s '
          'engine_average engine_peak samples changed differences cv_mask faults').split()


def jobs():
    rng = random.Random(72923)
    result = []
    for rep in range(3):
        group = [(case, widths, bool((i + rep + (len(widths) == 3)) % 2), rep + 1)
                 for i, case in enumerate(CASES) for widths in ([1, 4, 8], [16])]
        rng.shuffle(group)
        result.extend(group)
    return result


def params(case):
    default, heavy = case == 'P1', case in ('P3', 'P3L')
    p = [{'SP': 7, 'SF': 10}.get(case, 1), 0, 1 if default else .65,
         .5 if heavy else 0, 1, .4 if heavy else 0]
    p += [5]*4 if default else [5, 6, 7, 8]
    p += [0]*4 + ([1, 0, 0, 0] if default else [.6]*4)
    p += [.22, .42, .62, .82] + [.4]*4 if heavy else [0]*8
    p += [.35]*4 if heavy or case == 'S4' else [0, 0, 0, .35] if case == 'S1' else [0]*4
    p += [0, 1, 0, 1] if heavy else [0]*4
    p += [0]*4 if default else [0, 1, 2, 0]
    p += [.6, -.6]*8 if heavy else [0]*16
    assert len(p) == 54
    return p


def patch(case, widths, reverse):
    modules, cables = [], []

    def add(mid, slug, model, x, y, values=(), data=None):
        version = {'Fundamental': '2.6.4', 'FourObserver': '2.6.6'}.get(slug, '2.3.3')
        m = dict(id=mid, plugin=slug, model=model, version=version, pos=[x, y],
                 params=[dict(id=i, value=v) for i, v in enumerate(values)])
        if data is not None:
            m['data'] = data
        modules.append(m)

    def cable(src, out, dst, port):
        cables.append(dict(id=len(cables)+1, outputModuleId=src, outputId=out,
                           inputModuleId=dst, inputId=port, color='#408aa4'))

    heavy = case in ('P3', 'P3L')
    mode = 'legacy' if case == 'P3L' else 'additive'
    for row, n in enumerate(widths):
        merge = 10 + 5*row
        osc = merge + 3
        for col, slug in enumerate((CURRENT, ORIGINAL) if reverse else (ORIGINAL, CURRENT)):
            mid = 2*row + 1 + col
            add(mid, slug, 'FourV2', col*32, row, params(case), dict(modulationMode=mode))
            if n > 1:
                cable(merge, 0, mid, 0)
            if heavy:
                for dest in range(1, 19):
                    cable(osc, 0, mid, dest)
            cable(mid, 0, 90, mid-1)
        if n > 1:
            add(merge, 'Fundamental', 'Merge', 70, row, (), dict(channels=-1))
            for k in range((n+7)//8):
                add(merge+1+k, 'Fundamental', '8vert', 76+10*k, row, [.004*(8*k+j) for j in range(8)])
                for j in range(min(n-8*k, 8)):
                    cable(merge+1+k, j, merge, 8*k+j)
        if heavy:
            add(osc, 'Fundamental', 'VCO', 98, row)
            if n > 1:
                cable(merge, 0, osc, 0)
    add(90, 'FourObserver', 'Monitor', 64, 0, (), dict(widths=widths, cv=int(heavy)))
    return dict(version='2.6.6', modules=modules, cables=cables, gridOffset=[-2., -.07894736528396606],
                zoom=.545 if len(widths) > 1 else .63)


def checked(rows, job_id=None):
    it = iter(rows)
    schedule = jobs()
    indices = range(len(schedule)) if job_id is None else (job_id,)
    for job in indices:
        case, widths, reverse, rep = schedule[job]
        for update, n in itertools.product(range(1, 19), widths):
            r = next(it, None)
            assert r and list(r) == FIELDS and None not in r.values(), (job, update, n)
            first = 'retained' if reverse else 'original'
            assert [str(r[k]) for k in FIELDS[:9]] == list(map(str, (
                job, rep, case, n, first, update, 48026*update-36, update, 800)))
            assert all(math.isfinite(float(r[k])) and float(r[k]) > 0 for k in FIELDS[9:13])
            assert float(r['engine_peak']) >= float(r['engine_average'])
            samples = 48026*n if update > 1 else (47991 if n == 1 else 47989*n+2)
            assert int(r['samples']) == samples and 0 < int(r['changed']) <= samples
            assert int(r['differences']) == int(r['faults']) == 0
            assert int(r['cv_mask']) == (3 if case in ('P3', 'P3L') else 0)
            yield r
    assert next(it, None) is None


def check_log(job, log, plugins):
    case, widths, reverse, rep = jobs()[job]
    lines = [s.split() for s in log.splitlines() if s.startswith(('IMAGE ', 'PAIR '))]
    assert len(lines) == 20*len(widths)
    for i in range(2*len(widths)):
        slug = (ORIGINAL, CURRENT)[(i % 2) ^ reverse]
        library = plugins/slug/'plugin.dylib'
        parts = lines[i]
        assert parts[:5] == ['IMAGE', str(i+1), slug, 'FourV2', 'legacy' if case == 'P3L' else 'additive']
        assert int(parts[5], 16) == 0x16d2c and Path(parts[6]).samefile(library)
        assert struct.pack('<54f', *map(float, parts[7:])) == struct.pack('<54f', *params(case))
    rows = []
    for parts in lines[2*len(widths):]:
        assert len(parts) == 15 and parts[0] == 'PAIR'
        _, update, voices, frame, index, block, left, right, *rest = parts
        a, b = (right, left) if reverse else (left, right)
        rows.append(dict(zip(FIELDS, [job, rep, case, int(voices), 'retained' if reverse else 'original',
                                      update, frame, index, block, a, b, *rest])))
    yield from checked(rows, job)


def collect(folder):
    plugins = folder/'plugins'
    env = dict(os.environ, DYLD_LIBRARY_PATH=str(Path(os.environ['RACK_DIR']).resolve()))
    for job, (case, widths, reverse, rep) in enumerate(jobs()):
        print(job+1, 'of 48', case, widths, 'round', rep, flush=True)
        f = folder/f'{job}.vcv'
        f.write_text(json.dumps(patch(case, widths, reverse)))
        log = subprocess.check_output([folder/'meter', plugins, f, '18'], env=env, text=True, timeout=35)
        yield from check_log(job, log, plugins)


def reading(rows):
    settled = [r for r in rows if int(r['update']) > 3]
    assert len(settled) == 15
    return [mean(float(r[k]) for r in settled)*48000*100 for k in ('original_s', 'retained_s')]


def summary(data):
    settled = [r for r in data if int(r['update']) > 3]
    wins = sum(float(r['retained_s']) < float(r['original_s']) for r in settled)
    print('Settled updates:', len(settled), 'lower:', wins, 'samples:', sum(int(r['samples']) for r in settled))
    print('Case voices  original% retained%  saved%   window range%')
    for case, n in itertools.product(CASES, (1, 4, 8, 16)):
        rows = [r for r in data if r['case'] == case and int(r['voices']) == n]
        windows = [reading([r for r in rows if int(r['round']) == i]) for i in (1, 2, 3)]
        # Average the first and third (same order), then weight the two orders equally.
        def balanced(xs):
            return (xs[0] + 2*xs[1] + xs[2])/4
        savings = [100*(1-b/a) for a, b in windows]
        a, b = map(balanced, zip(*windows))
        print(f'{case:3s} {n:2d} {a:13.3f} {b:9.3f} {balanced(savings):7.2f}   '
              f'{min(savings):.2f} to {max(savings):.2f}')


if __name__ == '__main__':
    if not __debug__:
        sys.exit('Checks require Python without -O')
    if len(sys.argv) == 1:
        with Path(__file__).with_name('meters.csv').open() as f:
            data = list(checked(csv.DictReader(f)))
    elif len(sys.argv) == 2:
        folder = Path(sys.argv[1]).resolve()
        with (folder/'meters.csv').open('x', newline='') as f:
            writer = csv.DictWriter(f, FIELDS, lineterminator='\n')
            writer.writeheader()
            data = []
            for r in collect(folder):
                writer.writerow(r)
                data.append(r)
    else:
        sys.exit('Usage: paired.py [fresh experiment directory]')
    summary(data)
    peaks = sorted({int(r['job']) for r in data if int(r['update']) > 3 and float(r['engine_peak']) >= 1})
    if len(sys.argv) == 1:
        with Path(__file__).with_name('repeat.csv').open() as f:
            repeats = list(csv.DictReader(f))
        assert sorted({int(r['job']) for r in repeats}) == peaks
        for job in peaks:
            group = list(checked((r for r in repeats if int(r['job']) == job), job))
            a, b = reading(group)
            peak = max(float(r['engine_peak']) for r in group if int(r['update']) > 3)
            print(f'Separate repeat, job {job}: {100*(1-b/a):.2f}% saved; peak {100*peak:.2f}%')
    elif peaks:
        print('Repeat jobs with whole-engine peaks at or above 100% separately:', peaks)
