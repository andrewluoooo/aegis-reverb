#!/usr/bin/env bash
set -euo pipefail

# Builds the plugin and installs the .vst3 bundle to the user's VST3 folder.
# Usage:
#   ./scripts/build-and-install-vst3.sh
#   ./scripts/build-and-install-vst3.sh --build-type Release
#   ./scripts/build-and-install-vst3.sh --copy

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

BUILD_DIR="${REPO_ROOT}/build"
BUILD_TYPE="Debug"
PLUGIN_NAME="AegisReverb"
INSTALL_MODE="symlink"
DEST_DIR="${HOME}/Library/Audio/Plug-Ins/VST3"

usage() {
  cat <<'EOF'
Build and install the VST3 bundle.

Options:
  --build-dir <path>   CMake build directory (default: ./build).
  --build-type <type>  Build configuration (default: Debug).
  --name <name>        Plugin base name (default: AegisReverb).
  --copy               Copy bundle instead of symlinking.
  -h, --help           Show this help.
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
    --copy)
      INSTALL_MODE="copy"
      shift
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
  echo "Build directory does not exist: ${BUILD_DIR}" >&2
  echo "Configure first (example): cmake -S . -B build" >&2
  exit 1
fi

echo "Building ${PLUGIN_NAME} (${BUILD_TYPE})..."
cmake --build "${BUILD_DIR}" --config "${BUILD_TYPE}"

SOURCE_PATH="${BUILD_DIR}/VST3/${BUILD_TYPE}/${PLUGIN_NAME}.vst3"
if [[ ! -d "${SOURCE_PATH}" ]]; then
  echo "Source bundle not found: ${SOURCE_PATH}" >&2
  exit 1
fi

mkdir -p "${DEST_DIR}"
DEST_PATH="${DEST_DIR}/$(basename "${SOURCE_PATH}")"

echo "Installing ${SOURCE_PATH}..."
rm -rf "${DEST_PATH}"
if [[ "${INSTALL_MODE}" == "copy" ]]; then
  cp -R "${SOURCE_PATH}" "${DEST_PATH}"
  echo "  Copied to ${DEST_PATH}"
else
  ln -s "${SOURCE_PATH}" "${DEST_PATH}"
  echo "  Symlinked ${DEST_PATH} -> ${SOURCE_PATH}"
fi

echo "Build and install complete."
