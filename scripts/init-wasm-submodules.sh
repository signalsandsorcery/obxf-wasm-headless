#!/usr/bin/env bash
# Selective submodule initializer for headless WebAssembly builds of OB-Xf.
# Initializes only the pure C++ DSP / parameter metadata dependencies,
# skipping JUCE, CLAP/VST wrappers, Melatonin Inspector, and pybind11.
#
# Released under GPL-3.0-or-later.

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${ROOT_DIR}"

WASM_SUBMODULES=(
  "libs/simde"
  "libs/fmt"
  "libs/sst/sst-cpputils"
  "libs/sst/sst-basic-blocks"
)

echo "Initializing ${#WASM_SUBMODULES[@]} headless OB-Xf DSP submodules (zero JUCE)..."
git submodule update --init --depth 1 "${WASM_SUBMODULES[@]}"
echo "Selective submodule initialization complete."
