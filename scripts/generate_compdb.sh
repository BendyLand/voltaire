#!/usr/bin/env bash
# ==============================================================================
# Voltaire Engine - Clangd Compilation Database Generator
#
# Generates root-level `compile_commands.json` from the active Ninja build graph
# (`build/build.ninja`), deduplicated to the `editor` configuration
# (`TOOLS_ENABLED` + `DEBUG_ENABLED`) plus standalone C/C++ example modules in
# `examples/`.
#
# Usage:
#   ./scripts/generate_compdb.sh [build_dir]
#   lash compdb
# ==============================================================================

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${1:-${ROOT_DIR}/build}"
if [[ "${BUILD_DIR}" != /* ]]; then
	BUILD_DIR="${ROOT_DIR}/${BUILD_DIR}"
fi
OUT_FILE="${ROOT_DIR}/compile_commands.json"

if ! command -v ninja >/dev/null 2>&1; then
	echo "error: 'ninja' not found on PATH." >&2
	exit 1
fi

if ! command -v jq >/dev/null 2>&1; then
	echo "error: 'jq' not found on PATH." >&2
	exit 1
fi

# Bootstrap build/build.ninja if it hasn't been generated yet.
if [[ ! -f "${BUILD_DIR}/build.ninja" ]]; then
	echo "[compdb] ${BUILD_DIR}/build.ninja not found; generating Ninja files first..."
	if command -v blandtools >/dev/null 2>&1; then
		blandtools blmake --file="${ROOT_DIR}/premake5.lua" ninja
	elif [[ -x "${HOME}/.local/bin/blandtools" ]]; then
		"${HOME}/.local/bin/blandtools" blmake --file="${ROOT_DIR}/premake5.lua" ninja
	elif command -v blmake >/dev/null 2>&1; then
		blmake --file="${ROOT_DIR}/premake5.lua" ninja
	elif command -v premake5 >/dev/null 2>&1; then
		premake5 --file="${ROOT_DIR}/premake5.lua" ninja
	else
		echo "error: ${BUILD_DIR}/build.ninja is missing and neither blandtools/blmake nor premake5 was found." >&2
		exit 1
	fi
fi

TMP_ENGINE="$(mktemp)"
TMP_EXAMPLES="$(mktemp)"
trap 'rm -f "${TMP_ENGINE}" "${TMP_EXAMPLES}"' EXIT

# 1. Extract real C/C++ compile commands from Ninja, preferring the `editor`
#    configuration (which defines TOOLS_ENABLED + DEBUG_ENABLED) and normalizing
#    `file` paths to canonical repo-absolute paths for clangd/LSP clients.
ninja -C "${BUILD_DIR}" -t compdb | jq --arg root "${ROOT_DIR}" --arg bdir "${BUILD_DIR}" '
	def norm_file($f):
		if ($f | startswith("../")) then ($root + "/" + ($f | ltrimstr("../")))
		elif ($f | startswith("/")) then $f
		else ($bdir + "/" + $f)
		end;

	[ .[]
	  | select((.command | length) > 0)
	  | select(.command | test("(^|/| )([^ ]*-)?(gcc|g\\+\\+|clang|clang\\+\\+|cc|c\\+\\+|emcc|em\\+\\+) .* -c "))
	] as $all
	| (
		if ($all | any(.output | contains("/editor/"))) then
			[ $all[] | select(.output | contains("/editor/")) ]
		else
			$all
		end
	  )
	| map(.file = norm_file(.file))
	| unique_by(.file)
' > "${TMP_ENGINE}"

# 2. Synthesize entries for standalone C and C++ gameplay modules in `examples/`
#    (normally compiled out-of-tree via `voltaire --build-game`).
EXAMPLE_C_FLAGS="-m64 -O2 -std=gnu11 -Wall -Wextra -fPIC -DVOLTAIRE_GAME_MODULE -DLINUXBSD_ENABLED -DUNIX_ENABLED -I${ROOT_DIR} -I${ROOT_DIR}/core"
EXAMPLE_CXX_FLAGS="-m64 -O2 -std=gnu++17 -fno-exceptions -fPIC -DVOLTAIRE_GAME_MODULE -DVOLTAIRE_BUILD -DLINUXBSD_ENABLED -DUNIX_ENABLED -DTHREADS_ENABLED -DVULKAN_ENABLED -DRD_ENABLED -DGLES3_ENABLED -DTOOLS_ENABLED -DDEBUG_ENABLED -I${ROOT_DIR} -I${ROOT_DIR}/platform/linuxbsd -I${ROOT_DIR}/thirdparty/zlib"

{
	printf '[\n'
	first=1
	while IFS= read -r -d '' src; do
		ext="${src##*.}"
		if [[ "${ext}" == "c" ]]; then
			cmd="gcc ${EXAMPLE_C_FLAGS} -c ${src}"
		else
			cmd="g++ ${EXAMPLE_CXX_FLAGS} -c ${src}"
		fi
		if [[ "${first}" -eq 0 ]]; then
			printf ',\n'
		fi
		first=0
		jq -n \
			--arg dir "${ROOT_DIR}" \
			--arg cmd "${cmd}" \
			--arg file "${src}" \
			'{directory: $dir, command: $cmd, file: $file}'
	done < <(find "${ROOT_DIR}/examples" -maxdepth 3 -type f \( -name "*.c" -o -name "*.cc" \) -print0 2>/dev/null | sort -z)
	printf '\n]\n'
} > "${TMP_EXAMPLES}"

jq -s '.[0] + .[1] | unique_by(.file)' "${TMP_ENGINE}" "${TMP_EXAMPLES}" > "${OUT_FILE}"

COUNT="$(jq 'length' "${OUT_FILE}")"
echo "[compdb] Wrote ${COUNT} entries to ${OUT_FILE}"
