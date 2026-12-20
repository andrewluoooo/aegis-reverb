#!/usr/bin/env bash
set -euo pipefail

# Builds (if needed) and launches JUCE's AudioPluginHost for local plugin testing.
# Usage:
#   ./scripts/run-plugin-host.sh
#   ./scripts/run-plugin-host.sh --build-type Debug

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"

JUCE_DIR="${REPO_ROOT}/juce"
BUILD_DIR="${REPO_ROOT}/build/plugin-host"
BUILD_TYPE="Release"

usage() {
  cat <<'EOF'
Build and launch JUCE AudioPluginHost.

Options:
  --build-type <type>  Build configuration (default: Release).
  --build-dir <path>   Host build directory (default: ./build/plugin-host).
  -h, --help           Show this help.
EOF
}

while [[ $# -gt 0 ]]; do
  case "$1" in
    --build-type)
      BUILD_TYPE="${2:-}"
      shift 2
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
      echo "Unknown argument: $1" >&2
      usage >&2
      exit 1
      ;;
  esac
done

if [[ ! -d "${JUCE_DIR}" ]]; then
  echo "Cloning JUCE..."
  git clone --depth 1 https://github.com/juce-framework/JUCE.git "${JUCE_DIR}"
fi

if [[ ! -f "${BUILD_DIR}/CMakeCache.txt" ]]; then
  cmake -S "${JUCE_DIR}" -B "${BUILD_DIR}" \
    -DCMAKE_BUILD_TYPE="${BUILD_TYPE}" -DJUCE_BUILD_EXTRAS=ON
fi

echo "Building AudioPluginHost (${BUILD_TYPE})..."
cmake --build "${BUILD_DIR}" --config "${BUILD_TYPE}" --target AudioPluginHost

HOST_BIN=""
for candidate in \
  "${BUILD_DIR}/extras/AudioPluginHost/AudioPluginHost_artefacts/${BUILD_TYPE}/AudioPluginHost.app/Contents/MacOS/AudioPluginHost" \
  "${BUILD_DIR}/extras/AudioPluginHost/AudioPluginHost_artefacts/${BUILD_TYPE}/AudioPluginHost" \
  "${BUILD_DIR}/extras/AudioPluginHost/AudioPluginHost_artefacts/AudioPluginHost.app/Contents/MacOS/AudioPluginHost" \
  "${BUILD_DIR}/extras/AudioPluginHost/AudioPluginHost_artefacts/AudioPluginHost"
do
  if [[ -x "${candidate}" ]]; then
    HOST_BIN="${candidate}"
    break
  fi
done

if [[ -z "${HOST_BIN}" ]]; then
  echo "Could not find AudioPluginHost binary after build." >&2
  exit 1
fi

PLUGIN_PATH="${REPO_ROOT}/build/VST3/${BUILD_TYPE}/AegisReverb.vst3"
if [[ ! -d "${PLUGIN_PATH}" ]]; then
  PLUGIN_PATH="${HOME}/Library/Audio/Plug-Ins/VST3/AegisReverb.vst3"
fi

if [[ -d "${PLUGIN_PATH}" ]]; then
  GRAPH_FILE="${BUILD_DIR}/aegis-reverb.filtergraph"
  cat > "${GRAPH_FILE}" <<EOF
<FILTERGRAPH>
  <FILTER uid="1" x="20" y="120" useARA="0">
    <PLUGIN name="MIDI Input" format="Internal" file="MIDI Input"/>
  </FILTER>
  <FILTER uid="2" x="230" y="100" useARA="0">
    <PLUGIN name="Sine Wave Synth" format="Internal" file="Sine Wave Synth"/>
  </FILTER>
  <FILTER uid="3" x="440" y="100" useARA="0" uiopen_Normal="1" uiLastX_Normal="640" uiLastY_Normal="140">
    <PLUGIN name="AegisReverb" format="VST3" category="Fx" manufacturer="AegisAudio" version="1.0.0" file="${PLUGIN_PATH}" uniqueId="7147548d" isInstrument="0" fileTime="0" infoUpdateTime="0" numInputs="2" numOutputs="2" isShell="0" hasARAExtension="0" uid="1e6e545c"/>
  </FILTER>
  <FILTER uid="4" x="650" y="120" useARA="0">
    <PLUGIN name="Audio Output" format="Internal" file="Audio Output"/>
  </FILTER>
  <CONNECTION srcFilter="1" srcChannel="4096" dstFilter="2" dstChannel="4096"/>
  <CONNECTION srcFilter="2" srcChannel="0" dstFilter="3" dstChannel="0"/>
  <CONNECTION srcFilter="2" srcChannel="1" dstFilter="3" dstChannel="1"/>
  <CONNECTION srcFilter="3" srcChannel="0" dstFilter="4" dstChannel="0"/>
  <CONNECTION srcFilter="3" srcChannel="1" dstFilter="4" dstChannel="1"/>
</FILTERGRAPH>
EOF
  echo "Launching AudioPluginHost with pre-wired graph..."
  echo "  Host: ${HOST_BIN}"
  echo "  Graph: ${GRAPH_FILE}"
  echo "  Plugin: ${PLUGIN_PATH}"
  cd "${REPO_ROOT}"
  exec "${HOST_BIN}" "${GRAPH_FILE}"
else
  echo "Launching AudioPluginHost (plugin not built/installed yet)..."
  echo "  Host: ${HOST_BIN}"
  exec "${HOST_BIN}"
fi
