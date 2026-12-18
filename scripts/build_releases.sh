#!/usr/bin/env bash
# ==============================================================================
# Voltaire Engine - Cross-Platform GitHub Release Builder & Packager
#
# Builds and packages .tar.gz release bundles (+ SHA256SUMS.txt) for all 6 targets:
#   1. linux-x86_64    (LinuxBSD x86_64)
#   2. linux-arm64     (LinuxBSD arm64)
#   3. windows-x86_64  (Windows x86_64: voltaire.exe + voltaire.console.exe)
#   4. windows-arm64   (Windows arm64:  voltaire.exe + voltaire.console.exe)
#   5. macos-x86_64    (macOS x86_64:   Voltaire.app + voltaire CLI launcher)
#   6. macos-arm64     (macOS arm64:    Voltaire.app + voltaire CLI launcher)
#
# Anti-lockup resource limits (enabled by default):
#   - Single-job compilation (-j 1) with debug symbols disabled (-g0)
#   - CPU/IO priority throttling via nice (-n 15) and ionice (-c 3)
#   - Free-RAM watchdog (--min-free-ram-mb 2048) that pauses between steps if low
#   - Optional hard cgroup/virtual memory cap (--max-mem-mb)
#   - Periodic console step logs & 15s live heartbeat during long compiles/links
# ==============================================================================

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"
cd "${ROOT_DIR}"

ALL_TARGETS=(
	"linux-x86_64"
	"linux-arm64"
	"windows-x86_64"
	"windows-arm64"
	"macos-x86_64"
	"macos-arm64"
)

# Defaults (tuned to prevent host memory/CPU exhaustion)
TARGETS_CSV="all"
BUILD_CONFIG="editor"
JOBS=1
NICE_LEVEL=15
MIN_FREE_RAM_MB=2048
MAX_MEM_MB=0
HEARTBEAT_SEC=15
OUT_DIR="${ROOT_DIR}/dist/releases"
BUILD_ROOT="${ROOT_DIR}/build/releases"
VERSION_TAG=""
CLEAN_BUILD=0
PREFLIGHT_ONLY=0
PACKAGE_ONLY=0
SKIP_SDK_HEADERS=0

HEARTBEAT_PID=""
ACTIVE_CHILD_PID=""

# ------------------------------------------------------------------------------
# Logging & Cleanup Helpers
# ------------------------------------------------------------------------------
timestamp() {
	date "+%H:%M:%S"
}

get_avail_ram_mb() {
	if [[ -r /proc/meminfo ]]; then
		awk '/^MemAvailable:/ { printf "%d\n", int($2 / 1024); found=1; exit } END { if (!found) print -1 }' /proc/meminfo
	elif command -v vm_stat >/dev/null 2>&1; then
		vm_stat | awk '
			/page size of/ { ps = $8 + 0 }
			/Pages free:/ { gsub(/\./, "", $3); free = $3 + 0 }
			/Pages inactive:/ { gsub(/\./, "", $3); inact = $3 + 0 }
			END { if (ps <= 0) ps = 4096; printf "%d\n", int(((free + inact) * ps) / 1048576) }
		'
	else
		echo "-1"
	fi
}

format_duration() {
	local secs="$1"
	local h=$((secs / 3600))
	local m=$(((secs % 3600) / 60))
	local s=$((secs % 60))
	if ((h > 0)); then
		printf "%dh%02dm%02ds" "$h" "$m" "$s"
	elif ((m > 0)); then
		printf "%dm%02ds" "$m" "$s"
	else
		printf "%ds" "$s"
	fi
}

log_info() {
	printf "[%s] %s\n" "$(timestamp)" "$*"
}

log_banner() {
	printf "\n================================================================================\n"
	printf "[%s] %s\n" "$(timestamp)" "$*"
	printf "================================================================================\n"
}

log_warn() {
	printf "[%s] WARNING: %s\n" "$(timestamp)" "$*" >&2
}

log_err() {
	printf "[%s] ERROR: %s\n" "$(timestamp)" "$*" >&2
}

stop_heartbeat() {
	if [[ -n "${HEARTBEAT_PID}" ]]; then
		kill "${HEARTBEAT_PID}" >/dev/null 2>&1 || true
		wait "${HEARTBEAT_PID}" >/dev/null 2>&1 || true
		HEARTBEAT_PID=""
	fi
}

cleanup_on_exit() {
	local rc=$?
	stop_heartbeat
	if [[ -n "${ACTIVE_CHILD_PID}" ]]; then
		kill "${ACTIVE_CHILD_PID}" >/dev/null 2>&1 || true
		ACTIVE_CHILD_PID=""
	fi
	return "$rc"
}

trap cleanup_on_exit EXIT
trap 'log_warn "Interrupted by signal; stopping active build tasks..."; exit 130' INT TERM

start_heartbeat() {
	local label="$1"
	local start_epoch="$2"
	local status_file="${3:-}"
	stop_heartbeat
	if ((HEARTBEAT_SEC <= 0)); then
		return 0
	fi
	(
		set +e
		while sleep "${HEARTBEAT_SEC}"; do
			local now_epoch elapsed ram_mb ram_note detail
			now_epoch="$(date +%s)"
			elapsed=$((now_epoch - start_epoch))
			ram_mb="$(get_avail_ram_mb)"
			if ((ram_mb >= 0)); then
				ram_note="free RAM: ${ram_mb} MiB"
			else
				ram_note="free RAM: n/a"
			fi
			detail=""
			if [[ -n "${status_file}" && -f "${status_file}" ]]; then
				detail="$(tail -n 1 "${status_file}" 2>/dev/null | tr -d '\r' | cut -c 1-92)"
			fi
			if [[ -n "${detail}" ]]; then
				printf "[%s] %s | heartbeat (%s elapsed, %s) -> %s\n" \
					"$(date +%H:%M:%S)" "${label}" "$(format_duration "${elapsed}")" "${ram_note}" "${detail}"
			else
				printf "[%s] %s | heartbeat (%s elapsed, %s)\n" \
					"$(date +%H:%M:%S)" "${label}" "$(format_duration "${elapsed}")" "${ram_note}"
			fi
		done
	) &
	HEARTBEAT_PID="$!"
}

wait_for_available_ram() {
	local context="$1"
	if ((MIN_FREE_RAM_MB <= 0)); then
		return 0
	fi
	local avail
	avail="$(get_avail_ram_mb)"
	if ((avail < 0)); then
		return 0
	fi
	local waited=0
	while ((avail < MIN_FREE_RAM_MB)); do
		if ((waited == 0)); then
			log_warn "${context}: Available RAM (${avail} MiB) is below --min-free-ram-mb (${MIN_FREE_RAM_MB} MiB); pausing until memory recovers..."
		elif ((waited % 30 == 0)); then
			log_warn "${context}: Still waiting for free RAM (${avail} MiB < ${MIN_FREE_RAM_MB} MiB, paused ${waited}s)..."
		fi
		sleep 5
		waited=$((waited + 5))
		avail="$(get_avail_ram_mb)"
	done
	if ((waited > 0)); then
		log_info "${context}: Free RAM recovered to ${avail} MiB after ${waited}s; resuming."
	fi
}

