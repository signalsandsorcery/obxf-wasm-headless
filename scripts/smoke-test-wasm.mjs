#!/usr/bin/env node
/**
 * Headless OB-Xf WebAssembly Smoke Test & Quantum Benchmark
 *
 * Verifies:
 *  - Worklet registry entry globalThis.webInstruments["obxf-wasm"] (ABI 0x46574901)
 *  - Synth instantiation and block size (32 stereo frames = 4x per 128-frame Web Audio quantum)
 *  - wasm_synth_source_info() GPL-3.0-or-later Corresponding Source string
 *  - Asset staging relative-path safety checks
 *  - Loading real factory .fxp patches across all 8 canonical roles (pad, brass, bass, lead, keys, chord, pluck, fx)
 *  - Loading raw UTF-8 <OB-Xf> XML preset bytes
 *  - Polyphonic chord rendering, zero NaN / Inf samples, non-zero finite stereo RMS
 *  - 8-voice polyphonic render time < 10% of 128-frame Web Audio quantum budget (2.67 ms @ 48 kHz)
 */

import fs from "node:fs";
import path from "node:path";
import { performance } from "node:perf_hooks";
import { fileURLToPath, pathToFileURL } from "node:url";

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);
const ROOT = path.resolve(__dirname, "..");

const WASM_JS =
  process.env.OBXF_WASM_JS ||
  path.join(ROOT, "build-wasm", "src", "obxf-wasm", "obxf_headless.mjs");
const PATCHES_ROOT = path.join(
  ROOT,
  "assets",
  "installer",
  "Surge Synth Team",
  "OB-Xf",
  "Patches"
);

const SAMPLE_RATE = 48000;
const QUANTUM_FRAMES = 128;
const BUDGET_MS = (QUANTUM_FRAMES / SAMPLE_RATE) * 1000; // 2.6667 ms

const TEST_PATCHES = [
  "Pads/Sun Ray.fxp",
  "Strings/Uneasy Strings.fxp",
  "Brass/Trumpet.fxp",
  "Brass/Brass Section Chords.fxp",
  "Basses/Picked Bass.fxp",
  "Leads/Pulsapart.fxp",
  "Keys/Accordion 3.fxp",
  "Organs/Klassika.fxp",
  "Plucks/Acidisillification.fxp",
  "Atmospheres/Vibrores.fxp",
  "Soundscapes/Clicky.fxp",
];

function allocCString(Module, str) {
  const len = Module.lengthBytesUTF8(str) + 1;
  const ptr = Module._malloc(len);
  Module.stringToUTF8(str, ptr, len);
  return ptr;
}

function loadPresetBytes(Module, synth, bytes) {
  const bufPtr = Module._malloc(bytes.length);
  Module.HEAPU8.set(bytes, bufPtr);
  const ok = Module._wasm_synth_load_preset(synth, bufPtr, bytes.length);
  Module._free(bufPtr);
  return Boolean(ok);
}

function renderAndMeasure(Module, synth, outLPtr, outRPtr, blockSize, notes, numQuanta = 375) {
  const subBlocksPerQuantum = QUANTUM_FRAMES / blockSize;
  let sumSqL = 0;
  let sumSqR = 0;
  let peak = 0;
  let badSamples = 0;
  let totalFrames = 0;

  for (let i = 0; i < notes.length; i++) {
    Module._wasm_synth_midi_event(synth, 0x90, notes[i], 100 - (i % 4) * 3);
  }

  const releaseQuantum = Math.floor(numQuanta * 0.7);
  const t0 = performance.now();
  for (let q = 0; q < numQuanta; q++) {
    if (q === Math.floor(numQuanta * 0.35)) {
      Module._wasm_synth_midi_event(synth, 0xb0, 1, 64); // Mod wheel
    }
    if (q === Math.floor(numQuanta * 0.5)) {
      Module._wasm_synth_midi_event(synth, 0xb0, 1, 0);
    }
    if (q === releaseQuantum) {
      for (const n of notes) {
        Module._wasm_synth_midi_event(synth, 0x80, n, 0);
      }
    }

    for (let s = 0; s < subBlocksPerQuantum; s++) {
      Module._wasm_synth_process_32(synth, outLPtr, outRPtr);
      const lIdx = outLPtr >> 2;
      const rIdx = outRPtr >> 2;
      for (let i = 0; i < blockSize; i++) {
        const l = Module.HEAPF32[lIdx + i];
        const r = Module.HEAPF32[rIdx + i];
        if (!Number.isFinite(l) || !Number.isFinite(r)) {
          badSamples++;
        } else {
          sumSqL += l * l;
          sumSqR += r * r;
          const a = Math.max(Math.abs(l), Math.abs(r));
          if (a > peak) peak = a;
        }
        totalFrames++;
      }
    }
  }
  const elapsedMs = performance.now() - t0;

  return {
    rmsL: Math.sqrt(sumSqL / totalFrames),
    rmsR: Math.sqrt(sumSqR / totalFrames),
    peak,
    badSamples,
    msPerQuantum: elapsedMs / numQuanta,
    elapsedMs,
  };
}

