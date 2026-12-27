#!/usr/bin/env node
/**
 * Headless Open303 WebAssembly Smoke Test & Quantum Benchmark
 *
 * Upstream DSP Copyright (c) 2009 Robin Schmidt (MIT License).
 *
 * Verifies:
 *  - AudioWorklet registry contract (globalThis.webInstruments["open303-wasm"], abi 0x46574901)
 *  - wasm_synth_source_info() MIT attribution & repository URL
 *  - Safe asset staging & rejection of unsafe traversal paths
 *  - Normal notes (vel <= 100), overlapping 303 slide/legato notes, and high-velocity
 *    accent notes (vel > 100 producing boosted accent energy vs normal velocity)
 *  - CC74 Cutoff, CC71 Resonance, and Pitch Bend modulation
 *  - Loading presets across all 5 acid categories, finite non-silent stereo RMS, zero NaNs
 *  - Realtime render benchmark (< 10% of 2.67 ms @ 48 kHz quantum budget)
 */

import fs from "node:fs";
import path from "node:path";
import { performance } from "node:perf_hooks";
import { fileURLToPath, pathToFileURL } from "node:url";

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);
const ROOT = path.resolve(__dirname, "..");

const WASM_JS = process.env.OPEN303_WASM_JS ||
  path.join(ROOT, "build-wasm", "open303_headless.mjs");
const WORKLET_JS = path.join(path.dirname(WASM_JS), "open303_headless.worklet.mjs");
const PRESETS_DIR = path.join(ROOT, "presets");
const MANIFEST_PATH = path.join(PRESETS_DIR, "preset-manifest.json");

const SAMPLE_RATE = 48000;
const QUANTUM_FRAMES = 128;
const BUDGET_MS = (QUANTUM_FRAMES / SAMPLE_RATE) * 1000; // 2.6667 ms

const TEST_PRESETS = [
  "acid-classic/phuture-1987-saw.json",
  "acid-classic/silver-box-hollow-square.json",
  "squelch-resonance/liquid-squelch-lead.json",
  "squelch-resonance/wet-bandpass-squelch.json",
  "deep-sub-303/subterranean-dub-303.json",
  "deep-sub-303/warm-round-square-sub.json",
  "overdriven-acid/rave-distortion-screamer.json",
  "overdriven-acid/hard-acid-pedal-crunch.json",
  "acid-arp-pluck/snappy-acid-pluck.json",
  "acid-arp-pluck/fast-trance-303-arp.json",
];

function allocCString(Module, str) {
  const len = Module.lengthBytesUTF8(str) + 1;
  const ptr = Module._malloc(len);
  Module.stringToUTF8(str, ptr, len);
  return ptr;
}

function stageBytes(Module, relPath, bytes) {
  const pathPtr = allocCString(Module, relPath);
  const bufPtr = Module._malloc(Math.max(1, bytes.length));
  if (bytes.length > 0) {
    Module.HEAPU8.set(bytes, bufPtr);
  }
  const ok = Module._wasm_synth_stage_asset(pathPtr, bufPtr, bytes.length);
  Module._free(bufPtr);
  Module._free(pathPtr);
  return Boolean(ok);
}

function loadPresetFile(Module, synth, absPath) {
  const bytes = fs.readFileSync(absPath);
  const bufPtr = Module._malloc(bytes.length);
  Module.HEAPU8.set(bytes, bufPtr);
  const ok = Module._wasm_synth_load_preset(synth, bufPtr, bytes.length);
  Module._free(bufPtr);
  return Boolean(ok);
}

function renderQuanta(Module, synth, outLPtr, outRPtr, blockSize, numQuanta, onQuantum) {
  const subBlocksPerQuantum = QUANTUM_FRAMES / blockSize;
  let sumSqL = 0;
  let sumSqR = 0;
  let peak = 0;
  let badSamples = 0;
  let totalFrames = 0;

  const t0 = performance.now();
  for (let q = 0; q < numQuanta; q++) {
    if (onQuantum) onQuantum(q);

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
  };
}