# Run a heavy build command under configured CPU/IO/memory limits + live heartbeat
run_throttled_with_heartbeat() {
	local label="$1"
	local log_file="$2"
	shift 2

	wait_for_available_ram "${label}"

	local -a prefix=()
	if ((MAX_MEM_MB > 0)) && command -v systemd-run >/dev/null 2>&1; then
		if systemd-run --user --scope -q -p "MemoryMax=${MAX_MEM_MB}M" true >/dev/null 2>&1; then
			prefix+=(systemd-run --user --scope -q -p "MemoryHigh=$((MAX_MEM_MB * 90 / 100))M" -p "MemoryMax=${MAX_MEM_MB}M")
		fi
	fi
	if command -v nice >/dev/null 2>&1; then
		prefix+=(nice -n "${NICE_LEVEL}")
	fi
	if command -v ionice >/dev/null 2>&1; then
		if ionice -c 3 true >/dev/null 2>&1; then
			prefix+=(ionice -c 3)
		fi
	fi

	: > "${log_file}"
	local step_start
	step_start="$(date +%s)"
	start_heartbeat "${label}" "${step_start}" "${log_file}"

	set +e
	(
		if ((MAX_MEM_MB > 0)) && [[ "${#prefix[@]}" -eq 0 || "${prefix[0]}" != "systemd-run" ]]; then
			ulimit -v $((MAX_MEM_MB * 1024)) 2>/dev/null || true
		fi
		exec "${prefix[@]}" "$@"
	) > >(tee -a "${log_file}") 2>&1 &
	ACTIVE_CHILD_PID="$!"
	wait "${ACTIVE_CHILD_PID}"
	local rc=$?
	ACTIVE_CHILD_PID=""
	set -e

	stop_heartbeat
	return "${rc}"
}

# ------------------------------------------------------------------------------
# CLI Argument Parsing
# ------------------------------------------------------------------------------
usage() {
	cat <<EOF
Usage: scripts/build_releases.sh [options]

Builds and packages Voltaire Engine GitHub release .tar.gz archives across:
  linux-x86_64, linux-arm64, windows-x86_64, windows-arm64, macos-x86_64, macos-arm64

Options:
  --targets <list|all>       Comma-separated targets or 'all' (default: all)
  --config <cfg>             Premake build config: editor | template_release (default: editor)
  --version <tag>            Version tag in archive names (default: auto from version_generated.gen.h)
  --jobs <N>                 Max parallel Ninja jobs per step (default: 1, anti-lockup safe)
  --nice <N>                 CPU nice priority 0..19 (default: 15)
  --min-free-ram-mb <MB>     Pause before steps if MemAvailable < MB (default: 2048, 0 disables)
  --max-mem-mb <MB>          Optional cgroup/ulimit memory cap in MiB (default: 0 = unlimited)
  --heartbeat-sec <sec>      Periodic status log interval during long steps (default: 15)
  --out-dir <dir>            Output directory for .tar.gz & SHA256SUMS.txt (default: dist/releases)
  --build-root <dir>         Intermediate per-target build directory (default: build/releases)
  --no-sdk-headers           Omit Voltaire C/C++ SDK headers from packaged archives
  --clean                    Clean intermediate build directories for selected targets first
  --package-only             Skip compilation and package already-built binaries
  --preflight, --dry-run     Verify toolchains, generate Ninja graphs, and test compiler/linker shims
  -h, --help                 Show this help message

Environment Overrides:
  BLMAKE_BIN / PREMAKE_BIN   Path to blmake or premake5
  NINJA_BIN                  Path to ninja
  LLVM_MINGW_DIR             Path to llvm-mingw root (for windows-x86_64 & windows-arm64)
  MACOS_SDK_PATH             Path to MacOSX.sdk (for macos-x86_64 & macos-arm64 on Linux)
  OSXCROSS_ROOT              Optional OSXCross root (used if set and MACOS_SDK_PATH is unset)
  ZIG_BIN                    Path to zig binary (used as fallback cross-compiler for linux-arm64)
EOF
}

while [[ $# -gt 0 ]]; do
	case "$1" in
		--targets)
			TARGETS_CSV="${2:?--targets requires a value}"; shift 2 ;;
		--targets=*)
			TARGETS_CSV="${1#*=}"; shift ;;
		--config)
			BUILD_CONFIG="${2:?--config requires a value}"; shift 2 ;;
		--config=*)
			BUILD_CONFIG="${1#*=}"; shift ;;
		--version)
			VERSION_TAG="${2:?--version requires a value}"; shift 2 ;;
		--version=*)
			VERSION_TAG="${1#*=}"; shift ;;
		--jobs|-j)
			JOBS="${2:?--jobs requires a value}"; shift 2 ;;
		--jobs=*)
			JOBS="${1#*=}"; shift ;;
		--nice)
			NICE_LEVEL="${2:?--nice requires a value}"; shift 2 ;;
		--nice=*)
			NICE_LEVEL="${1#*=}"; shift ;;
		--min-free-ram-mb)
			MIN_FREE_RAM_MB="${2:?--min-free-ram-mb requires a value}"; shift 2 ;;
		--min-free-ram-mb=*)
			MIN_FREE_RAM_MB="${1#*=}"; shift ;;
		--max-mem-mb)
			MAX_MEM_MB="${2:?--max-mem-mb requires a value}"; shift 2 ;;
		--max-mem-mb=*)
			MAX_MEM_MB="${1#*=}"; shift ;;
		--heartbeat-sec)
			HEARTBEAT_SEC="${2:?--heartbeat-sec requires a value}"; shift 2 ;;
		--heartbeat-sec=*)
			HEARTBEAT_SEC="${1#*=}"; shift ;;
		--out-dir)
			OUT_DIR="${2:?--out-dir requires a value}"; shift 2 ;;
		--out-dir=*)
			OUT_DIR="${1#*=}"; shift ;;
		--build-root)
			BUILD_ROOT="${2:?--build-root requires a value}"; shift 2 ;;
		--build-root=*)
			BUILD_ROOT="${1#*=}"; shift ;;
		--no-sdk-headers)
			SKIP_SDK_HEADERS=1; shift ;;
		--clean)
			CLEAN_BUILD=1; shift ;;
		--package-only)
			PACKAGE_ONLY=1; shift ;;
		--preflight|--dry-run)
			PREFLIGHT_ONLY=1; shift ;;
		-h|--help)
			usage; exit 0 ;;
		*)
			log_err "Unknown option: $1 (run with --help for usage)"
			exit 1 ;;
	esac
done

case "${BUILD_CONFIG}" in
	editor|template_release|template_debug) ;;
	*)
		log_err "Unsupported --config '${BUILD_CONFIG}'. Expected: editor | template_release | template_debug"
		exit 1 ;;
esac

if ! [[ "${JOBS}" =~ ^[0-9]+$ ]] || ((JOBS < 1)); then
	log_err "--jobs must be a positive integer (got '${JOBS}')"
	exit 1
fi

# Resolve target list
declare -a SELECTED_TARGETS=()
if [[ "${TARGETS_CSV}" == "all" ]]; then
	SELECTED_TARGETS=("${ALL_TARGETS[@]}")
else
	IFS=',' read -r -a raw_targets <<< "${TARGETS_CSV}"
	for t in "${raw_targets[@]}"; do
		t="$(printf "%s" "$t" | tr -d '[:space:]')"
		[[ -z "$t" ]] && continue
		valid=0
		for known in "${ALL_TARGETS[@]}"; do
			if [[ "$t" == "$known" ]]; then
				valid=1
				break
			fi
		done
		if ((valid == 0)); then
			log_err "Unknown target '${t}'. Valid targets: ${ALL_TARGETS[*]}"
			exit 1
		fi
		SELECTED_TARGETS+=("$t")
	done
fi

