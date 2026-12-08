#!/usr/bin/env bash
# Compiles C++ game module sources in this Voltaire 3D project into bin/libgame.so.
# Delegates to the Voltaire engine's internal incremental + precompiled-SDK builder (--build-game).
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
DEFAULT_VOLTAIRE_ROOT="/home/blandlogic/code/voltaire"
ROOT_DIR="${VOLTAIRE_ROOT:-${DEFAULT_VOLTAIRE_ROOT}}"
if [[ -z "${ROOT_DIR}" || ! -d "${ROOT_DIR}" ]]; then
    ROOT_DIR="$(cd "${SCRIPT_DIR}/../.." && pwd)"
fi

for CAND in "${VOLTAIRE_BIN:-}" "${ROOT_DIR}/bin/x86_64/editor/voltaire" "${ROOT_DIR}/bin/x86_64/debug/voltaire" "${ROOT_DIR}/bin/x86_64/template_debug/voltaire"; do
    if [[ -n "${CAND}" && -x "${CAND}" ]] && grep -aq -- "--build-game" "${CAND}" 2>/dev/null; then
        VOLTAIRE_ROOT="${ROOT_DIR}" exec "${CAND}" --build-game "${SCRIPT_DIR}"
    fi
done

# Fallback builder when engine binary has not been rebuilt with --build-game yet:
mkdir -p "${SCRIPT_DIR}/bin"
python3 - "${ROOT_DIR}" "${SCRIPT_DIR}" "Skyline Sprint 3D" <<'PY'
import hashlib, os, re, shlex, shutil, struct, subprocess, sys
from pathlib import Path

root, proj, title = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), sys.argv[3]
vltr = proj / 'project.vltr'
if not vltr.is_file():
    cstr = lambda s, n: s.encode('utf-8')[:n-1].ljust(n, b'\0')
    hdr = struct.pack('<4sIIIII', b'VLTR', 1, 24, 672, (1 << 0) | (1 << 1) | (1 << 3), 0)
    cfg = cstr(title, 128) + cstr('res://main.vscn', 256) + cstr('', 256)
    cfg += struct.pack('<IIII4f', 1152, 648, 60, 0, 0.07, 0.11, 0.19, 1.0)
    vltr.write_bytes(hdr + cfg)

sources = sorted(proj.glob('*.cpp')) + (sorted((proj / 'src').rglob('*.cpp')) if (proj / 'src').is_dir() else [])
if not sources:
    print(f'No C++ sources (e.g. game.cpp) found in {proj}; nothing to compile yet.')
    sys.exit(0)

m = re.search(r'^cxxflags_voltaire_(?:editor|debug|template_debug)_\S+\s*=\s*(.+)$', (root / 'build/voltaire.ninja').read_text(), re.M)
flags = [f for f in shlex.split(m.group(1)) if not f.startswith('-I') and f not in ('-g', '-gdwarf-4', '-g2')]
flags += ['-g0', '-fPIC', '-DVOLTAIRE_GAME_MODULE', f'-I{root}', f'-I{root / "platform/linuxbsd"}']
h = hashlib.sha1((' '.join(flags)).encode())
for rel in ('core/voltaire_game.h', 'core/io/ip.h', 'servers/display/display_server.h', 'servers/rendering/rendering_materials_rd.h', 'servers/rendering/rendering_backends.h', 'scene/main/scene_tree.h', 'scene/main/scene_nodes_3d_gui.h'):
    p = root / rel
    h.update(f'{rel}:{p.stat().st_mtime_ns if p.is_file() else 0}'.encode())
key = h.hexdigest()[:16]
pch_dir = Path(f'/tmp/voltaire_game_sdk_py_{key}')
pch_hdr, pch_gch = pch_dir / 'core/voltaire_game.h', pch_dir / 'core/voltaire_game.h.gch'
if not pch_gch.is_file() and (root / 'core/voltaire_game.h').is_file():
    pch_hdr.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(root / 'core/voltaire_game.h', pch_hdr)
    tmp = pch_dir / f'core/voltaire_game.h.gch.tmp_{os.getpid()}'
    subprocess.check_call(['g++', '-x', 'c++-header'] + flags + [str(pch_hdr), '-o', str(tmp)])
    tmp.replace(pch_gch)

obj_dir, out_so = proj / f'bin/.obj_py_{key}', proj / 'bin/libgame.so'
obj_dir.mkdir(parents=True, exist_ok=True)
pch_mt = pch_gch.stat().st_mtime_ns if pch_gch.is_file() else 0
objs, dirty = [], []
for s in sources:
    rel = str(s.relative_to(proj)).replace('/', '__')
    o = obj_dir / f'{rel}.o'
    objs.append(o)
    if not o.is_file() or o.stat().st_mtime_ns < max(s.stat().st_mtime_ns, pch_mt):
        dirty.append((s, o))
if not dirty and out_so.is_file() and out_so.stat().st_mtime_ns >= max(o.stat().st_mtime_ns for o in objs):
    print(f'Up to date: {out_so}')
    sys.exit(0)
print(f'Building {out_so} ({len(dirty)}/{len(sources)} source file(s) changed) ...')
pch_args = [f'-I{pch_dir}', '-include', 'core/voltaire_game.h'] if pch_gch.is_file() else []
for s, o in dirty:
    subprocess.check_call(['g++'] + pch_args + flags + [f'-I{proj}', '-c', str(s), '-o', str(o)])
tmp_so = proj / f'bin/libgame.so.tmp_{os.getpid()}'
subprocess.check_call(['g++', '-shared', '-fPIC'] + [str(o) for o in objs] + ['-o', str(tmp_so)])
tmp_so.replace(out_so)
print(f'Built {out_so}')
PY
