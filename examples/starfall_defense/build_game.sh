#!/usr/bin/env bash
# Compiles C++ game module sources in this Voltaire project into bin/libgame.so
# using the compiler flags from build/voltaire.ninja on a single low-priority CPU core.
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DEFAULT_VOLTAIRE_ROOT="/home/blandlogic/code/voltaire"
ROOT_DIR="${VOLTAIRE_ROOT:-${DEFAULT_VOLTAIRE_ROOT}}"
if [[ -z "${ROOT_DIR}" || ! -d "${ROOT_DIR}" ]]; then
    ROOT_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"
fi
OUT_DIR="${SCRIPT_DIR}/bin"
mkdir -p "${OUT_DIR}"

# Ensure project.vltr exists so Project Manager & Editor recognize this folder.
if [[ ! -f "${SCRIPT_DIR}/project.vltr" ]]; then
python3 - "${SCRIPT_DIR}/project.vltr" "Starfall Defense" <<'PY'
import struct, sys
def cstr(s, n):
    b = s.encode('utf-8')[: n - 1]
    return b + b'\0' * (n - len(b))
header = struct.pack('<4sIIIII', b'VLTR', 1, 24, 672, (1 << 1) | (1 << 3), 0)
config = cstr(sys.argv[2], 128) + cstr('res://main.vscn', 256) + cstr('res://ship.png', 256)
config += struct.pack('<IIII', 1152, 648, 60, 0) + struct.pack('<4f', 0.03, 0.05, 0.11, 1.0)
data = header + config
assert len(data) == 696, len(data)
open(sys.argv[1], 'wb').write(data)
print(f'Wrote {sys.argv[1]}')
PY
fi

python3 - "${ROOT_DIR}" "${SCRIPT_DIR}" "${OUT_DIR}/libgame.so" <<'PY'
import os, re, shlex, subprocess, sys
from pathlib import Path

try:
    os.nice(19)
except OSError:
    pass
try:
    cores = sorted(os.sched_getaffinity(0))
    if cores:
        os.sched_setaffinity(0, {cores[-1]})
except (AttributeError, OSError):
    pass

root = Path(sys.argv[1]).resolve()
proj_dir = Path(sys.argv[2]).resolve()
out_so = Path(sys.argv[3]).resolve()

sources = sorted(proj_dir.glob('*.cpp'))
if (proj_dir / 'src').is_dir():
    sources += sorted((proj_dir / 'src').rglob('*.cpp'))
if not sources:
    print(f'No C++ sources (e.g. game.cpp) found in {proj_dir}; nothing to compile yet.')
    sys.exit(0)

ninja_file = root / 'build/voltaire.ninja'
if not ninja_file.is_file():
    raise SystemExit(f'Could not find {ninja_file}. Set VOLTAIRE_ROOT=/path/to/voltaire and run premake5 ninja first.')
ninja_txt = ninja_file.read_text(encoding='utf-8')
m = re.search(r'^cxxflags_voltaire_(?:editor|debug|template_debug)_\S+\s*=\s*(.+)$', ninja_txt, re.M)
assert m, f'Could not locate cxxflags_voltaire_* in {ninja_file}'

cxxflags = [f for f in shlex.split(m.group(1)) if f not in ('-g', '-gdwarf-4', '-g2')] + ['-g0', f'-I{proj_dir}']
cmd = ['g++', '-shared', '-fPIC'] + cxxflags + [str(s) for s in sources] + ['-o', str(out_so)]
print(f'Building {out_so} from {len(sources)} source file(s) (single-core, nice=19) ...')
subprocess.check_call(cmd, cwd=str(root / 'build'))
print(f'Built {out_so}')
PY