if ((${#SELECTED_TARGETS[@]} == 0)); then
	log_err "No targets selected."
	exit 1
fi

# Resolve absolute paths for OUT_DIR and BUILD_ROOT
mkdir -p "${OUT_DIR}" "${BUILD_ROOT}"
OUT_DIR="$(cd "${OUT_DIR}" && pwd)"
BUILD_ROOT="$(cd "${BUILD_ROOT}" && pwd)"
SHIM_DIR="${BUILD_ROOT}/.toolchains"
LOG_DIR="${BUILD_ROOT}/.logs"
ZIG_CACHE_ROOT="${BUILD_ROOT}/.zig-cache"
mkdir -p "${SHIM_DIR}" "${LOG_DIR}" "${ZIG_CACHE_ROOT}/global" "${ZIG_CACHE_ROOT}/local"

# Auto-detect version string from core/version_generated.gen.h
detect_version_tag() {
	local hdr="${ROOT_DIR}/core/version_generated.gen.h"
	if [[ -r "${hdr}" ]]; then
		local ver
		ver="$(awk '
			/^#define VLTR_VERSION_MAJOR / { maj = $3 }
			/^#define VLTR_VERSION_MINOR / { min = $3 }
			/^#define VLTR_VERSION_PATCH / { pat = $3 }
			/^#define VLTR_VERSION_STATUS / { gsub(/"/, "", $3); st = $3 }
			END {
				if (maj != "" && min != "" && pat != "") {
					if (st != "" && st != "stable") printf "v%s.%s.%s-%s\n", maj, min, pat, st
					else printf "v%s.%s.%s\n", maj, min, pat
				}
			}
		' "${hdr}")"
		if [[ -n "${ver}" ]]; then
			echo "${ver}"
			return 0
		fi
	fi
	if command -v git >/dev/null 2>&1 && git rev-parse --short HEAD >/dev/null 2>&1; then
		echo "git-$(git rev-parse --short HEAD)"
	else
		echo "v0.0.1"
	fi
}

if [[ -z "${VERSION_TAG}" ]]; then
	VERSION_TAG="$(detect_version_tag)"
fi

# ------------------------------------------------------------------------------
# Build Generator (blmake / premake5) & Ninja Discovery
# ------------------------------------------------------------------------------
declare -a PREMAKE_CMD=()
find_build_generator() {
	if [[ -n "${BLMAKE_BIN:-}" && -x "${BLMAKE_BIN}" ]]; then
		PREMAKE_CMD=("${BLMAKE_BIN}" "--file=premake5.lua")
		return 0
	fi
	if [[ -n "${PREMAKE_BIN:-}" && -x "${PREMAKE_BIN}" ]]; then
		PREMAKE_CMD=("${PREMAKE_BIN}" "--file=premake5.lua")
		return 0
	fi
	if command -v blandtools >/dev/null 2>&1; then
		PREMAKE_CMD=("$(command -v blandtools)" "blmake" "--file=premake5.lua")
		return 0
	fi
	if [[ -x "${HOME}/.local/bin/blandtools" ]]; then
		PREMAKE_CMD=("${HOME}/.local/bin/blandtools" "blmake" "--file=premake5.lua")
		return 0
	fi
	if command -v blmake >/dev/null 2>&1; then
		PREMAKE_CMD=("$(command -v blmake)" "--file=premake5.lua")
		return 0
	fi
	if command -v premake5 >/dev/null 2>&1; then
		PREMAKE_CMD=("$(command -v premake5)" "--file=premake5.lua")
		return 0
	fi
	log_err "Neither 'blandtools blmake' nor 'premake5' was found. Set BLMAKE_BIN or PREMAKE_BIN."
	return 1
}

NINJA_BIN="${NINJA_BIN:-}"
if [[ -z "${NINJA_BIN}" ]]; then
	if command -v ninja >/dev/null 2>&1; then
		NINJA_BIN="$(command -v ninja)"
	elif command -v ninja-build >/dev/null 2>&1; then
		NINJA_BIN="$(command -v ninja-build)"
	else
		log_err "'ninja' was not found on PATH. Install ninja-build or set NINJA_BIN."
		exit 1
	fi
fi

find_build_generator

# Ensure pre-generated headers exist so Premake never needs external scripts
verify_generated_headers() {
	local missing=0
	local required=(
		"core/version_generated.gen.h"
		"main/splash.gen.h"
		"editor/translations/editor_translations.gen.cpp"
		"editor/translations/property_translations.gen.cpp"
		"platform/linuxbsd/wayland/protocol/wayland_protocols.gen.c"
	)
	for f in "${required[@]}"; do
		if [[ ! -f "${ROOT_DIR}/${f}" ]]; then
			log_err "Missing required generated file: ${f}"
			missing=1
		fi
	done
	if ((missing != 0)); then
		exit 1
	fi
}

verify_generated_headers

# ------------------------------------------------------------------------------
# Cross-Toolchain Discovery & Wrapper Shim Generation
# ------------------------------------------------------------------------------
HOST_UNAME_S="$(uname -s)"
HOST_UNAME_M="$(uname -m)"

find_first_executable() {
	for cand in "$@"; do
		[[ -z "${cand}" ]] && continue
		if [[ "${cand}" == */* ]]; then
			if [[ -x "${cand}" ]]; then
				echo "${cand}"
				return 0
			fi
		elif command -v "${cand}" >/dev/null 2>&1; then
			command -v "${cand}"
			return 0
		fi
	done
	return 1
}

# Globals populated per target by prepare_target_toolchain()
TC_PREMAKE_PLATFORM=""
TC_PREMAKE_ARCH=""
TC_DESCRIPTION=""
TC_STRIP_BIN=""
TC_STRIP_ARGS=()
declare -a TC_PREMAKE_EXTRA_ARGS=()

generate_zig_linux_arm64_shims() {
	local zig_bin="$1"
	local prefix="${SHIM_DIR}/zig-linux-arm64-"

	cat > "${prefix}gcc" <<EOF
#!/usr/bin/env bash
set -euo pipefail
export ZIG_GLOBAL_CACHE_DIR="${ZIG_CACHE_ROOT}/global"
export ZIG_LOCAL_CACHE_DIR="${ZIG_CACHE_ROOT}/local"
export LIBRARY_PATH=""
args=()
for a in "\$@"; do
	case "\$a" in
		-static-libgcc|-static-libstdc++|-pipe) ;;
		*) args+=("\$a") ;;
	esac
done
exec "${zig_bin}" cc -target aarch64-linux-gnu.2.31 -fno-sanitize=all "\${args[@]}"
EOF

	cat > "${prefix}g++" <<EOF
#!/usr/bin/env bash
set -euo pipefail
export ZIG_GLOBAL_CACHE_DIR="${ZIG_CACHE_ROOT}/global"
export ZIG_LOCAL_CACHE_DIR="${ZIG_CACHE_ROOT}/local"
export LIBRARY_PATH=""
args=()
for a in "\$@"; do
	case "\$a" in
		-static-libgcc|-static-libstdc++|-pipe) ;;
		*) args+=("\$a") ;;
	esac
done
exec "${zig_bin}" c++ -target aarch64-linux-gnu.2.31 -fno-sanitize=all "\${args[@]}"
EOF

	cat > "${prefix}ar" <<EOF
#!/usr/bin/env bash
set -euo pipefail
export ZIG_GLOBAL_CACHE_DIR="${ZIG_CACHE_ROOT}/global"
export ZIG_LOCAL_CACHE_DIR="${ZIG_CACHE_ROOT}/local"
exec "${zig_bin}" ar "\$@"
EOF

	cp -f "${prefix}ar" "${prefix}gcc-ar"
	chmod +x "${prefix}gcc" "${prefix}g++" "${prefix}ar" "${prefix}gcc-ar"
	echo "${prefix}"
}

generate_apple_clang_shims() {
	local mac_arch="$1"
	local clang_cc="$2"
	local clang_cxx="$3"
	local ld64_lld="$4"
	local llvm_ar="$5"
	local sdk_path="$6"

	local min_ver="13.0"
	if [[ "${mac_arch}" == "x86_64" ]]; then
		min_ver="11.0"
	fi
	local target_triple="${mac_arch}-apple-macos${min_ver}"
	local prefix="${SHIM_DIR}/apple-macos-${mac_arch}-"

	write_apple_driver_wrapper() {
		local out_script="$1"
		local compiler_bin="$2"
		local is_cxx="$3"
		cat > "${out_script}" <<EOF
#!/usr/bin/env bash
set -euo pipefail
export LIBRARY_PATH=""
is_compile=0
skip_next=0
filtered=()
for arg in "\$@"; do
	if ((skip_next == 1)); then
		skip_next=0
		continue
	fi
	case "\$arg" in
		-c|-S|-E|-fsyntax-only)
			is_compile=1
			filtered+=("\$arg")
			;;
		-arch)
			skip_next=1
			;;
		-mmacosx-version-min=*|-Wl,-s|-s)
			;;
		-Wl,-x)
			filtered+=("-Wl,-S")
			;;
		-Wl,-stack_size,*)
			;;
		*)
			filtered+=("\$arg")
			;;
	esac
done

common_flags=(-target "${target_triple}" -isysroot "${sdk_path}")
if [[ "${is_cxx}" == "1" ]]; then
	common_flags+=(-stdlib=libc++)
fi

if ((is_compile == 1)); then
	if [[ "${is_cxx}" == "1" ]]; then
		common_flags+=(-isystem "${sdk_path}/usr/include/c++/v1")
	fi
	exec "${compiler_bin}" "\${common_flags[@]}" "\${filtered[@]}"
else
	exec "${compiler_bin}" "\${common_flags[@]}" \\
		"--ld-path=${ld64_lld}" \\
		"-Wl,-arch,${mac_arch}" \\
		"-Wl,-platform_version,macos,${min_ver},14.0" \\
		"\${filtered[@]}" -lc++ -lobjc
fi
EOF
		chmod +x "${out_script}"
	}

	write_apple_driver_wrapper "${prefix}gcc" "${clang_cc}" "0"
	write_apple_driver_wrapper "${prefix}g++" "${clang_cxx}" "1"

	cat > "${prefix}ar" <<EOF
#!/usr/bin/env bash
set -euo pipefail
exec "${llvm_ar}" "\$@"
EOF
	cp -f "${prefix}ar" "${prefix}gcc-ar"
	chmod +x "${prefix}ar" "${prefix}gcc-ar"
	echo "${prefix}"
}

prepare_target_toolchain() {
	local target="$1"
	TC_PREMAKE_PLATFORM=""
	TC_PREMAKE_ARCH=""
	TC_DESCRIPTION=""
	TC_STRIP_BIN=""
	TC_STRIP_ARGS=()
	TC_PREMAKE_EXTRA_ARGS=()

	case "${target}" in
		linux-x86_64)
			TC_PREMAKE_PLATFORM="linuxbsd"
			TC_PREMAKE_ARCH="x86_64"
			TC_PREMAKE_EXTRA_ARGS=("--sowrap=yes")
			if [[ "${HOST_UNAME_S}" == "Linux" && "${HOST_UNAME_M}" == "x86_64" ]]; then
				local gcc_bin gxx_bin
				gcc_bin="$(find_first_executable "${CC:-}" gcc clang)" || {
					log_err "linux-x86_64: No native C compiler found."
					return 1
				}
				gxx_bin="$(find_first_executable "${CXX:-}" g++ clang++)" || {
					log_err "linux-x86_64: No native C++ compiler found."
					return 1
				}
				if [[ "$(basename "${gxx_bin}")" == clang* ]]; then
					TC_PREMAKE_EXTRA_ARGS+=("--use-llvm=yes")
				fi
				TC_STRIP_BIN="$(find_first_executable strip llvm-strip llvm-strip-22 || true)"
				TC_STRIP_ARGS=("--strip-unneeded")
				TC_DESCRIPTION="native (${gxx_bin})"
			elif command -v x86_64-linux-gnu-g++ >/dev/null 2>&1; then
				TC_PREMAKE_EXTRA_ARGS+=("--toolchain-prefix=x86_64-linux-gnu-")
				TC_STRIP_BIN="$(find_first_executable x86_64-linux-gnu-strip llvm-strip || true)"
				TC_STRIP_ARGS=("--strip-unneeded")
				TC_DESCRIPTION="gnu-cross (x86_64-linux-gnu-g++)"
			else
				log_err "linux-x86_64: Cross-toolchain x86_64-linux-gnu-g++ not found."
				return 1
			fi
			;;

		linux-arm64)
			TC_PREMAKE_PLATFORM="linuxbsd"
			TC_PREMAKE_ARCH="arm64"
			TC_PREMAKE_EXTRA_ARGS=("--sowrap=yes")
			if [[ "${HOST_UNAME_S}" == "Linux" && ( "${HOST_UNAME_M}" == "aarch64" || "${HOST_UNAME_M}" == "arm64" ) ]]; then
				TC_STRIP_BIN="$(find_first_executable strip llvm-strip || true)"
				TC_STRIP_ARGS=("--strip-unneeded")
				TC_DESCRIPTION="native (aarch64 g++)"
			elif command -v aarch64-linux-gnu-g++ >/dev/null 2>&1; then
				TC_PREMAKE_EXTRA_ARGS+=("--toolchain-prefix=aarch64-linux-gnu-")
				TC_STRIP_BIN="$(find_first_executable aarch64-linux-gnu-strip llvm-strip llvm-strip-22 || true)"
				TC_STRIP_ARGS=("--strip-unneeded")
				TC_DESCRIPTION="gnu-cross (aarch64-linux-gnu-g++)"
			else
				local zig_bin
				zig_bin="$(find_first_executable "${ZIG_BIN:-}" zig "${HOME}/.local/bin/zig")" || {
					log_err "linux-arm64: Neither 'aarch64-linux-gnu-g++' nor 'zig' was found."
					return 1
				}
				local shim_prefix
				shim_prefix="$(generate_zig_linux_arm64_shims "${zig_bin}")"
				TC_PREMAKE_EXTRA_ARGS+=(
					"--toolchain-prefix=${shim_prefix}"
					"--use-llvm=yes"
					"--no-atomic-lib=yes"
					"--use-static-cpp=no"
				)
				TC_STRIP_BIN="$(find_first_executable llvm-strip-22 llvm-strip aarch64-linux-gnu-strip || true)"
				TC_STRIP_ARGS=("--strip-unneeded")
				TC_DESCRIPTION="zig-cc (${zig_bin} -> aarch64-linux-gnu.2.31)"
			fi
			;;

		windows-x86_64|windows-arm64)
			local win_arch="${target#windows-}"
			local mingw_triple="x86_64-w64-mingw32"
			if [[ "${win_arch}" == "arm64" ]]; then
				mingw_triple="aarch64-w64-mingw32"
			fi
			TC_PREMAKE_PLATFORM="windows"
			TC_PREMAKE_ARCH="${win_arch}"

			local mingw_root=""
			for cand_dir in \
				"${LLVM_MINGW_DIR:-}" \
				"${MINGW_PREFIX:-}" \
				"${HOME}/.local/lib/blandtools-toolchains/llvm-mingw" \
				"/opt/llvm-mingw"; do
				if [[ -n "${cand_dir}" && -x "${cand_dir}/bin/${mingw_triple}-g++" ]]; then
					mingw_root="${cand_dir}"
					break
				fi
			done

			if [[ -n "${mingw_root}" ]]; then
				TC_PREMAKE_EXTRA_ARGS+=("--mingw-prefix=${mingw_root}")
				if [[ -f "${mingw_root}/bin/clang-target-wrapper.sh" ]]; then
					TC_PREMAKE_EXTRA_ARGS+=("--mingw-llvm=yes")
				fi
				TC_STRIP_BIN="$(find_first_executable "${mingw_root}/bin/${mingw_triple}-strip" llvm-strip-22 llvm-strip || true)"
				TC_STRIP_ARGS=("--strip-unneeded")
				TC_DESCRIPTION="llvm-mingw (${mingw_root}/bin/${mingw_triple}-g++)"
			elif command -v "${mingw_triple}-g++" >/dev/null 2>&1; then
				local tc_bin_dir
				tc_bin_dir="$(dirname "$(command -v "${mingw_triple}-g++")")"
				local tc_parent
				tc_parent="$(cd "${tc_bin_dir}/.." && pwd)"
				TC_PREMAKE_EXTRA_ARGS+=("--mingw-prefix=${tc_parent}")
				if [[ -f "${tc_bin_dir}/clang-target-wrapper.sh" ]]; then
					TC_PREMAKE_EXTRA_ARGS+=("--mingw-llvm=yes")
				fi
				TC_STRIP_BIN="$(find_first_executable "${mingw_triple}-strip" llvm-strip-22 llvm-strip || true)"
				TC_STRIP_ARGS=("--strip-unneeded")
				TC_DESCRIPTION="mingw (${mingw_triple}-g++)"
			else
				log_err "${target}: MinGW cross-compiler '${mingw_triple}-g++' not found (set LLVM_MINGW_DIR)."
				return 1
			fi
			;;

		macos-x86_64|macos-arm64)
			local mac_arch="${target#macos-}"
			TC_PREMAKE_PLATFORM="macos"
			TC_PREMAKE_ARCH="${mac_arch}"
			TC_STRIP_ARGS=("-x")

			if [[ "${HOST_UNAME_S}" == "Darwin" ]]; then
				TC_STRIP_BIN="$(find_first_executable strip llvm-strip || true)"
				TC_DESCRIPTION="native AppleClang (-arch ${mac_arch})"
			elif [[ -n "${OSXCROSS_ROOT:-}" && -z "${MACOS_SDK_PATH:-}" && -d "${OSXCROSS_ROOT}/target/bin" ]]; then
				TC_PREMAKE_EXTRA_ARGS+=("--use-volk=yes")
				TC_STRIP_BIN="$(find_first_executable llvm-strip-22 llvm-strip || true)"
				TC_DESCRIPTION="osxcross (${OSXCROSS_ROOT})"
			else
				local sdk_path=""
				for cand_sdk in \
					"${MACOS_SDK_PATH:-}" \
					"${APPLE_SDK_PATH:-}" \
					"${HOME}/.local/lib/blandtools-toolchains/MacOSX.sdk" \
					"/opt/MacOSX.sdk"; do
					if [[ -n "${cand_sdk}" && -d "${cand_sdk}/System/Library/Frameworks/Cocoa.framework" ]]; then
						sdk_path="${cand_sdk}"
						break
					fi
				done
				if [[ -z "${sdk_path}" ]]; then
					log_err "${target}: macOS SDK not found (set MACOS_SDK_PATH to MacOSX.sdk)."
					return 1
				fi

				local clang_cc clang_cxx ld64_lld llvm_ar
				clang_cc="$(find_first_executable clang-22 clang-21 clang-20 clang-19 clang-18 clang)" || {
					log_err "${target}: clang not found for macOS cross-compilation."
					return 1
				}
				clang_cxx="$(find_first_executable clang++-22 clang++-21 clang++-20 clang++-19 clang++-18 clang++)" || {
					log_err "${target}: clang++ not found for macOS cross-compilation."
					return 1
				}
				ld64_lld="$(find_first_executable ld64.lld-22 ld64.lld-21 ld64.lld-20 ld64.lld-19 ld64.lld-18 ld64.lld)" || {
					log_err "${target}: ld64.lld not found for macOS Mach-O linking."
					return 1
				}
				llvm_ar="$(find_first_executable llvm-ar-22 llvm-ar-21 llvm-ar-20 llvm-ar-19 llvm-ar-18 llvm-ar)" || {
					log_err "${target}: llvm-ar not found for macOS static archiving."
					return 1
				}

				local apple_prefix
				apple_prefix="$(generate_apple_clang_shims "${mac_arch}" "${clang_cc}" "${clang_cxx}" "${ld64_lld}" "${llvm_ar}" "${sdk_path}")"
				TC_PREMAKE_EXTRA_ARGS+=(
					"--toolchain-prefix=${apple_prefix}"
					"--apple-sdk-path=${sdk_path}"
					"--use-volk=yes"
				)
				TC_STRIP_BIN="$(find_first_executable llvm-strip-22 llvm-strip-21 llvm-strip-20 llvm-strip-19 llvm-strip-18 llvm-strip || true)"
				TC_DESCRIPTION="clang+ld64.lld (${clang_cxx} + $(basename "${sdk_path}"))"
			fi
			;;

		*)
			log_err "Unhandled target '${target}'"
			return 1 ;;
	esac
}

# Smoke-test the generated compiler/linker toolchain on a 3-line C++ binary
smoke_test_toolchain() {
	local target="$1"
	local target_build_dir="$2"
	local voltaire_ninja="${target_build_dir}/voltaire.ninja"

	if [[ ! -f "${voltaire_ninja}" ]]; then
		log_err "${target}: Missing generated ${voltaire_ninja}"
		return 1
	fi

	local cxx_cmd ldflags links
	cxx_cmd="$(awk '/^rule cxx_/ { getline; sub(/^  command = /, ""); sub(/ \$cxxflags.*/, ""); print; exit }' "${voltaire_ninja}")"
	ldflags="$(awk '/^ldflags_voltaire_/ { sub(/^[^=]*= /, ""); print; exit }' "${voltaire_ninja}")"
	links="$(awk '/^links_voltaire_/ { sub(/^[^=]*= /, ""); print; exit }' "${voltaire_ninja}")"

	if [[ -z "${cxx_cmd}" ]]; then
		log_err "${target}: Failed to parse C++ compiler rule from ${voltaire_ninja}"
		return 1
	fi

	local smoke_dir="${target_build_dir}/.smoke"
	rm -rf "${smoke_dir}"
	mkdir -p "${smoke_dir}"

	if [[ "${target}" == windows-* ]]; then
		cat > "${smoke_dir}/smoke.cc" <<'EOF'
#include <windows.h>
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) { return 0; }
int main() { return 0; }
EOF
	else
		cat > "${smoke_dir}/smoke.cc" <<'EOF'
#include <cstdio>
int main() { return 0; }
EOF
	fi

	local extra_objs=()
	if [[ "${target}" == "windows-x86_64" ]]; then
		local cc_cmd
		cc_cmd="$(awk '/^rule cc_/ { getline; sub(/^  command = /, ""); sub(/ \$cflags.*/, ""); print; exit }' "${voltaire_ninja}")"
		"${cc_cmd}" -c "${ROOT_DIR}/platform/windows/cpu_feature_validation.c" -o "${smoke_dir}/cpucheck.o"
		extra_objs+=("${smoke_dir}/cpucheck.o")
	fi

	"${cxx_cmd}" -std=gnu++17 -O2 -g0 -c "${smoke_dir}/smoke.cc" -o "${smoke_dir}/smoke.o"

	# Filter out sibling static libs (../../bin/.../libtp_*.a) that aren't built yet during preflight
	local sys_links=""
	for tok in ${links}; do
		case "${tok}" in
			*.a|*.lib) ;;
			*) sys_links="${sys_links} ${tok}" ;;
		esac
	done
	local clean_ldflags=""
	for tok in ${ldflags}; do
		case "${tok}" in
			-Wl,--out-implib,*) ;;
			*) clean_ldflags="${clean_ldflags} ${tok}" ;;
		esac
	done

	local out_bin="${smoke_dir}/smoke_bin"
	[[ "${target}" == windows-* ]] && out_bin="${smoke_dir}/smoke_bin.exe"

	# Run from target_build_dir so relative -L../../bin/build_deps/... paths resolve identically to Ninja
	(
		cd "${target_build_dir}"
		# shellcheck disable=SC2086
		"${cxx_cmd}" -o "${out_bin}" "${smoke_dir}/smoke.o" "${extra_objs[@]}" ${sys_links} ${clean_ldflags}
	)

	if [[ ! -f "${out_bin}" ]]; then
		log_err "${target}: Smoke link did not produce ${out_bin}"
		return 1
	fi
	rm -rf "${smoke_dir}"
}

