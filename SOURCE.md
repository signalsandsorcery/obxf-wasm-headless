# Corresponding Source — `obxf-wasm-headless`

This repository contains the complete Corresponding Source for `obxf_headless.wasm`,
`obxf_headless.mjs`, and `obxf_headless.worklet.mjs`, distributed under the
**GNU General Public License v3 or later (`GPL-3.0-or-later`)** (see [`LICENSE`](LICENSE)).

- **Upstream project:** [OB-Xf](https://github.com/surge-synthesizer/OB-Xf) (Copyright 2013–2025 Vadim Filatov, Surge Synth Team, and contributors)
- **Headless WebAssembly port:** [signalsandsorcery/obxf-wasm-headless](https://github.com/signalsandsorcery/obxf-wasm-headless) (Copyright 2026 Signals & Sorcery contributors)
- **Factory presets:** Located under `assets/installer/Surge Synth Team/OB-Xf/Patches`, carrying explicit `CC0` / `CC0 / Public Domain` metadata inside each `.fxp` file.

Independent headless WebAssembly port not affiliated with or endorsed by Surge Synth Team or Oberheim.

## Rebuilding from Source

At runtime, `wasm_synth_source_info()` returns the exact license, repository URL, and git commit hash
from which a compiled `obxf_headless.wasm` binary was produced. To rebuild:

```bash
./scripts/init-wasm-submodules.sh
source /path/to/emsdk/emsdk_env.sh
./scripts/build-wasm.sh
python3 scripts/build_preset_manifest.py
node scripts/smoke-test-wasm.mjs
./scripts/package-web-release.sh 0.1.0
```
