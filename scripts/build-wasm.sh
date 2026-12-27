#!/usr/bin/env bash
# Reproducible Emscripten build script for headless OB-Xf WebAssembly (zero JUCE).
# Derived from OB-Xf (GPL-3.0-or-later).

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-${ROOT_DIR}/build-wasm}"

if [ ! -f "${ROOT_DIR}/libs/sst/sst-basic-blocks/CMakeLists.txt" ]; then
  "${ROOT_DIR}/scripts/init-wasm-submodules.sh"
fi

if ! command -v emcmake >/dev/null 2>&1; then
  EMSDK_ROOT="${EMSDK:-${HOME}/emsdk}"
  if [ -f "${EMSDK_ROOT}/emsdk_env.sh" ]; then
    # shellcheck source=/dev/null
    EMSDK_QUIET=1 source "${EMSDK_ROOT}/emsdk_env.sh" >/dev/null
  else
    echo "Error: emcmake not found on PATH. Source emsdk_env.sh first." >&2
    exit 1
  fi
fi

COMMIT="$(git -C "${ROOT_DIR}" rev-parse HEAD 2>/dev/null || echo unknown)"

emcmake cmake -S "${ROOT_DIR}" -B "${BUILD_DIR}" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DOBXF_BUILD_WASM=ON \
  -DOBXF_WASM_SOURCE_COMMIT="${COMMIT}"

cmake --build "${BUILD_DIR}" --target obxf_headless -j"$(nproc)"