# ------------------------------------------------------------------------------
# Binary Output Resolution & Release Bundle Packaging
# ------------------------------------------------------------------------------
resolve_target_bin_dir() {
	local target="$1"
	local plat="" arch=""
	case "${target}" in
		linux-x86_64)   plat="linuxbsd"; arch="x86_64" ;;
		linux-arm64)    plat="linuxbsd"; arch="arm64" ;;
		windows-x86_64) plat="windows";  arch="x86_64" ;;
		windows-arm64)  plat="windows";  arch="arm64" ;;
		macos-x86_64)   plat="macos";    arch="x86_64" ;;
		macos-arm64)    plat="macos";    arch="arm64" ;;
	esac

	if [[ "${plat}" == "linuxbsd" && "${HOST_UNAME_S}" == "Linux" ]]; then
		if [[ -d "${ROOT_DIR}/bin/${arch}/${BUILD_CONFIG}" ]]; then
			echo "${ROOT_DIR}/bin/${arch}/${BUILD_CONFIG}"
			return 0
		fi
		echo "${ROOT_DIR}/bin/${arch}/${BUILD_CONFIG}"
		return 0
	fi
	echo "${ROOT_DIR}/bin/${plat}/${arch}/${BUILD_CONFIG}"
}

copy_sdk_headers_into_bundle() {
	local sdk_root="$1"
	local target="$2"

	mkdir -p "${sdk_root}"
	# Copy C & C++ engine headers preserving relative hierarchy (core/, servers/, scene/)
	local dir rel
	for dir in core servers scene; do
		while IFS= read -r -d '' file; do
			rel="${file#${ROOT_DIR}/}"
			mkdir -p "${sdk_root}/$(dirname "${rel}")"
			cp -f "${file}" "${sdk_root}/${rel}"
		done < <(find "${ROOT_DIR}/${dir}" -type f \( -name '*.h' -o -name '*.hh' -o -name '*.inc' \) -print0)
	done

	# Platform config header required by -I<engine_root>/platform/<plat>
	case "${target}" in
		linux-*)
			mkdir -p "${sdk_root}/platform/linuxbsd"
			cp -f "${ROOT_DIR}/platform/linuxbsd/platform_config.h" "${sdk_root}/platform/linuxbsd/"
			;;
		windows-*)
			mkdir -p "${sdk_root}/platform/windows"
			cp -f "${ROOT_DIR}/platform/windows/platform_config.h" "${sdk_root}/platform/windows/"
			;;
		macos-*)
			mkdir -p "${sdk_root}/platform/macos"
			cp -f "${ROOT_DIR}/platform/macos/platform_config.h" "${sdk_root}/platform/macos/"
			;;
	esac

	# Required transitive headers referenced by core/, servers/rendering/, & servers/xr/ headers
	if [[ -f "${ROOT_DIR}/main/splash.gen.h" ]]; then
		mkdir -p "${sdk_root}/main"
		cp -f "${ROOT_DIR}/main/splash.gen.h" "${sdk_root}/main/splash.gen.h"
	fi
	for tp_sub in \
		"thirdparty/zlib" \
		"thirdparty/minizip" \
		"thirdparty/mingw-std-threads" \
		"thirdparty/misc" \
		"thirdparty/amd-fsr2" \
		"thirdparty/glad" \
		"thirdparty/openxr/include"; do
		if [[ -d "${ROOT_DIR}/${tp_sub}" ]]; then
			while IFS= read -r -d '' tp_hdr; do
				rel="${tp_hdr#${ROOT_DIR}/}"
				mkdir -p "${sdk_root}/$(dirname "${rel}")"
				cp -f "${tp_hdr}" "${sdk_root}/${rel}"
			done < <(find "${ROOT_DIR}/${tp_sub}" -type f \( -name '*.h' -o -name '*.hh' -o -name '*.hpp' -o -name '*.inc' \) -print0)
		fi
	done
}