async function main() {
  const workletPath = path.join(path.dirname(WASM_JS), "obxf_headless.worklet.mjs");
  await import(pathToFileURL(workletPath).href);
  const reg = globalThis.webInstruments?.["obxf-wasm"];
  if (!reg || reg.abi !== 0x46574901 || reg.kind !== "emscripten" || reg.license !== "GPL-3.0-or-later") {
    throw new Error(`Worklet registration check failed for obxf-wasm: ${JSON.stringify(reg)}`);
  }
  console.log(`Verified worklet registry: globalThis.webInstruments["obxf-wasm"] (ABI 0x${reg.abi.toString(16)})`);

  console.log(`Loading Wasm module: ${WASM_JS}`);
  const Module = await reg.create();

  const blockSize = Module._wasm_synth_get_block_size();
  if (blockSize !== 32) {
    throw new Error(`Expected BLOCK_SIZE=32, got ${blockSize}`);
  }
  console.log(`Verified BLOCK_SIZE=${blockSize} (4 ticks per 128-frame Web Audio quantum)`);

  const sourceInfo = Module.UTF8ToString(Module._wasm_synth_source_info());
  console.log(`Source info: ${sourceInfo}`);
  if (!sourceInfo.startsWith("GPL-3.0-or-later https://github.com/signalsandsorcery/obxf-wasm-headless ")) {
    throw new Error(`Unexpected wasm_synth_source_info(): ${sourceInfo}`);
  }

  // Verify safe vs unsafe relative asset path validation
  {
    const badPtr = allocCString(Module, "../escape.bin");
    const goodPtr = allocCString(Module, "safe/test.bin");
    const dataPtr = Module._malloc(4);
    const badOk = Module._wasm_synth_stage_asset(badPtr, dataPtr, 4);
    const goodOk = Module._wasm_synth_stage_asset(goodPtr, dataPtr, 4);
    Module._free(dataPtr);
    Module._free(goodPtr);
    Module._free(badPtr);
    if (badOk || !goodOk) {
      throw new Error(`Asset staging validation failed: badOk=${badOk}, goodOk=${goodOk}`);
    }
  }

  const synth = Module._wasm_synth_create(SAMPLE_RATE);
  if (!synth) {
    throw new Error("wasm_synth_create returned null");
  }
  Module._wasm_synth_refresh_assets(synth);
  Module._wasm_synth_set_polyphony(synth, 16);

  const outLPtr = Module._malloc(blockSize * 4);
  const outRPtr = Module._malloc(blockSize * 4);
  let failures = 0;

  // 1. Test default Init patch
  {
    const res = renderAndMeasure(Module, synth, outLPtr, outRPtr, blockSize, [60, 64, 67]);
    const ok = res.badSamples === 0 && (res.rmsL > 1e-4 || res.rmsR > 1e-4);
    console.log(
      `[Init Patch] ok=${ok} rmsL=${res.rmsL.toFixed(4)} rmsR=${res.rmsR.toFixed(4)} ` +
      `peak=${res.peak.toFixed(4)} bad=${res.badSamples} ` +
      `avg=${res.msPerQuantum.toFixed(4)}ms/128f (budget ${BUDGET_MS.toFixed(2)}ms)`
    );
    if (!ok) failures++;
  }

  // 2. Test real factory .fxp presets (discovering fallbacks dynamically if any filename differs)
  for (const relPatch of TEST_PATCHES) {
    let absPatch = path.join(PATCHES_ROOT, relPatch);
    if (!fs.existsSync(absPatch)) {
      const folderDir = path.join(PATCHES_ROOT, path.dirname(relPatch));
      const candidates = fs.existsSync(folderDir)
        ? fs.readdirSync(folderDir).filter((f) => f.endsWith(".fxp")).sort()
        : [];
      if (candidates.length > 0) {
        absPatch = path.join(folderDir, candidates[0]);
      }
    }
    const bytes = fs.readFileSync(absPatch);
    const loaded = loadPresetBytes(Module, synth, bytes);
    if (!loaded) {
      const errMsg = Module.UTF8ToString(Module._wasm_synth_last_error());
      console.error(`[FAIL] Could not load preset ${absPatch}: ${errMsg}`);
      failures++;
      continue;
    }
    Module._wasm_synth_set_polyphony(synth, 16);
    const res = renderAndMeasure(Module, synth, outLPtr, outRPtr, blockSize, [48, 60, 64, 67]);
    const ok = res.badSamples === 0 && (res.rmsL > 1e-4 || res.rmsR > 1e-4);
    console.log(
      `[${path.relative(PATCHES_ROOT, absPatch)}] ok=${ok} rmsL=${res.rmsL.toFixed(4)} ` +
      `rmsR=${res.rmsR.toFixed(4)} peak=${res.peak.toFixed(4)} bad=${res.badSamples} ` +
      `avg=${res.msPerQuantum.toFixed(4)}ms/128f`
    );
    if (!ok) failures++;
  }

  // 3. Test loading plain UTF-8 <OB-Xf .../> XML directly
  {
    const rawXml = Buffer.from(
      `<?xml version="1.0" encoding="UTF-8"?>` +
      `<OB-Xf ob-xf_version="2025-12-13" voiceCount="32" Volume="0.6" Polyphony="0.5" ` +
      `Osc1SawWave="1.0" Osc2SawWave="1.0" Osc2Detune="0.25" Osc1Mix="1.0" Osc2Mix="0.8" ` +
      `FilterCutoff="0.72" FilterResonance="0.25" FilterEnvAmount="0.35" ` +
      `AmpEnvAttack="0.02" AmpEnvDecay="0.3" AmpEnvSustain="0.8" AmpEnvRelease="0.25">` +
      `<VoiceMatrix><row idx="0" source="Strike" target="FilterCutoff" depth="0.25"/></VoiceMatrix>` +
      `</OB-Xf>`,
      "utf8"
    );
    const okLoad = loadPresetBytes(Module, synth, rawXml);
    const res = renderAndMeasure(Module, synth, outLPtr, outRPtr, blockSize, [60, 64, 67, 71], 200);
    const ok = okLoad && res.badSamples === 0 && res.rmsL > 1e-4 && res.rmsR > 1e-4;
    console.log(`[Raw UTF-8 XML] ok=${ok} rmsL=${res.rmsL.toFixed(4)} rmsR=${res.rmsR.toFixed(4)}`);
    if (!ok) failures++;
  }

  // 4. 8-voice polyphonic quantum budget benchmark (<10% of 2.67 ms budget @ 48 kHz)
  {
    const benchBytes = fs.readFileSync(path.join(PATCHES_ROOT, "Brass", "Trumpet.fxp"));
    loadPresetBytes(Module, synth, benchBytes);
    Module._wasm_synth_set_polyphony(synth, 16);
    const bench8 = renderAndMeasure(
      Module,
      synth,
      outLPtr,
      outRPtr,
      blockSize,
      [48, 52, 55, 59, 60, 64, 67, 71],
      750
    );
    const pct8 = (bench8.msPerQuantum / BUDGET_MS) * 100;
    console.log(
      `[8-Voice Benchmark] avg=${bench8.msPerQuantum.toFixed(4)}ms/128f ` +
      `(${pct8.toFixed(2)}% of ${BUDGET_MS.toFixed(2)}ms budget, ${(BUDGET_MS / bench8.msPerQuantum).toFixed(1)}x realtime)`
    );
    if (bench8.badSamples > 0 || bench8.rmsL <= 1e-4 || pct8 >= 10.0) {
      console.error(`[FAIL] 8-voice benchmark exceeded 10% quantum budget or produced invalid audio: ${pct8.toFixed(2)}%`);
      failures++;
    }
  }

  Module._free(outLPtr);
  Module._free(outRPtr);
  Module._wasm_synth_destroy(synth);

  if (failures > 0) {
    console.error(`\nSmoke test FAILED with ${failures} error(s).`);
    process.exit(1);
  }
  console.log("\nAll OB-Xf headless Wasm smoke tests PASSED.");
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
