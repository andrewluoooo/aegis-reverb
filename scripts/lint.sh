#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
BUILD_DIR="${REPO_ROOT}/build"

FIX=0
RUN_FORMAT=1
RUN_TIDY=1

usage() {
  cat <<'EOF'
Lint AegisReverb sources with clang-format and clang-tidy.

Options:
  --fix            Apply clang-format / clang-tidy fixes in place.
  --format-only    Run only clang-format.
  --tidy-only      Run only clang-tidy.
  --build-dir <p>  CMake build directory (default: ./build).
  -h, --help       Show this help.

Requires clang-format and clang-tidy, e.g. `brew install llvm`.
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --fix)
      FIX=1
      shift
      ;;
    --format-only)
      RUN_TIDY=0
      shift
      ;;
    --tidy-only)
      RUN_FORMAT=0
      shift
      ;;
    --build-dir)
      BUILD_DIR="${2:-}"
      shift 2
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "Unknown option: $1" >&2
      usage >&2
      exit 1
      ;;
  esac
done

find_tool() {
  local name="$1"
  if command -v "${name}" >/dev/null 2>&1; then
    command -v "${name}"
    return
  fi
  if command -v brew >/dev/null 2>&1; then
    local candidate
    candidate="$(brew --prefix llvm 2>/dev/null)/bin/${name}"
    if [[ -x "${candidate}" ]]; then
      echo "${candidate}"
      return
    fi
  fi
  if command -v xcrun >/dev/null 2>&1; then
    if xcrun --find "${name}" >/dev/null 2>&1; then
      xcrun --find "${name}"
      return
    fi
  fi
  return 1
}

SOURCES=()
while IFS= read -r -d '' file; do
  SOURCES+=("${file}")
done < <(find "${REPO_ROOT}/src" -type f \( -name '*.h' -o -name '*.hpp' -o -name '*.cpp' \) -print0 | sort -z)

if [[ ${#SOURCES[@]} -eq 0 ]]; then
  echo "No source files found under src/." >&2
  exit 1
fi

if [[ ${RUN_FORMAT} -eq 1 ]]; then
  CLANG_FORMAT="$(find_tool clang-format)" || {
    echo "clang-format not found. Install it with: brew install llvm" >&2
    exit 1
  }
  echo "== clang-format (${CLANG_FORMAT}) =="
  if [[ ${FIX} -eq 1 ]]; then
    "${CLANG_FORMAT}" -i --style=file "${SOURCES[@]}"
  else
    "${CLANG_FORMAT}" --dry-run --Werror --style=file "${SOURCES[@]}"
  fi
fi

if [[ ${RUN_TIDY} -eq 1 ]]; then
  CLANG_TIDY="$(find_tool clang-tidy)" || {
    echo "clang-tidy not found. Install it with: brew install llvm" >&2
    exit 1
  }
  if [[ ! -f "${BUILD_DIR}/compile_commands.json" ]]; then
    echo "== configuring CMake for compile_commands.json =="
    cmake -S "${REPO_ROOT}" -B "${BUILD_DIR}" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
  fi
  echo "== clang-tidy (${CLANG_TIDY}) =="
  TIDY_ARGS=(--quiet --config-file="${REPO_ROOT}/.clang-tidy" -p "${BUILD_DIR}")
  if [[ ${FIX} -eq 1 ]]; then
    TIDY_ARGS+=(--fix)
  fi
  for source in "${SOURCES[@]}"; do
    case "${source}" in
      *.cpp)
        "${CLANG_TIDY}" "${TIDY_ARGS[@]}" "${source}"
        ;;
    esac
  done
fi