write_macos_info_plist() {
	local plist_out="$1"
	local clean_ver="${VERSION_TAG#v}"
	cat > "${plist_out}" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleDevelopmentRegion</key>
	<string>English</string>
	<key>CFBundleExecutable</key>
	<string>Voltaire</string>
	<key>CFBundleName</key>
	<string>Voltaire</string>
	<key>CFBundleDisplayName</key>
	<string>Voltaire Engine</string>
	<key>CFBundleIconFile</key>
	<string>Voltaire.icns</string>
	<key>CFBundleIdentifier</key>
	<string>com.blandlogic.voltaire</string>
	<key>CFBundleInfoDictionaryVersion</key>
	<string>6.0</string>
	<key>CFBundlePackageType</key>
	<string>APPL</string>
	<key>CFBundleShortVersionString</key>
	<string>${clean_ver}</string>
	<key>CFBundleSignature</key>
	<string>VLTR</string>
	<key>CFBundleVersion</key>
	<string>${clean_ver}</string>
	<key>NSHighResolutionCapable</key>
	<true/>
	<key>NSPrincipalClass</key>
	<string>NSApplication</string>
	<key>LSApplicationCategoryType</key>
	<string>public.app-category.developer-tools</string>
	<key>LSMinimumSystemVersionByArchitecture</key>
	<dict>
		<key>arm64</key>
		<string>13.0</string>
		<key>x86_64</key>
		<string>11.0</string>
	</dict>
	<key>NSMicrophoneUsageDescription</key>
	<string>Microphone access is required to capture audio.</string>
	<key>NSCameraUsageDescription</key>
	<string>Camera access is required to capture video.</string>
</dict>
</plist>
EOF
}

