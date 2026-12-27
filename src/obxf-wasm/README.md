# OB-Xf Headless WebAssembly Engine

A headless (zero-UI, zero-JUCE) WebAssembly build of the [OB-Xf](https://github.com/surge-synthesizer/OB-Xf)
`SynthEngine` analog polysynth DSP engine, maintained by Signals & Sorcery behind
`WEB_INSTRUMENT_ABI_V1` (`0x46574901`).

> **License & Attribution.** This is a modified fork of
> [OB-Xf](https://github.com/surge-synthesizer/OB-Xf) (originally derived from OB-Xd by
> Vadim Filatov, continued by Surge Synth Team contributors) and is distributed under the
> **GNU General Public License v3 or later (`GPL-3.0-or-later`)** (see [`LICENSE`](../../LICENSE)
> and [`SOURCE.md`](../../SOURCE.md)).
>
> **Non-Affiliation Notice.** Independent headless WebAssembly port not affiliated with or
> endorsed by Surge Synth Team or Oberheim.

## Build & Verify

```bash
./scripts/init-wasm-submodules.sh     # initializes only fmt, simde, sst-cpputils, sst-basic-blocks (skips JUCE)
source /path/to/emsdk/emsdk_env.sh
./scripts/build-wasm.sh               # -> build-wasm/src/obxf-wasm/obxf_headless.{mjs,wasm,worklet.mjs}
python3 scripts/build_preset_manifest.py
node scripts/smoke-test-wasm.mjs
```

Build outputs in `build-wasm/src/obxf-wasm/`:
- `obxf_headless.wasm` — Pure C++20 4-voice-wide SIMD128 (`simde`) virtual-analog DSP module (fixed 32 MB heap, `ALLOW_MEMORY_GROWTH=0`, zero `libs/JUCE` code compiled).
- `obxf_headless.mjs` — ES module factory (`createObxfHeadless`).
- `obxf_headless.worklet.mjs` — `AudioWorkletGlobalScope` registration under `globalThis.webInstruments["obxf-wasm"]`.

## `WEB_INSTRUMENT_ABI_V1` Exports

| Export | Signature | Description |
|---|---|---|
| `wasm_synth_get_block_size` | `() -> i32` | Returns `32` (`Voice::blockSize`; 4 calls per 128-frame Web Audio quantum). |
| `wasm_synth_create` | `(sample_rate: f32) -> handle` | Creates a `SynthEngine` instance initialized to the default patch. |
| `wasm_synth_destroy` | `(handle)` | Destroys the instance. |
| `wasm_synth_stage_asset` | `(rel_path, bytes, len) -> i32` | Validates safe relative path and stages asset bytes. |
| `wasm_synth_refresh_assets` | `(handle)` | Asset refresh hook. |
| `wasm_synth_set_polyphony` | `(handle, voices)` | Sets voice limit (`1..32`). |
| `wasm_synth_load_preset` | `(handle, bytes, len) -> i32` | Loads OB-Xf `.fxp` (`CcnK`/`FPCh` + `VC2!` XML), `.fxb`, or UTF-8 `<OB-Xf>` XML. |
| `wasm_synth_midi_event` | `(handle, status, d1, d2)` | Delivers Note On/Off, Mod Wheel, Sustain, MPE Slide/Pressure, Pitch Bend. |
| `wasm_synth_process_32` | `(handle, out_l, out_r)` | Renders 32 stereo `f32` frames into module memory. |
| `wasm_synth_last_error` | `() -> ptr` | Last error message, or `""`. |
| `wasm_synth_source_info` | `() -> ptr` | `"GPL-3.0-or-later https://github.com/signalsandsorcery/obxf-wasm-headless <commit>"`. |

## Preset Manifest & Web Release Bundle

- `scripts/build_preset_manifest.py` — Scans `assets/installer/Surge Synth Team/OB-Xf/Patches`,
  parses the `.fxp` `VC2!` binary XML metadata, excludes any preset lacking an explicit open/CC0
  license tag, maps categories to canonical roles (`pad`, `brass`, `bass`, `lead`, `keys`, `chord`,
  `pluck`, `fx`), and emits Schema-v1 `preset-manifest.json`.
- `scripts/package-web-release.sh <version>` — Packages `plugins/`, `patches/`, `LICENSE`,
  `SOURCE.md`, and `SHA256SUMS` into `dist-web/obxf-web-<version>.tar.gz`.
