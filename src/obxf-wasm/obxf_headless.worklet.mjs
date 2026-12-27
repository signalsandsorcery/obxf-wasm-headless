// OB-Xf Headless WebAssembly engine: AudioWorklet registration (GPL-3.0-or-later)
// Added by Signals & Sorcery.
// Independent headless WebAssembly port not affiliated with or endorsed by Surge Synth Team or Oberheim.
//
// Load this with audioWorklet.addModule() before the host's processor module.
// Registers the Emscripten factory in globalThis.webInstruments["obxf-wasm"].
// Corresponding Source: wasm_synth_source_info().
import createObxfHeadless from "./obxf_headless.mjs";

if (typeof globalThis.performance === "undefined" || typeof globalThis.performance?.now !== "function") {
  const start = Date.now();
  Object.defineProperty(globalThis, "performance", {
    value: { now: () => Date.now() - start, timeOrigin: start },
    configurable: true,
    writable: true,
  });
}
if (typeof globalThis.crypto?.getRandomValues !== "function") {
  Object.defineProperty(globalThis, "crypto", {
    value: {
      getRandomValues(view) {
        const bytes = new Uint8Array(view.buffer, view.byteOffset, view.byteLength);
        for (let i = 0; i < bytes.length; i++) bytes[i] = (Math.random() * 256) | 0;
        return view;
      },
    },
    configurable: true,
    writable: true,
  });
}

const registry = (globalThis.webInstruments ??= {});
registry["obxf-wasm"] = {
  abi: 0x46574901, // WEB_INSTRUMENT_ABI_V1
  kind: "emscripten",
  license: "GPL-3.0-or-later",
  create: createObxfHeadless,
};