strip_binary_safely() {
	local bin_path="$1"
	if [[ -n "${TC_STRIP_BIN}" && -f "${bin_path}" ]]; then
		local before_kb after_kb
		before_kb="$(du -k "${bin_path}" | awk '{print $1}')"
		if "${TC_STRIP_BIN}" "${TC_STRIP_ARGS[@]}" "${bin_path}" >/dev/null 2>&1; then
			after_kb="$(du -k "${bin_path}" | awk '{print $1}')"
			log_info "  Stripped $(basename "${bin_path}") (${before_kb} KiB -> ${after_kb} KiB)"
		else
			log_warn "  Strip skipped for $(basename "${bin_path}") (${TC_STRIP_BIN} returned non-zero)"
		fi
	fi
}

package_target_release() {
	local target="$1"
	local bin_dir
	bin_dir="$(resolve_target_bin_dir "${target}")"

	local bundle_name="voltaire-${VERSION_TAG}-${target}"
	local stage_parent="${BUILD_ROOT}/.staging/${target}"
	local stage_dir="${stage_parent}/${bundle_name}"
	local archive_path="${OUT_DIR}/${bundle_name}.tar.gz"

	rm -rf "${stage_parent}"
	mkdir -p "${stage_dir}"

	case "${target}" in
		linux-*)
			local src_bin="${bin_dir}/voltaire"
			if [[ ! -f "${src_bin}" ]]; then
				log_err "${target}: Expected binary not found at ${src_bin}"
				return 1
			fi
			cp -f "${src_bin}" "${stage_dir}/voltaire"
			chmod +x "${stage_dir}/voltaire"
			strip_binary_safely "${stage_dir}/voltaire"
			;;

		windows-*)
			local src_exe="${bin_dir}/voltaire.exe"
			if [[ ! -f "${src_exe}" ]]; then
				log_err "${target}: Expected binary not found at ${src_exe}"
				return 1
			fi
			cp -f "${src_exe}" "${stage_dir}/voltaire.exe"
			strip_binary_safely "${stage_dir}/voltaire.exe"

			if [[ -f "${bin_dir}/voltaire.console.exe" ]]; then
				cp -f "${bin_dir}/voltaire.console.exe" "${stage_dir}/voltaire.console.exe"
				strip_binary_safely "${stage_dir}/voltaire.console.exe"
			fi
			if [[ -f "${bin_dir}/libvoltaire.dll.a" ]]; then
				cp -f "${bin_dir}/libvoltaire.dll.a" "${stage_dir}/libvoltaire.dll.a"
			fi
			if [[ -f "${bin_dir}/voltaire.lib" ]]; then
				cp -f "${bin_dir}/voltaire.lib" "${stage_dir}/voltaire.lib"
			fi
			;;

		macos-*)
			local src_bin="${bin_dir}/voltaire"
			if [[ ! -f "${src_bin}" ]]; then
				log_err "${target}: Expected binary not found at ${src_bin}"
				return 1
			fi
			local app_dir="${stage_dir}/Voltaire.app/Contents"
			mkdir -p "${app_dir}/MacOS" "${app_dir}/Resources"
			cp -f "${src_bin}" "${app_dir}/MacOS/Voltaire"
			chmod +x "${app_dir}/MacOS/Voltaire"
			strip_binary_safely "${app_dir}/MacOS/Voltaire"

			printf "APPLVLTR" > "${app_dir}/PkgInfo"
			write_macos_info_plist "${app_dir}/Info.plist"
			if [[ -f "${ROOT_DIR}/misc/dist/macos_tools.app/Contents/Resources/GodotLG.icns" ]]; then
				cp -f "${ROOT_DIR}/misc/dist/macos_tools.app/Contents/Resources/GodotLG.icns" \
					"${app_dir}/Resources/Voltaire.icns"
			fi

			# Top-level CLI convenience launcher so `./voltaire --build-game` works uniformly
			cat > "${stage_dir}/voltaire" <<'EOF'
