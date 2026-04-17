#!/usr/bin/env bash
set -euo pipefail

# Reconfigure/build project and launch Steinberg editorhost with this plugin.
# Usage:
#   ./scripts/run-steinberg-host.sh
#   ./scripts/run-steinberg-host.sh --build-type Release
#   ./scripts/run-steinberg-host.sh --build-dir ./build

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

BUILD_DIR="${REPO_ROOT}/build"
BUILD_TYPE="Debug"
PLUGIN_NAME="AegisReverb"

usage() {
  cat <<'EOF'
Build and run Steinberg editorhost with the plugin.

Options:
  --build-dir <path>    CMake build directory (default: ./build)
  --build-type <type>   Build type/configuration (default: Debug)
  --name <name>         Plugin bundle base name (default: AegisReverb)
  -h, --help            Show this help
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --build-dir)
      BUILD_DIR="${2:-}"
      shift 2
      ;;
    --build-type)
      BUILD_TYPE="${2:-}"
      shift 2
      ;;
    --name)
      PLUGIN_NAME="${2:-}"
      shift 2
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "Unknown argument: $1" >&2
      usage >&2
      exit 1
      ;;
  esac
done

if [[ ! -d "${BUILD_DIR}" ]]; then
  mkdir -p "${BUILD_DIR}"
fi

echo "Configuring CMake..."
cmake -S "${REPO_ROOT}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE="${BUILD_TYPE}"

echo "Building plugin + Steinberg host..."
cmake --build "${BUILD_DIR}" --config "${BUILD_TYPE}" --target AegisReverb editorhost

PLUGIN_PATH="${BUILD_DIR}/VST3/${BUILD_TYPE}/${PLUGIN_NAME}.vst3"
if [[ ! -d "${PLUGIN_PATH}" ]]; then
  echo "Plugin bundle not found at: ${PLUGIN_PATH}" >&2
  exit 1
fi

HOST_BIN=""
for candidate in \
  "${BUILD_DIR}/bin/${BUILD_TYPE}/editorhost" \
  "${BUILD_DIR}/bin/${BUILD_TYPE}/editorhost.app/Contents/MacOS/editorhost" \
  "${BUILD_DIR}/bin/editorhost" \
  "${BUILD_DIR}/bin/editorhost.app/Contents/MacOS/editorhost" \
  "${BUILD_DIR}/vst3sdk_build/bin/${BUILD_TYPE}/editorhost" \
  "${BUILD_DIR}/vst3sdk_build/bin/${BUILD_TYPE}/editorhost.app/Contents/MacOS/editorhost" \
  "${BUILD_DIR}/vst3sdk_build/public.sdk/samples/vst-hosting/editorhost/bin/${BUILD_TYPE}/editorhost.app/Contents/MacOS/editorhost" \
  "${BUILD_DIR}/vst3sdk_build/bin/editorhost"
do
  if [[ -x "${candidate}" ]]; then
    HOST_BIN="${candidate}"
    break
  fi
done

if [[ -z "${HOST_BIN}" ]]; then
  echo "Could not find editorhost binary after build." >&2
  exit 1
fi

echo "Launching editorhost..."
echo "  Host:   ${HOST_BIN}"
echo "  Plugin: ${PLUGIN_PATH}"
exec "${HOST_BIN}" "${PLUGIN_PATH}"
