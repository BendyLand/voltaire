#!/bin/sh
# Compiles pure C11 game module sources in this Voltaire project (Linux, macOS, *BSD & MSYS2).
# Delegates to Voltaire's built-in builder (--build-game) or falls back to direct C compilation.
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
        CC_BIN="${CC:-clang}"; SHARED_FLAGS="-dynamiclib -Wl,-undefined,dynamic_lookup -fPIC"
        OUT_LIB="${SCRIPT_DIR}/bin/libgame.dylib" ;;
    MINGW*|MSYS*|CYGWIN*)
        CC_BIN="${CC:-gcc}"; SHARED_FLAGS="-shared"
        OUT_LIB="${SCRIPT_DIR}/bin/game.dll" ;;
    *)
        if [ -n "${CC:-}" ]; then CC_BIN="${CC}"; elif command -v gcc >/dev/null 2>&1; then CC_BIN="gcc"; else CC_BIN="clang"; fi
        SHARED_FLAGS="-shared -fPIC"
        OUT_LIB="${SCRIPT_DIR}/bin/libgame.so" ;;
esac
"${CC_BIN}" -std=gnu11 -O3 -g0 -DNDEBUG -DVOLTAIRE_GAME_MODULE \
    -I"${ROOT_DIR}" -I"${SCRIPT_DIR}" \
    ${SHARED_FLAGS} "${SCRIPT_DIR}/game.c" -lm -o "${OUT_LIB}"
echo "Built ${OUT_LIB}"