#!/usr/bin/env bash
DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
exec "${DIR}/Voltaire.app/Contents/MacOS/Voltaire" "$@"
EOF
			chmod +x "${stage_dir}/voltaire"
			;;
	esac

	# Bundle documentation & license
	[[ -f "${ROOT_DIR}/README.md" ]] && cp -f "${ROOT_DIR}/README.md" "${stage_dir}/README.md"
	[[ -f "${ROOT_DIR}/LICENSE.txt" ]] && cp -f "${ROOT_DIR}/LICENSE.txt" "${stage_dir}/LICENSE.txt"
	[[ -f "${ROOT_DIR}/COPYRIGHT.txt" ]] && cp -f "${ROOT_DIR}/COPYRIGHT.txt" "${stage_dir}/COPYRIGHT.txt"

	# Bundle lightweight Voltaire C/C++ SDK headers so `--build-game` works out of the box
	if ((SKIP_SDK_HEADERS == 0)); then
		log_info "  Staging Voltaire C/C++ SDK headers for out-of-the-box '--build-game' support..."
		copy_sdk_headers_into_bundle "${stage_dir}" "${target}"
	fi

	log_info "  Compressing ${archive_path} ..."
	rm -f "${archive_path}"
	tar -C "${stage_parent}" -cf - "${bundle_name}" | gzip -9 > "${archive_path}"
	rm -rf "${stage_parent}"

	local arch_size
	arch_size="$(du -h "${archive_path}" | awk '{print $1}')"
	log_info "  Packaged: ${archive_path} (${arch_size})"
}

