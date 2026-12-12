#!/bin/sh
# Compiles C++ game module sources in this Voltaire project (Linux, macOS, *BSD & MSYS2).
# Delegates to Voltaire's built-in incremental + precompiled-SDK builder (--build-game).
set -eu

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
DEFAULT_VOLTAIRE_ROOT="/home/blandlogic/code/voltaire"
ROOT_DIR="${VOLTAIRE_ROOT:-${DEFAULT_VOLTAIRE_ROOT}}"
if [ -z "${ROOT_DIR}" ] || [ ! -d "${ROOT_DIR}" ]; then
    ROOT_DIR="$(CDPATH= cd -- "${SCRIPT_DIR}/../.." && pwd)"
fi

for CAND in "${VOLTAIRE_BIN:-}" \
    "${ROOT_DIR}"/bin/*/editor/voltaire \
    "${ROOT_DIR}"/bin/*/editor/voltaire.exe \
    "${ROOT_DIR}"/bin/*/editor/Voltaire.app/Contents/MacOS/* \
    "${ROOT_DIR}"/bin/*/debug/voltaire \
    "${ROOT_DIR}"/bin/*/template_debug/voltaire; do
    if [ -n "${CAND}" ] && [ -f "${CAND}" ] && [ -x "${CAND}" ]; then
        if grep -aq -- "--build-game" "${CAND}" 2>/dev/null || strings "${CAND}" 2>/dev/null | grep -q -- "--build-game"; then
            VOLTAIRE_ROOT="${ROOT_DIR}" exec "${CAND}" --build-game "${SCRIPT_DIR}"
        fi
    fi
done

mkdir -p "${SCRIPT_DIR}/bin"
UNAME_S="$(uname -s 2>/dev/null || echo Linux)"
case "${UNAME_S}" in
    Darwin*)
        CXX_BIN="${CXX:-clang++}"; PLAT_DEF="-DMACOS_ENABLED -DUNIX_ENABLED"
        PLAT_INC="-I${ROOT_DIR}/platform/macos"; SHARED_FLAGS="-dynamiclib -Wl,-undefined,dynamic_lookup -fPIC"
        OUT_LIB="${SCRIPT_DIR}/bin/libgame.dylib" ;;
    MINGW*|MSYS*|CYGWIN*)
        CXX_BIN="${CXX:-g++}"; PLAT_DEF="-DWINDOWS_ENABLED"
        PLAT_INC="-I${ROOT_DIR}/platform/windows"; SHARED_FLAGS="-shared"
        OUT_LIB="${SCRIPT_DIR}/bin/game.dll" ;;
    *)
        if [ -n "${CXX:-}" ]; then CXX_BIN="${CXX}"; elif command -v g++ >/dev/null 2>&1; then CXX_BIN="g++"; else CXX_BIN="clang++"; fi
        PLAT_DEF="-DLINUXBSD_ENABLED -DUNIX_ENABLED"
        PLAT_INC="-I${ROOT_DIR}/platform/linuxbsd"; SHARED_FLAGS="-shared -fPIC"
        OUT_LIB="${SCRIPT_DIR}/bin/libgame.so" ;;
esac
set --
for SRC in "${SCRIPT_DIR}"/*.cpp "${SCRIPT_DIR}"/src/*.cpp "${SCRIPT_DIR}"/src/*/*.cpp; do
    [ -f "${SRC}" ] && set -- "$@" "${SRC}"
done
[ "$#" -eq 0 ] && { echo "No C++ sources found in ${SCRIPT_DIR}."; exit 0; }
"${CXX_BIN}" -std=gnu++17 -O2 -g0 -w -fno-exceptions -DNDEBUG -DTOOLS_ENABLED -DDEBUG_ENABLED \
    -DVOLTAIRE_BUILD -DVOLTAIRE_GAME_MODULE ${PLAT_DEF} -I"${ROOT_DIR}" ${PLAT_INC} -I"${SCRIPT_DIR}" \
    ${SHARED_FLAGS} "$@" -o "${OUT_LIB}"
echo "Built ${OUT_LIB}"