function renderAcidPhrase(Module, synth, outLPtr, outRPtr, blockSize, numQuanta = 375) {
  return renderQuanta(Module, synth, outLPtr, outRPtr, blockSize, numQuanta, (q) => {
    if (q === 0) {
      // Normal note C2 (vel 90 <= 100 -> unaccented)
      Module._wasm_synth_midi_event(synth, 0x90, 36, 90);
    } else if (q === 60) {
      // Overlapping slide note up to C3 with Accent (vel 120 > 100 -> accented slide!)
      Module._wasm_synth_midi_event(synth, 0x90, 48, 120);
    } else if (q === 110) {
      // Release C2 while holding C3, sweep CC74 cutoff & CC71 resonance
      Module._wasm_synth_midi_event(synth, 0x80, 36, 0);
      Module._wasm_synth_midi_event(synth, 0xb0, 74, 92);
      Module._wasm_synth_midi_event(synth, 0xb0, 71, 84);
    } else if (q === 160) {
      // Overlapping slide to G2 + pitch bend
      Module._wasm_synth_midi_event(synth, 0x90, 43, 95);
      Module._wasm_synth_midi_event(synth, 0x80, 48, 0);
      Module._wasm_synth_midi_event(synth, 0xe0, 0x00, 0x48);
    } else if (q === 260) {
      Module._wasm_synth_midi_event(synth, 0x80, 43, 0);
      Module._wasm_synth_midi_event(synth, 0xe0, 0x00, 0x40);
    }
  });
}