update_sha256sums() {
	local sums_file="${OUT_DIR}/SHA256SUMS.txt"
	local sha_cmd=""
	if command -v sha256sum >/dev/null 2>&1; then
		sha_cmd="sha256sum"
	elif command -v shasum >/dev/null 2>&1; then
		sha_cmd="shasum -a 256"
	fi
	if [[ -z "${sha_cmd}" ]]; then
		return 0
	fi
	(
		cd "${OUT_DIR}"
		shopt -s nullglob
		local archives=(voltaire-"${VERSION_TAG}"-*.tar.gz)
		if ((${#archives[@]} > 0)); then
			${sha_cmd} "${archives[@]}" > "${sums_file}"
		fi
	)
}

# ------------------------------------------------------------------------------
# Per-Target Build Orchestration (5 Logged Milestones)
# ------------------------------------------------------------------------------
declare -a COMPLETED_ARCHIVES=()

build_single_target() {
	local idx="$1"
	local total="$2"
	local target="$3"
	local prefix_tag="[Target ${idx}/${total}: ${target}]"
	local target_start
	target_start="$(date +%s)"
	local target_build_dir="${BUILD_ROOT}/${target}"

	log_banner "${prefix_tag} Starting release workflow (config=${BUILD_CONFIG}, jobs=${JOBS}, nice=${NICE_LEVEL})"

	# Step 1/5: Toolchain & RAM Preflight
	log_info "${prefix_tag} Step 1/5: Detecting cross-toolchain & checking system resources..."
	prepare_target_toolchain "${target}"
	local avail_ram
	avail_ram="$(get_avail_ram_mb)"
	log_info "${prefix_tag}   Toolchain : ${TC_DESCRIPTION}"
	log_info "${prefix_tag}   Build Dir : ${target_build_dir}"
	if ((avail_ram >= 0)); then
		log_info "${prefix_tag}   Free RAM  : ${avail_ram} MiB (guard threshold: ${MIN_FREE_RAM_MB} MiB)"
	fi

	if ((PACKAGE_ONLY == 1)); then
		log_info "${prefix_tag} --package-only set; jumping directly to Step 5/5 (packaging)..."
		package_target_release "${target}"
		COMPLETED_ARCHIVES+=("${OUT_DIR}/voltaire-${VERSION_TAG}-${target}.tar.gz")
		return 0
	fi

	if ((CLEAN_BUILD == 1)) && [[ -d "${target_build_dir}" ]]; then
		log_info "${prefix_tag}   Cleaning existing build directory ${target_build_dir}..."
		rm -rf "${target_build_dir}"
	fi
	mkdir -p "${target_build_dir}"

	# Step 2/5: Premake -> Ninja Build Graph Generation
	log_info "${prefix_tag} Step 2/5: Generating Ninja build graph (--debug-symbols=no)..."
	local -a premake_args=(
		"--p=${TC_PREMAKE_PLATFORM}"
		"--arch=${TC_PREMAKE_ARCH}"
		"--target=${BUILD_CONFIG}"
		"--debug-symbols=no"
		"--build-dir=${target_build_dir}"
		"${TC_PREMAKE_EXTRA_ARGS[@]}"
		"ninja"
	)
	"${PREMAKE_CMD[@]}" "${premake_args[@]}" > "${LOG_DIR}/${target}-premake.log" 2>&1 || {
		log_err "${prefix_tag} Premake Ninja generation failed! Output:"
		cat "${LOG_DIR}/${target}-premake.log" >&2
		return 1
	}

	local ninja_cfg_suffix="${BUILD_CONFIG}_${TC_PREMAKE_ARCH}"
	if [[ ! -f "${target_build_dir}/build.ninja" ]]; then
		log_err "${prefix_tag} Expected ${target_build_dir}/build.ninja was not created."
		return 1
	fi

	# Discover all static thirdparty libraries (tp_*) in this target's Ninja graph
	local -a tp_targets=()
	while IFS= read -r tp_name; do
		[[ -n "${tp_name}" ]] && tp_targets+=("${tp_name}_${ninja_cfg_suffix}")
	done < <(awk '/^subninja tp_.*\.ninja$/ { sub(/^subninja /, ""); sub(/\.ninja$/, ""); print }' "${target_build_dir}/build.ninja")

	local main_tgt="voltaire_${ninja_cfg_suffix}"
	local -a link_targets=("${main_tgt}")
	if grep -q "^subninja voltaire_console\.ninja$" "${target_build_dir}/build.ninja"; then
		link_targets+=("voltaire_console_${ninja_cfg_suffix}")
	fi

	log_info "${prefix_tag}   Validating Ninja dependency graph & smoke-testing toolchain..."
	"${NINJA_BIN}" -C "${target_build_dir}" -n "${tp_targets[@]}" "${link_targets[@]}" > "${LOG_DIR}/${target}-ninja-dryrun.log" 2>&1 || {
		log_err "${prefix_tag} Ninja dependency graph validation failed:"
		tail -n 20 "${LOG_DIR}/${target}-ninja-dryrun.log" >&2
		return 1
	}
	smoke_test_toolchain "${target}" "${target_build_dir}"
	log_info "${prefix_tag}   Ninja graph + compiler/linker smoke check passed."

	if ((PREFLIGHT_ONLY == 1)); then
		local elapsed_pf=$(( $(date +%s) - target_start ))
		log_info "${prefix_tag} Preflight complete in $(format_duration "${elapsed_pf}")."
		return 0
	fi

	# Step 3/5: Build Third-Party Static Libraries Incrementally with Milestone Logs
	local tp_total="${#tp_targets[@]}"
	log_info "${prefix_tag} Step 3/5: Building ${tp_total} third-party static libraries (-j ${JOBS})..."
	local tp_idx=0
	for tp_tgt in "${tp_targets[@]}"; do
		tp_idx=$((tp_idx + 1))
		local short_tp="${tp_tgt%_${ninja_cfg_suffix}}"
		local tp_start
		tp_start="$(date +%s)"
		printf "[%s] %s   [%2d/%2d] Building %-28s ...\n" \
			"$(timestamp)" "${prefix_tag}" "${tp_idx}" "${tp_total}" "${short_tp}"

		NINJA_STATUS="[${short_tp} %f/%t %es] " \
			run_throttled_with_heartbeat \
			"${prefix_tag} [3/5 ${short_tp} ${tp_idx}/${tp_total}]" \
			"${LOG_DIR}/${target}-${short_tp}.log" \
			"${NINJA_BIN}" -C "${target_build_dir}" -j "${JOBS}" "${tp_tgt}"

		local tp_elapsed=$(( $(date +%s) - tp_start ))
		local cur_ram
		cur_ram="$(get_avail_ram_mb)"
		printf "[%s] %s   [%2d/%2d] Finished %-28s (%s, free RAM: %s MiB)\n" \
			"$(timestamp)" "${prefix_tag}" "${tp_idx}" "${tp_total}" "${short_tp}" \
			"$(format_duration "${tp_elapsed}")" "${cur_ram}"
	done

	# Step 4/5: Build & Link Core Voltaire Engine Binary (+ Windows Console Wrapper)
	log_info "${prefix_tag} Step 4/5: Compiling & linking Voltaire engine (${link_targets[*]}) (-j ${JOBS})..."
	local engine_start
	engine_start="$(date +%s)"
	NINJA_STATUS="[voltaire %f/%t %es] " \
		run_throttled_with_heartbeat \
		"${prefix_tag} [4/5 voltaire]" \
		"${LOG_DIR}/${target}-voltaire.log" \
		"${NINJA_BIN}" -C "${target_build_dir}" -j "${JOBS}" "${link_targets[@]}"
	local engine_elapsed=$(( $(date +%s) - engine_start ))
	log_info "${prefix_tag}   Engine compile & link finished in $(format_duration "${engine_elapsed}")."

	# Step 5/5: Strip, Bundle SDK & Package .tar.gz
	log_info "${prefix_tag} Step 5/5: Stripping symbols and packaging .tar.gz release bundle..."
	package_target_release "${target}"
	COMPLETED_ARCHIVES+=("${OUT_DIR}/voltaire-${VERSION_TAG}-${target}.tar.gz")

	local total_elapsed=$(( $(date +%s) - target_start ))
	log_info "${prefix_tag} DONE in $(format_duration "${total_elapsed}")."
}

# ------------------------------------------------------------------------------
# Main Execution Loop
# ------------------------------------------------------------------------------
SUITE_START="$(date +%s)"

log_banner "Voltaire Cross-Platform Release Builder (${VERSION_TAG})"
log_info "Selected Targets (${#SELECTED_TARGETS[@]}) : ${SELECTED_TARGETS[*]}"
log_info "Configuration        : ${BUILD_CONFIG} (debug-symbols=no)"
log_info "Resource Limits      : jobs=${JOBS}, nice=${NICE_LEVEL}, min-free-ram=${MIN_FREE_RAM_MB} MiB, max-mem=${MAX_MEM_MB} MiB"
log_info "Heartbeat Interval   : ${HEARTBEAT_SEC}s"
log_info "Intermediate Dir     : ${BUILD_ROOT}"
log_info "Release Output Dir   : ${OUT_DIR}"

total_targets="${#SELECTED_TARGETS[@]}"
cur_idx=0
for tgt in "${SELECTED_TARGETS[@]}"; do
	cur_idx=$((cur_idx + 1))
	build_single_target "${cur_idx}" "${total_targets}" "${tgt}"
done

SUITE_ELAPSED=$(( $(date +%s) - SUITE_START ))

if ((PREFLIGHT_ONLY == 1)); then
	log_banner "Preflight Verification Succeeded for All ${total_targets} Target(s) in $(format_duration "${SUITE_ELAPSED}")"
	exit 0
fi

update_sha256sums

log_banner "All ${total_targets} Release Package(s) Built Successfully in $(format_duration "${SUITE_ELAPSED}")"
for arch_file in "${COMPLETED_ARCHIVES[@]}"; do
	if [[ -f "${arch_file}" ]]; then
		sz="$(du -h "${arch_file}" | awk '{print $1}')"
		printf "  %-60s %8s\n" "${arch_file}" "${sz}"
	fi
done
if [[ -f "${OUT_DIR}/SHA256SUMS.txt" ]]; then
	printf "\nSHA-256 Checksums (%s):\n" "${OUT_DIR}/SHA256SUMS.txt"
	sed 's/^/  /' "${OUT_DIR}/SHA256SUMS.txt"
fi
