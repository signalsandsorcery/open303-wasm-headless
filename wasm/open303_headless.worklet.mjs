// Headless Open303 WebAssembly engine: AudioWorklet registration (MIT License)
// Upstream DSP Copyright (c) 2009 Robin Schmidt (MIT License).
// Independent headless WebAssembly port, not affiliated with or endorsed by Robin Schmidt.
//
// Load this with audioWorklet.addModule() before the host's processor module. It registers
// the Emscripten factory in globalThis.webInstruments["open303-wasm"].
import createOpen303Headless from "./open303_headless.mjs";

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
registry["open303-wasm"] = {
  abi: 0x46574901, // WEB_INSTRUMENT_ABI_V1
  kind: "emscripten",
  license: "MIT",
  create: createOpen303Headless,
};
