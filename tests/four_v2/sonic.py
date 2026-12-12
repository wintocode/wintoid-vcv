"""Independent, bit-exact FourV2 render comparison."""
import argparse
import hashlib
import json
import math
import os
import platform
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

import build

PIN = 'e92e8540b2064f695b296af97073672923ac5394'


def compare(a: bytes, b: bytes, frames: int, voices: int, rate=48000) -> dict:
    if min(frames, voices, rate) <= 0 or len(a) != frames*voices*4 or len(a) != len(b):
        raise ValueError('invalid render shape')
    if a == b:
        if not all(math.isfinite(x) for x, in struct.iter_unpack('<f', a)):
            raise ValueError('non-finite reference')
        return dict(different=0, first=None, peak=0., rms=0., windows=[])
    count = 0
    peak = total = 0.
    windows = []
    first = location = None
    for i, ((x,), (y,)) in enumerate(zip(struct.iter_unpack('<f', a), struct.iter_unpack('<f', b))):
        if not math.isfinite(x) or not math.isfinite(y):
            raise ValueError('non-finite at '+str(divmod(i, voices)))
        if i % (rate*voices) == 0:
            windows.append(dict(peak=0., squared=0., different=0))
        off = i*4
        if a[off:off+4] == b[off:off+4]:
            continue
        count += 1
        if first is None:
            first = divmod(i, voices)
            values = [x, y]
            bits = [f'{struct.unpack_from("<I", buf, off)[0]:08x}' for buf in (a, b)]
        error = abs(x-y)
        if location is None or error > peak:
            peak, location = error, divmod(i, voices)
        total += error*error
        w = windows[-1]
        w['peak'] = max(w['peak'], error)
        w['squared'] += error*error
        w['different'] += 1
    for index, w in enumerate(windows):
        w['rms'] = math.sqrt(w.pop('squared')/(min(rate, frames-index*rate)*voices))
    return dict(different=count, first=first, values=values, bits=bits, peak=peak,
                location=location, rms=math.sqrt(total/(frames*voices)), windows=windows)


def cases(layer):
    for n in range(1, 19):
        rate = (44100, 48000, 96000)[(n-1)%3] if n<=16 else 48000
        voices = (1,4,8,16)[(n-1)%4] if n<=16 else 1
        yield n, rate, voices
        if layer == 'module':
            yield -n, rate, voices


def drift(current, historical):
    return [key for key, row in current.items() if historical.get(key) != row]


def reference_drift(manifest, evidence):
    changed = []
    for name, group, keys in [
            ('sonic.json', 'cases', ('original', 'workload')),
            ('feedback/sonic.json', 'transitions', ('original', 'transition_driver', 'pm_edges'))]:
        path = evidence/name
        if path.exists():
            old = json.loads(path.read_text())
            changed.extend(drift(manifest[group], old[group]))
            # Focused module runs have no direct engine PM probe.
            changed.extend(key for key in keys if key in manifest and manifest[key]!=old[key])
    return changed


def build_pair(source, layer, original, out, manifest):
    bins = [build.build(build.HERE/source, root, layer, out/name)
            for root, name in ((original, 'original'), (build.ROOT, 'candidate'))]
    commands = [Path(str(binary)+'.cmd').read_text().replace(str(binary), '$BIN')
                .replace(str(root.resolve()/'src'), '$SRC')
                for binary, root in zip(bins, (original, build.ROOT))]
    if commands[0] != commands[1]:
        raise RuntimeError('Build commands differ')
    manifest['commands'][layer if source=='render.cpp' else 'transitions-'+layer] = commands[0]
    return bins


def run_transitions(layer, original, out, manifest, env):
    source = 'transitions.cpp'
    bins = build_pair(source, layer, original, out, manifest)
    manifest['transition_driver'] = hashlib.sha256((build.HERE/source).read_bytes()).hexdigest()
    if layer=='engine':
        edges = [subprocess.check_output([binary, '--pm'], env=env) for binary in [bins[0]]+bins]
        for data in edges[1:]:
            result = compare(edges[0], data, 16*4*4*2*3, 4)
            if result['different']:
                raise RuntimeError(f'Prepared PM edge mismatch (case, operator): {result}')
        manifest['pm_edges'] = hashlib.sha256(edges[0]).hexdigest()
        print('6144 prepared PM values match bitwise')
    for mode, key in enumerate(['engine'] if layer=='engine' else ['module-Additive','module-Legacy']):
        paths = [out/(key+'-'+name+'.f32') for name in ('original','repeat','candidate')]
        meta = [subprocess.check_output([binary, str(mode), path], env=env, text=True).split()
                for binary, path in zip([bins[0]]+bins, paths)]
        if meta[0]!=meta[1] or meta[0]!=meta[2] or meta[0][:2]!=['65536','4']:
            raise RuntimeError(f'{key}: transition inputs or shape differ: {meta}')
        raw = paths[0].read_bytes()
        # Per lane: audio, then phase and unscaled previous output for each operator.
        for path in paths[1:]:
            result = compare(raw, path.read_bytes(), 65536, 4*9)
            if result['different']:
                frame, column = result['first']
                lane, field = divmod(column, 9)
                raise RuntimeError(f'{path}: frame {frame}, lane {lane}, field {field}: {result}')
        manifest.setdefault('transitions', {})[key] = dict(
            frames=65536, voices=4, rate=48000, inputs=meta[0][2], sha256=hashlib.sha256(raw).hexdigest())
        for path in paths:
            path.unlink()
        print(key, 'transition audio and operator history match bitwise')