async function main() {
  console.log(`Loading worklet registration: ${WORKLET_JS}`);
  await import(pathToFileURL(WORKLET_JS).href);
  const reg = globalThis.webInstruments?.["open303-wasm"];
  if (!reg || reg.abi !== 0x46574901 || reg.license !== "MIT" || typeof reg.create !== "function") {
    throw new Error(`Invalid globalThis.webInstruments["open303-wasm"] registration: ${JSON.stringify(reg)}`);
  }
  console.log(`Verified worklet registry: id="open303-wasm", abi=0x${reg.abi.toString(16)}, license="${reg.license}"`);

  const Module = await reg.create();

  const sourceInfo = Module.UTF8ToString(Module._wasm_synth_source_info());
  console.log(`wasm_synth_source_info(): "${sourceInfo}"`);
  if (!sourceInfo.startsWith("MIT https://github.com/signalsandsorcery/open303-wasm-headless ")) {
    throw new Error(`Unexpected wasm_synth_source_info(): ${sourceInfo}`);
  }

  const blockSize = Module._wasm_synth_get_block_size();
  if (blockSize < 1 || blockSize > 128 || QUANTUM_FRAMES % blockSize !== 0) {
    throw new Error(`Unexpected block size: ${blockSize}`);
  }
  console.log(`Verified BLOCK_SIZE=${blockSize} (${QUANTUM_FRAMES / blockSize} blocks per 128-frame quantum)`);

  if (!stageBytes(Module, "tuning/default.scl", new Uint8Array([1, 2, 3]))) {
    throw new Error("Expected safe relative asset path to succeed");
  }
  if (stageBytes(Module, "../escape.scl", new Uint8Array([1]))) {
    throw new Error("Expected '../escape.scl' asset path to be rejected");
  }

  const manifest = JSON.parse(fs.readFileSync(MANIFEST_PATH, "utf8"));
  if (manifest.schemaVersion !== 1 || manifest.presets.length !== 32) {
    throw new Error(`Expected Schema-v1 manifest with 32 presets, got ${manifest.presets?.length}`);
  }
  console.log(`Verified preset-manifest.json: schemaVersion=1, totalPresets=${manifest.presets.length}`);

  const synth = Module._wasm_synth_create(SAMPLE_RATE);
  if (!synth) {
    throw new Error("wasm_synth_create returned 0");
  }
  Module._wasm_synth_refresh_assets(synth);
  Module._wasm_synth_set_polyphony(synth, 16);

  const outLPtr = Module._malloc(blockSize * 4);
  const outRPtr = Module._malloc(blockSize * 4);

  let failures = 0;

  // 1. Verify Normal Note vs Overlapping Slide vs Velocity > 100 Accent behavior explicitly
  {
    loadPresetFile(Module, synth, path.join(PRESETS_DIR, "acid-classic/phuture-1987-saw.json"));
    const normalRes = renderQuanta(Module, synth, outLPtr, outRPtr, blockSize, 120, (q) => {
      if (q === 0) Module._wasm_synth_midi_event(synth, 0x90, 36, 100); // vel=100 -> unaccented
      if (q === 90) Module._wasm_synth_midi_event(synth, 0x80, 36, 0);
    });

    loadPresetFile(Module, synth, path.join(PRESETS_DIR, "acid-classic/phuture-1987-saw.json"));
    const accentRes = renderQuanta(Module, synth, outLPtr, outRPtr, blockSize, 120, (q) => {
      if (q === 0) Module._wasm_synth_midi_event(synth, 0x90, 36, 122); // vel>100 -> accented!
      if (q === 90) Module._wasm_synth_midi_event(synth, 0x80, 36, 0);
    });

    loadPresetFile(Module, synth, path.join(PRESETS_DIR, "acid-classic/phuture-1987-saw.json"));
    const slideRes = renderQuanta(Module, synth, outLPtr, outRPtr, blockSize, 150, (q) => {
      if (q === 0) Module._wasm_synth_midi_event(synth, 0x90, 36, 95);
      if (q === 50) Module._wasm_synth_midi_event(synth, 0x90, 48, 118); // overlapping legato slide + accent
      if (q === 100) Module._wasm_synth_midi_event(synth, 0x80, 36, 0);
      if (q === 130) Module._wasm_synth_midi_event(synth, 0x80, 48, 0);
    });

    const accentBoostOk = accentRes.rmsL > normalRes.rmsL * 1.15;
    const articulationOk =
      normalRes.badSamples === 0 && normalRes.rmsL > 1e-3 &&
      accentRes.badSamples === 0 && accentBoostOk &&
      slideRes.badSamples === 0 && slideRes.rmsL > 1e-3 && slideRes.rmsR > 1e-3;
    console.log(
      `[303 Articulation] ok=${articulationOk} normalRms=${normalRes.rmsL.toFixed(4)} ` +
      `accentRms=${accentRes.rmsL.toFixed(4)} (+${(((accentRes.rmsL / normalRes.rmsL) - 1) * 100).toFixed(1)}%) ` +
      `slideRmsL=${slideRes.rmsL.toFixed(4)} slideRmsR=${slideRes.rmsR.toFixed(4)}`
    );
    if (!articulationOk) failures++;
  }

  // 2. Test diverse presets across all 5 categories with acid slide/accent/CC phrases
  for (const relPath of TEST_PRESETS) {
    const absPath = path.join(PRESETS_DIR, relPath);
    if (!loadPresetFile(Module, synth, absPath)) {
      const errMsg = Module.UTF8ToString(Module._wasm_synth_last_error());
      console.error(`[FAIL] Could not load preset ${relPath}: ${errMsg}`);
      failures++;
      continue;
    }
    const res = renderAcidPhrase(Module, synth, outLPtr, outRPtr, blockSize);
    const ok = res.badSamples === 0 && res.rmsL > 1e-4 && res.rmsR > 1e-4;
    console.log(
      `[${relPath}] ok=${ok} rmsL=${res.rmsL.toFixed(4)} rmsR=${res.rmsR.toFixed(4)} ` +
      `peak=${res.peak.toFixed(4)} bad=${res.badSamples} avg=${res.msPerQuantum.toFixed(4)}ms/128f`
    );
    if (!ok) failures++;
  }

  // 3. Dedicated 48 kHz realtime benchmark (2 seconds = 750 quanta)
  {
    loadPresetFile(Module, synth, path.join(PRESETS_DIR, "overdriven-acid/rave-distortion-screamer.json"));
    const bench = renderAcidPhrase(Module, synth, outLPtr, outRPtr, blockSize, 750);
    const pctBudget = (bench.msPerQuantum / BUDGET_MS) * 100;
    const speedOk = bench.badSamples === 0 && pctBudget < 10.0;
    console.log(
      `\n[Open303 48kHz Benchmark] ok=${speedOk} avg=${bench.msPerQuantum.toFixed(4)}ms/128f ` +
      `(${pctBudget.toFixed(2)}% of ${BUDGET_MS.toFixed(2)}ms quantum budget, ${(BUDGET_MS / bench.msPerQuantum).toFixed(1)}x realtime)`
    );
    if (!speedOk) failures++;
  }

  Module._free(outLPtr);
  Module._free(outRPtr);
  Module._wasm_synth_destroy(synth);

  if (failures > 0) {
    console.error(`\nSmoke test FAILED with ${failures} error(s).`);
    process.exit(1);
  }
  console.log("\nAll Open303 Wasm smoke tests and benchmarks PASSED.");
}

main().catch((err) => {
  console.error(err);
  process.exit(1);
});
