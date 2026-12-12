"""Build isolated FourV2 test executables, never the plugin."""
import os
from pathlib import Path
import shlex
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def extract(rev: str, dest: Path) -> Path:
    dest.mkdir(parents=True, exist_ok=True)
    git = ['git', '-C', str(ROOT)]
    kind = subprocess.run(git+['cat-file', '-t', rev], capture_output=True)
    if kind.stdout.strip() != b'commit' or any(dest.iterdir()):
        raise RuntimeError('Missing original commit or nonempty extraction directory: '+rev)
    archive = subprocess.check_output(git+['archive', '--format=tar', rev])
    subprocess.run(['tar', '-xf', '-', '-C', str(dest)], input=archive, check=True)
    return dest


def check_deps(root: Path, deps: list, sdk=None) -> None:
    allowed = [root.resolve()/'src', HERE]
    if sdk:
        allowed.extend([sdk/'include', sdk/'dep/include'])
    paths = {p.resolve() for p in deps}
    for p in paths:
        if p.name == 'SDKSettings.json' and p.parent.suffix == '.sdk':
            continue
        if not any(parent in p.parents for parent in allowed):
            raise RuntimeError('Unexpected source dependency: '+str(p))
    if root.resolve()/'src/FourV2/engine.h' not in paths:
        raise RuntimeError('Missing selected engine header')


def build(source: Path, root: Path, layer: str, output: Path) -> Path:
    if layer not in ('engine', 'module', 'capture'):
        raise ValueError(layer)
    output = output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    cmd = [os.environ.get('CXX', 'c++'), '-std=c++11', '-fPIC', '-g', '-O3',
           '-funsafe-math-optimizations', '-fno-omit-frame-pointer', '-Wall',
           '-Wextra', '-Wno-unused-parameter', '-MMD', '-MF', str(output)+'.d',
           '-I'+str(root.resolve()/'src')]
    cmd += shlex.split(os.environ.get('FOUR_BUILD_FLAGS', ''))
    sdk = None
    if layer == 'capture':
        cmd.append('-DFOUR_CAPTURE')
    if layer != 'engine':
        sdk = Path(os.environ.get('RACK_DIR', ROOT/'Rack-SDK')).resolve()
        if not (sdk/'include/rack.hpp').is_file():
            raise RuntimeError('Missing Rack SDK: '+str(sdk))
        cmd += ['-DFOUR_MODULE', '-I'+str(sdk/'include'), '-I'+str(sdk/'dep/include'),
                '-L'+str(sdk), '-lRack']
    cmd += [str(source.resolve()), '-o', str(output)]
    print(shlex.join(cmd), flush=True)
    subprocess.run(cmd, check=True)
    deps = Path(str(output)+'.d').read_text().replace('\\\n', ' ')
    check_deps(root, [Path(p) for p in shlex.split(deps.split(':', 1)[1])], sdk)
    Path(str(output)+'.cmd').write_text(shlex.join(cmd))
    return output


if __name__ == '__main__':
    source, layer, output = sys.argv[1:]
    build(HERE/(source+'.cpp'), ROOT, layer, Path(output))
