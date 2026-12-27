# Open303 Headless WebAssembly Engine (`open303-wasm`)

Independent headless WebAssembly port of **Open303** (`rosic::Open303`), exposing authentic TB-303 bass-line synthesis over `WEB_INSTRUMENT_ABI_V1` (`0x46574901`).

## License & Attribution

- Upstream DSP engine (`Source/DSPCode/`): **Copyright (c) 2009 Robin Schmidt, MIT License** (see [`License.txt`](../License.txt)).
- Headless WebAssembly C ABI wrapper & preset pipeline (`wasm/`, `scripts/`, `presets/`): **Copyright (c) 2026 Signals & Sorcery contributors, MIT License**.
- Pure C++ DSP build with zero JUCE and zero VST2 SDK dependencies. Not affiliated with or endorsed by Robin Schmidt.

## Features

- **Authentic 303 Acid Articulation**:
  - **Overlapping MIDI Notes = 303 Slide / Legato**: Holding one MIDI note while triggering the next engages `rosic::Open303`'s analog RC pitch slew (`slideTime`, default 60 ms) without retriggering the envelope.
  - **Velocity > 100 = 303 Accent**: Notes with MIDI velocity `101..127` trigger the TB-303 accent sweep capacitor circuit (`rc2` + accent decay + extra VCA punch); velocities `1..100` play unaccented notes.
  - **4x Internal Oversampling**: Bandlimited `MipMappedWaveTable` saw/square blend into `TeeBeeFilter` (`TB_303` diode ladder, `LP_18`, `LP_24`, and `BP` modes) with elliptic quarter-band anti-aliasing.
  - **Post-303 Overdrive & Bass-Safe Stereo Output**: Optional asymmetric acid distortion stage (`overdrive`) plus a bass-mono-safe (< 180 Hz centered) stereo micro-chorus (`stereoWidth`).
- **Fixed 16 MB WebAssembly heap** (`ALLOW_MEMORY_GROWTH=0`, `FILESYSTEM=0`) safe for synchronous instantiation inside `AudioWorkletGlobalScope`.
- **AudioWorklet registration**: `open303_headless.worklet.mjs` registers `globalThis.webInstruments["open303-wasm"]` with `abi: 0x46574901`.

## Build & Smoke Test

```bash
source /path/to/emsdk/emsdk_env.sh
python3 scripts/build_preset_manifest.py
./scripts/build-wasm.sh
node scripts/smoke-test-wasm.mjs
```

Build outputs in `build-wasm/`:
- `open303_headless.wasm`
- `open303_headless.mjs` (ES6 module factory `createOpen303Headless`)
- `open303_headless.worklet.mjs` (`globalThis.webInstruments["open303-wasm"]`)

## C ABI (`WEB_INSTRUMENT_ABI_V1` = `0x46574901`)

| Export | Signature | Description |
|---|---|---|
| `wasm_synth_get_block_size` | `() -> i32` | Returns `32` frames (4 blocks per 128-frame Web Audio quantum). |
| `wasm_synth_create` | `(sample_rate: f32) -> i32` | Creates an `Open303` engine configured at `sample_rate`. |
| `wasm_synth_destroy` | `(handle: i32)` | Frees the instance. |
| `wasm_synth_stage_asset` | `(rel_path, bytes, len) -> i32` | Validates relative path safety and stages bytes in memory. |
| `wasm_synth_refresh_assets` | `(handle: i32)` | No-op (Open303 generates mip-mapped wavetables procedurally). |
| `wasm_synth_set_polyphony` | `(handle: i32, voices: i32)` | Records host limit (Open303 is an authentic monophonic legato acid synth). |
| `wasm_synth_load_preset` | `(handle: i32, bytes, len) -> i32` | Unwraps optional 60-byte `.fxp` header and loads JSON 303 preset. |
| `wasm_synth_midi_event` | `(handle, status, d1, d2)` | Note On (`vel=0` as Off, `vel>100` as Accent, overlapping notes as Slide), Note Off, Pitch Bend, Cutoff (CC74), Resonance (CC71), EnvMod (CC1/75), Decay (CC72), Slide Time (CC5/65), Waveform (CC70), Overdrive (CC94), Sustain (CC64), All Sound/Notes Off (CC120/123). |
| `wasm_synth_process_32` | `(handle, out_l, out_r)` | Renders 32 stereo `f32` frames into `out_l` and `out_r`. |
| `wasm_synth_source_info` | `() -> const char*` | `"MIT https://github.com/signalsandsorcery/open303-wasm-headless <commit>"` |
| `wasm_synth_last_error` | `() -> const char*` | Last error message or `""`. |
