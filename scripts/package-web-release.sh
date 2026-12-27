#!/usr/bin/env bash
# Packages the headless OB-Xf WebAssembly build and its CC0 factory presets as a web release bundle.
# Derived from OB-Xf (GPL-3.0-or-later).
#
#   scripts/package-web-release.sh <version> [out-dir]
#
# Unpacks to:
#   obxf-web-<version>/
#     plugins/   obxf_headless.mjs, obxf_headless.wasm, obxf_headless.worklet.mjs
#     patches/   preset-manifest.json and the factory .fxp files it lists
#     LICENSE    GPL-3.0-or-later
#     SOURCE.md  the exact source commit and how to rebuild it
#     SHA256SUMS every file above

set -euo pipefail

VERSION="${1:?usage: package-web-release.sh <version> [out-dir]}"
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
OUT_DIR="$(mkdir -p "${2:-${ROOT_DIR}/dist-web}" && cd "${2:-${ROOT_DIR}/dist-web}" && pwd)"
BUILD_DIR="${BUILD_DIR:-${ROOT_DIR}/build-wasm}"
WASM_DIR="${BUILD_DIR}/src/obxf-wasm"
DATA_DIR="${ROOT_DIR}/assets/installer/Surge Synth Team/OB-Xf/Patches"
NAME="obxf-web-${VERSION}"
STAGE="${OUT_DIR}/${NAME}"

for f in obxf_headless.mjs obxf_headless.wasm obxf_headless.worklet.mjs; do
  [ -f "${WASM_DIR}/${f}" ] || { echo "missing ${WASM_DIR}/${f}: run scripts/build-wasm.sh first" >&2; exit 1; }
done

rm -rf "${STAGE}"
mkdir -p "${STAGE}/plugins" "${STAGE}/patches"
cp "${WASM_DIR}"/obxf_headless.{mjs,wasm,worklet.mjs} "${STAGE}/plugins/"

python3 "${ROOT_DIR}/scripts/build_preset_manifest.py" --data-dir "${DATA_DIR}" --compact \
  --output "${STAGE}/patches/preset-manifest.json"

python3 - "${STAGE}/patches" "${DATA_DIR}" <<'EOF'
import hashlib, json, os, shutil, sys

dest, data = sys.argv[1], sys.argv[2]
with open(os.path.join(dest, "preset-manifest.json"), encoding="utf-8") as f:
    m = json.load(f)

files = {p["fxpPath"]: p["sha256"] for p in m["presets"]}
for rel, want in sorted(files.items()):
    if os.path.isabs(rel) or ".." in rel.split("/"):
        sys.exit(f"unsafe path in manifest: {rel}")
    src = os.path.join(data, rel)
    with open(src, "rb") as f:
        got = hashlib.sha256(f.read()).hexdigest()
    if got != want:
        sys.exit(f"hash mismatch for {rel}: manifest {want}, file {got}")
    out = os.path.join(dest, rel)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    shutil.copyfile(src, out)
print(f"copied {len(files)} files named by the manifest ({len(m['presets'])} presets)")
EOF

cp "${ROOT_DIR}/LICENSE" "${STAGE}/LICENSE"
COMMIT="$(git -C "${ROOT_DIR}" rev-parse HEAD 2>/dev/null || echo unknown)"
EMCC="$(emcc --version 2>/dev/null | head -1 || echo unknown)"
cat > "${STAGE}/SOURCE.md" <<EOF
# obxf-web ${VERSION}

A headless WebAssembly build of OB-Xf, modified by Signals & Sorcery, with the CC0 OB-Xf factory presets.
License: GPL-3.0-or-later (see LICENSE). Copyright Vadim Filatov, the Surge Synth Team, and contributors.
Independent headless WebAssembly port not affiliated with or endorsed by Surge Synth Team or Oberheim.

- Source: https://github.com/signalsandsorcery/obxf-wasm-headless/tree/${COMMIT}
- Commit: ${COMMIT}
- Compiler: ${EMCC}

Rebuild from that commit:

    ./scripts/init-wasm-submodules.sh
    ./scripts/build-wasm.sh
    ./scripts/package-web-release.sh ${VERSION}
EOF

(cd "${STAGE}" && find . -type f ! -name SHA256SUMS -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > SHA256SUMS)
tar --sort=name --owner=0 --group=0 --numeric-owner --mtime='@0' -C "${OUT_DIR}" -czf "${OUT_DIR}/${NAME}.tar.gz" "${NAME}"
(cd "${OUT_DIR}" && sha256sum "${NAME}.tar.gz" > "${NAME}.tar.gz.sha256")
echo "${OUT_DIR}/${NAME}.tar.gz"