def run_layer(layer, original, out, manifest):
    bins = build_pair('render.cpp', layer, original, out, manifest)
    link = ['otool', '-L'] if sys.platform == 'darwin' else ['ldd']
    manifest['libraries'][layer] = subprocess.check_output(link+[str(bins[0])], text=True)
    env = os.environ.copy()
    if layer == 'module':
        sdk = Path(os.environ.get('RACK_DIR',build.ROOT/'Rack-SDK')).resolve()
        env['DYLD_LIBRARY_PATH' if sys.platform=='darwin' else 'LD_LIBRARY_PATH'] = str(sdk)
        manifest['rack_sdk'] = str(sdk)
        manifest['rack_library_sha256'] = hashlib.sha256((sdk/('libRack.dylib' if sys.platform=='darwin' else 'libRack.so')).read_bytes()).hexdigest()
    for case, rate, voices in cases(layer):
        key = f'{layer}-{case}-{rate}-{voices}'
        paths = [out/(key+'-'+name+'.f32') for name in ('original','repeat','candidate')]
        meta = [subprocess.check_output([str(binary), str(case), str(rate), str(voices), str(path)],
                                        env=env,text=True).split() for binary, path in zip([bins[0]]+bins, paths)]
        if meta[0] != meta[1] or meta[0] != meta[2] or int(meta[0][1]) != voices:
            raise RuntimeError(f'{key}: input or shape mismatch {meta}')
        frames = int(meta[0][0])
        history = abs(case)>16
        if frames != rate*(8 if history else 2) or meta[0][3:] != ['7', '1' if history else '15',
                '131071' if layer=='module' and not history else '0']:
            raise RuntimeError(f'{key}: incomplete schedule {meta[0]}')
        raw = paths[0].read_bytes()
        for path in paths[1:]:
            result = compare(raw, path.read_bytes(), frames, voices, rate)
            if result['different']:
                raise RuntimeError(f'{path}: {result}')
        samples = memoryview(raw).cast('f')
        if any(max(samples[i::voices]) == min(samples[i::voices]) for i in range(voices)):
            raise RuntimeError(key+': constant lane')
        if len({bytes(samples[i::voices]) for i in range(voices)}) != voices:
            raise RuntimeError(key+': duplicate lanes')
        if history and not any(samples[2*rate:]):
            raise RuntimeError(key+': no signal after re-entry')
        manifest['cases'][key] = dict(frames=frames, voices=voices, rate=rate,
            algorithm=1 if history else abs(case), mode=('Legacy' if case<0 else 'Additive') if layer=='module' else None,
            coverage=meta[0][3:],
            inputs=meta[0][2], sha256=hashlib.sha256(raw).hexdigest())
        for path in paths:
            path.unlink()
        print(key, 'bitwise identical')
    run_transitions(layer, original, out/'transitions', manifest, env)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('layer', choices=['engine','module','both'])
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    if sys.byteorder != 'little':
        raise RuntimeError('Little-endian float32 required')
    def git(*args):
        return subprocess.check_output(['git','-C',str(build.ROOT),*args], text=True).strip()
    manifest = dict(original=PIN, candidate=git('rev-parse','HEAD'),
        changes=git('status','--short','--','src','tests/four_v2'), platform=platform.platform(),
        architecture=platform.machine(), format='little-endian float32 frame/lane',
        compiler=subprocess.check_output([os.environ.get('CXX','c++'),'--version'],text=True),
        workload={name:hashlib.sha256((build.HERE/name).read_bytes()).hexdigest()
                  for name in ['render.cpp','drive.h','cases.h']}, commands={}, libraries={}, cases={})
    args.out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        original = build.extract(PIN, Path(tmp))
        for layer in (['engine','module'] if args.layer=='both' else [args.layer]):
            run_layer(layer, original, args.out/layer, manifest)
    changed = reference_drift(manifest, build.ROOT/'docs/four-v2-evidence')
    if changed:
        print('Historical reference drift; local pair matched. Check environment and workload:', changed, file=sys.stderr)
        (args.out/'drift.json').write_text(json.dumps(manifest,indent=2))
        return 1
    (args.out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')


if __name__ == '__main__':
    sys.exit(main())
