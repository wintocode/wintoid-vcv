"""Build isolated FourV2 test executables, never the plugin."""
import os
from pathlib import Path
import shlex
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def build(source: Path, root: Path, layer: str, output: Path) -> Path:
    if layer not in ('engine', 'module'):
        raise ValueError(layer)
    output = output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    cmd = [os.environ.get('CXX', 'c++'), '-std=c++11', '-fPIC', '-g', '-O3',
           '-funsafe-math-optimizations', '-fno-omit-frame-pointer', '-Wall',
           '-Wextra', '-Wno-unused-parameter', '-MMD', '-MF', str(output)+'.d',
           '-I'+str(root.resolve()/'src')]
    cmd += shlex.split(os.environ.get('FOUR_BUILD_FLAGS', ''))
    if layer == 'module':
        sdk = Path(os.environ.get('RACK_DIR', ROOT/'Rack-SDK')).resolve()
        if not (sdk/'include/rack.hpp').is_file():
            raise RuntimeError('Missing Rack SDK: '+str(sdk))
        cmd += ['-DFOUR_MODULE', '-I'+str(sdk/'include'), '-I'+str(sdk/'dep/include'),
                '-L'+str(sdk), '-lRack']
    cmd += [str(source.resolve()), '-o', str(output)]
    print(shlex.join(cmd), flush=True)
    subprocess.run(cmd, check=True)
    return output


if __name__ == '__main__':
    source, layer, output = sys.argv[1:]
    build(HERE/(source+'.cpp'), ROOT, layer, Path(output))
