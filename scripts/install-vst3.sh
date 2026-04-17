#!/usr/bin/env bash
set -euo pipefail

# Installs (symlinks by default) a built .vst3 bundle to the user's VST3 folder.
# Usage:
#   ./scripts/install-vst3.sh
#   ./scripts/install-vst3.sh --copy
#   ./scripts/install-vst3.sh --source /path/to/MyPlugin.vst3
#   ./scripts/install-vst3.sh --name MyPlugin

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

PLUGIN_NAME="AegisReverb"
BUILD_TYPE="Debug"
SOURCE_PATH="${REPO_ROOT}/build/VST3/${BUILD_TYPE}/${PLUGIN_NAME}.vst3"
DEST_DIR="${HOME}/Library/Audio/Plug-Ins/VST3"
MODE="symlink"

usage() {
  cat <<'EOF'
Install a built VST3 bundle to ~/Library/Audio/Plug-Ins/VST3.

Options:
  --source <path>   Full path to a .vst3 bundle to install.
  --name <name>     Plugin base name (default: AegisReverb).
  --build-type <t>  Build type folder under build/VST3 (default: Debug).
  --copy            Copy the bundle instead of symlinking.
  -h, --help        Show this help.
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --source)
      SOURCE_PATH="${2:-}"
      shift 2
      ;;
    --name)
      PLUGIN_NAME="${2:-}"
      shift 2
      ;;
    --build-type)
      BUILD_TYPE="${2:-}"
      shift 2
      ;;
    --copy)
      MODE="copy"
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

if [[ -z "${SOURCE_PATH}" ]]; then
  SOURCE_PATH="${REPO_ROOT}/build/VST3/${BUILD_TYPE}/${PLUGIN_NAME}.vst3"
fi

if [[ ! -d "${SOURCE_PATH}" ]]; then
  echo "Source bundle not found: ${SOURCE_PATH}" >&2
  echo "Build first with: cmake --build build" >&2
  exit 1
fi

mkdir -p "${DEST_DIR}"
DEST_PATH="${DEST_DIR}/$(basename "${SOURCE_PATH}")"

if [[ "${MODE}" == "copy" ]]; then
  rm -rf "${DEST_PATH}"
  cp -R "${SOURCE_PATH}" "${DEST_PATH}"
  echo "Copied:"
  echo "  ${SOURCE_PATH}"
  echo "to"
  echo "  ${DEST_PATH}"
else
  rm -rf "${DEST_PATH}"
  ln -s "${SOURCE_PATH}" "${DEST_PATH}"
  echo "Symlinked:"
  echo "  ${DEST_PATH} -> ${SOURCE_PATH}"
fi
