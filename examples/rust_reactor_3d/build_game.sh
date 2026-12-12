#!/bin/sh
# Compiles the Rust C-ABI game module in this Voltaire project (Linux, macOS, *BSD & MSYS2).
# Delegates to Voltaire's built-in builder (--build-game) or falls back to cargo / rustc.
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
    Darwin*)             OUT_LIB="${SCRIPT_DIR}/bin/libgame.dylib" ;;
    MINGW*|MSYS*|CYGWIN*) OUT_LIB="${SCRIPT_DIR}/bin/game.dll" ;;
    *)                   OUT_LIB="${SCRIPT_DIR}/bin/libgame.so" ;;
esac

RUSTC_BIN="${RUSTC:-rustc}"
if ! command -v "${RUSTC_BIN}" >/dev/null 2>&1 && [ -x "${HOME}/.cargo/bin/rustc" ]; then
    RUSTC_BIN="${HOME}/.cargo/bin/rustc"
fi
"${RUSTC_BIN}" --edition 2021 --crate-type cdylib -C opt-level=2 "${SCRIPT_DIR}/src/lib.rs" -o "${OUT_LIB}"
echo "Built ${OUT_LIB}"
