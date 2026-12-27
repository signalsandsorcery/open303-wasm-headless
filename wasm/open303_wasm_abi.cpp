/*
 * Open303 Headless WebAssembly C ABI Wrapper (WEB_INSTRUMENT_ABI_V1)
 *
 * Derived from Open303 (https://github.com/RobinSchmidt/Open303)
 * Copyright (c) 2009 Robin Schmidt (MIT License)
 * Copyright (c) 2026 Signals & Sorcery contributors (MIT License)
 *
 * Independent headless WebAssembly port of Open303 pure C++ DSP.
 * Not affiliated with or endorsed by Robin Schmidt.
 * See License.txt in the repository root.
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "rosic_Open303.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define WASM_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define WASM_EXPORT
#endif

namespace {

constexpr int32_t kAbiBlockSize = 32;
constexpr size_t kChorusDelayMask = 2047;  // 2048-sample circular stereo BBD delay (~42 ms @ 48 kHz)

std::string g_last_error;
std::map<std::string, std::vector<uint8_t>> g_staged_assets;

template <typename F, typename R>
R Guarded(R on_failure, F&& fn) {
  try {
    g_last_error.clear();
    return fn();
  } catch (const std::exception& e) {
    g_last_error = e.what();
  } catch (...) {
    g_last_error = "unknown C++ exception";
  }
  return on_failure;
}

inline double Clamp(double v, double lo, double hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

bool IsSafeAssetPath(const char* rel_path) {
  if (!rel_path || rel_path[0] == '\0') {
    return false;
  }
  if (rel_path[0] == '/' || rel_path[0] == '\\') {
    return false;
  }
  std::string path(rel_path);
  if (path.find('\\') != std::string::npos) {
    return false;
  }
  size_t start = 0;
  while (start <= path.size()) {
    size_t slash = path.find('/', start);
    std::string seg = (slash == std::string::npos)
        ? path.substr(start)
        : path.substr(start, slash - start);
    if (seg.empty() || seg == "..") {
      return false;
    }
    if (slash == std::string::npos) {
      break;
    }
    start = slash + 1;
  }
  return true;
}

const uint8_t* UnwrapFxpChunk(const uint8_t* bytes, int32_t len, int32_t* out_len) {
  if (len >= 60 && std::memcmp(bytes, "CcnK", 4) == 0 &&
      std::memcmp(bytes + 8, "FPCh", 4) == 0) {
    uint32_t chunk_be = (static_cast<uint32_t>(bytes[56]) << 24) |
                        (static_cast<uint32_t>(bytes[57]) << 16) |
                        (static_cast<uint32_t>(bytes[58]) << 8) |
                        static_cast<uint32_t>(bytes[59]);
    int32_t avail = len - 60;
    int32_t actual = (static_cast<int64_t>(chunk_be) < avail)
        ? static_cast<int32_t>(chunk_be)
        : avail;
    *out_len = actual;
    return bytes + 60;
  }
  *out_len = len;
  return bytes;
}

struct Open303Preset {
  double waveform = 0.0;           // 0.0 = pure 303 saw .. 1.0 = pure 303 square
  double tuning = 440.0;           // Hz
  double cutoff = 620.0;           // Hz (120 .. 6000)
  double resonance = 58.0;         // % (0 .. 100)
  double env_mod = 42.0;           // % (0 .. 100)
  double decay = 480.0;            // ms (30 .. 3000)
  double accent = 60.0;            // % (0 .. 100)
  double volume = -6.0;            // dB (-48 .. +6)
  int filter_mode = rosic::TeeBeeFilter::TB_303;  // 0..15 (default TB_303 = 15)
  double filter_drive = 0.0;       // dB (0 .. 24)

  double slide_time = 60.0;        // ms (2 .. 300)
  double normal_attack = 3.0;      // ms (0.3 .. 50)
  double accent_attack = 3.0;      // ms (0.3 .. 50)
  double accent_decay = 200.0;     // ms (30 .. 2000)
  double amp_decay = 1230.0;       // ms (20 .. 4000)
  double amp_sustain = -60.0;      // dB (-60 .. 0)
  double amp_release = 1.5;        // ms (0.5 .. 500)

  double tanh_shaper_drive = 36.9; // dB (0 .. 60)
  double tanh_shaper_offset = 4.37;// (-10 .. 10)
  double pre_filter_hpf = 44.5;    // Hz (10 .. 500)
  double feedback_hpf = 150.0;     // Hz (10 .. 500)
  double post_filter_hpf = 24.2;   // Hz (10 .. 500)
  double square_phase_shift = 189.0; // deg (0 .. 360)

  double transpose = 0.0;          // semitones (-24 .. +24)
  double pitch_bend_range = 2.0;   // semitones
  double overdrive = 0.0;          // 0.0 = bypass .. 1.0 = full acid pedal distortion
  double stereo_width = 0.18;      // 0.0 = dual-mono .. 1.0 = wide high-passed stereo chorus
};

bool FindJsonValuePos(const std::string& json, const char* key, size_t* val_pos) {
  std::string needle = std::string("\"") + key + "\"";
  size_t pos = 0;
  while (true) {
    pos = json.find(needle, pos);
    if (pos == std::string::npos) {
      return false;
    }
    size_t after = pos + needle.size();
    while (after < json.size() && std::isspace(static_cast<unsigned char>(json[after]))) {
      ++after;
    }
    if (after < json.size() && json[after] == ':') {
      ++after;
      while (after < json.size() && std::isspace(static_cast<unsigned char>(json[after]))) {
        ++after;
      }
      *val_pos = after;
      return after < json.size();
    }
    pos += needle.size();
  }
}

bool ExtractJsonDouble(const std::string& json, const char* key, double* out_val) {
  size_t pos = 0;
  if (!FindJsonValuePos(json, key, &pos)) {
    return false;
  }
  const char* start = json.c_str() + pos;
  char* end = nullptr;
  double val = std::strtod(start, &end);
  if (end == start || !std::isfinite(val)) {
    return false;
  }
  *out_val = val;
  return true;
}

bool ExtractJsonInt(const std::string& json, const char* key, int* out_val) {
  size_t pos = 0;
  if (!FindJsonValuePos(json, key, &pos)) {
    return false;
  }
  const char* start = json.c_str() + pos;
  char* end = nullptr;
  long val = std::strtol(start, &end, 10);
  if (end == start) {
    return false;
  }
  *out_val = static_cast<int>(val);
  return true;
}

bool ParsePresetBytes(const uint8_t* raw_bytes, int32_t raw_len, Open303Preset* out) {
  int32_t len = 0;
  const uint8_t* bytes = UnwrapFxpChunk(raw_bytes, raw_len, &len);
  if (!bytes || len <= 0) {
    g_last_error = "empty preset buffer";
    return false;
  }

  int32_t offset = 0;
  while (offset < len && std::isspace(static_cast<unsigned char>(bytes[offset]))) {
    ++offset;
  }
  if (offset >= len || bytes[offset] != '{') {
    g_last_error = "unsupported preset format (expected JSON preset object)";
    return false;
  }

  std::string json(reinterpret_cast<const char*>(bytes + offset),
                   static_cast<size_t>(len - offset));
  if (json.find('}') == std::string::npos) {
    g_last_error = "malformed JSON preset";
    return false;
  }

  Open303Preset p;
  bool has_cutoff = ExtractJsonDouble(json, "cutoff", &p.cutoff);
  bool has_waveform = ExtractJsonDouble(json, "waveform", &p.waveform);
  if (!has_cutoff && !has_waveform) {
    g_last_error = "preset JSON missing Open303 synthesis fields";
    return false;
  }

  ExtractJsonDouble(json, "tuning", &p.tuning);
  ExtractJsonDouble(json, "resonance", &p.resonance);
  ExtractJsonDouble(json, "envMod", &p.env_mod);
  ExtractJsonDouble(json, "decay", &p.decay);
  ExtractJsonDouble(json, "accent", &p.accent);
  ExtractJsonDouble(json, "volume", &p.volume);
  ExtractJsonInt(json, "filterMode", &p.filter_mode);
  ExtractJsonDouble(json, "filterDrive", &p.filter_drive);

  ExtractJsonDouble(json, "slideTime", &p.slide_time);
  ExtractJsonDouble(json, "normalAttack", &p.normal_attack);
  ExtractJsonDouble(json, "accentAttack", &p.accent_attack);
  ExtractJsonDouble(json, "accentDecay", &p.accent_decay);
  ExtractJsonDouble(json, "ampDecay", &p.amp_decay);
  ExtractJsonDouble(json, "ampSustain", &p.amp_sustain);
  ExtractJsonDouble(json, "ampRelease", &p.amp_release);

  ExtractJsonDouble(json, "tanhShaperDrive", &p.tanh_shaper_drive);
  ExtractJsonDouble(json, "tanhShaperOffset", &p.tanh_shaper_offset);
  ExtractJsonDouble(json, "preFilterHpf", &p.pre_filter_hpf);
  ExtractJsonDouble(json, "feedbackHpf", &p.feedback_hpf);
  ExtractJsonDouble(json, "postFilterHpf", &p.post_filter_hpf);
  ExtractJsonDouble(json, "squarePhaseShift", &p.square_phase_shift);

  ExtractJsonDouble(json, "transpose", &p.transpose);
  ExtractJsonDouble(json, "pitchBendRange", &p.pitch_bend_range);
  ExtractJsonDouble(json, "overdrive", &p.overdrive);
  ExtractJsonDouble(json, "stereoWidth", &p.stereo_width);

  p.waveform = Clamp(p.waveform, 0.0, 1.0);
  p.tuning = Clamp(p.tuning, 400.0, 480.0);
  p.cutoff = Clamp(p.cutoff, 100.0, 8000.0);
  p.resonance = Clamp(p.resonance, 0.0, 100.0);
  p.env_mod = Clamp(p.env_mod, 0.0, 100.0);
  p.decay = Clamp(p.decay, 30.0, 3000.0);
  p.accent = Clamp(p.accent, 0.0, 100.0);
  p.volume = Clamp(p.volume, -48.0, 6.0);
  p.filter_mode = std::max(0, std::min(static_cast<int>(rosic::TeeBeeFilter::NUM_MODES) - 1,
                                       p.filter_mode));
  p.filter_drive = Clamp(p.filter_drive, 0.0, 24.0);

  p.slide_time = Clamp(p.slide_time, 2.0, 300.0);
  p.normal_attack = Clamp(p.normal_attack, 0.3, 60.0);
  p.accent_attack = Clamp(p.accent_attack, 0.3, 60.0);
  p.accent_decay = Clamp(p.accent_decay, 30.0, 3000.0);
  p.amp_decay = Clamp(p.amp_decay, 16.0, 4000.0);
  p.amp_sustain = Clamp(p.amp_sustain, -60.0, 0.0);
  p.amp_release = Clamp(p.amp_release, 0.5, 500.0);

  p.tanh_shaper_drive = Clamp(p.tanh_shaper_drive, 0.0, 60.0);
  p.tanh_shaper_offset = Clamp(p.tanh_shaper_offset, -10.0, 10.0);
  p.pre_filter_hpf = Clamp(p.pre_filter_hpf, 10.0, 500.0);
  p.feedback_hpf = Clamp(p.feedback_hpf, 10.0, 500.0);
  p.post_filter_hpf = Clamp(p.post_filter_hpf, 10.0, 500.0);
  p.square_phase_shift = Clamp(p.square_phase_shift, 0.0, 360.0);

  p.transpose = Clamp(p.transpose, -24.0, 24.0);
  p.pitch_bend_range = Clamp(p.pitch_bend_range, 0.0, 24.0);
  p.overdrive = Clamp(p.overdrive, 0.0, 1.0);
  p.stereo_width = Clamp(p.stereo_width, 0.0, 1.0);

  *out = p;
  return true;
}

struct Open303WasmSynth {
  double sample_rate = 48000.0;
  int32_t polyphony_limit = 1;
  rosic::Open303 core;
  Open303Preset preset;

  // Performance controllers
  bool sustain_pedal = false;
  bool sustained_notes[128]{};
  int active_transposed_note[128]{};
  double pitch_bend_norm = 0.0;  // -1.0 .. +1.0
  double cc_cutoff_octaves = 0.0;
  double cc_resonance_override = -1.0;
  double cc_env_mod_override = -1.0;
  double cc_overdrive_override = -1.0;
  double channel_volume = 1.0;

  // Post-303 analog overdrive DC blocker & bass-preserved stereo micro-chorus state
  float od_dc_x1 = 0.0f;
  float od_dc_y1 = 0.0f;
  float stereo_lp = 0.0f;
  float delay_buf[kChorusDelayMask + 1]{};
  size_t delay_write = 0;
  float chorus_phase = 0.0f;

  explicit Open303WasmSynth(float sr) {
    sample_rate = (sr > 0.0f) ? static_cast<double>(sr) : 48000.0;
    for (int i = 0; i < 128; ++i) {
      active_transposed_note[i] = -1;
    }
    core.setSampleRate(sample_rate);
    if (core.sequencer.getSequencerMode() != rosic::AcidSequencer::OFF) {
      core.sequencer.setMode(rosic::AcidSequencer::OFF);
    }
    ApplyPreset(preset);
  }

  void ResetFxState() {
    od_dc_x1 = 0.0f;
    od_dc_y1 = 0.0f;
    stereo_lp = 0.0f;
    std::memset(delay_buf, 0, sizeof(delay_buf));
    delay_write = 0;
  }

  void ResetControllers() {
    sustain_pedal = false;
    std::memset(sustained_notes, 0, sizeof(sustained_notes));
    pitch_bend_norm = 0.0;
    cc_cutoff_octaves = 0.0;
    cc_resonance_override = -1.0;
    cc_env_mod_override = -1.0;
    cc_overdrive_override = -1.0;
    channel_volume = 1.0;
    core.setPitchBend(0.0);
    UpdateRealtimeFilterParams();
  }

  void UpdateRealtimeFilterParams() {
    double effective_cutoff = Clamp(preset.cutoff * std::pow(2.0, cc_cutoff_octaves), 100.0, 8000.0);
    core.setCutoff(effective_cutoff);

    double effective_res = (cc_resonance_override >= 0.0)
        ? cc_resonance_override
        : preset.resonance;
    core.setResonance(Clamp(effective_res, 0.0, 100.0));

    double effective_env = (cc_env_mod_override >= 0.0)
        ? cc_env_mod_override
        : preset.env_mod;
    core.setEnvMod(Clamp(effective_env, 0.0, 100.0));
  }

  void ApplyPreset(const Open303Preset& p) {
    preset = p;
    if (core.sequencer.getSequencerMode() != rosic::AcidSequencer::OFF) {
      core.sequencer.setMode(rosic::AcidSequencer::OFF);
    }
    core.setWaveform(p.waveform);
    core.setTuning(p.tuning);
    core.filter.setMode(p.filter_mode);
    core.filter.setDrive(p.filter_drive);
    core.setCutoff(p.cutoff);
    core.setResonance(p.resonance);
    core.setEnvMod(p.env_mod);
    core.setDecay(p.decay);
    core.setAccent(p.accent);
    core.setVolume(p.volume);

    core.setSlideTime(p.slide_time);
    core.setNormalAttack(p.normal_attack);
    core.setAccentAttack(p.accent_attack);
    core.setAccentDecay(p.accent_decay);
    core.setAmpDecay(p.amp_decay);
    core.setAmpSustain(p.amp_sustain);
    core.setAmpRelease(p.amp_release);

    core.setTanhShaperDrive(p.tanh_shaper_drive);
    core.setTanhShaperOffset(p.tanh_shaper_offset);
    core.setPreFilterHighpass(p.pre_filter_hpf);
    core.setFeedbackHighpass(p.feedback_hpf);
    core.setPostFilterHighpass(p.post_filter_hpf);
    core.setSquarePhaseShift(p.square_phase_shift);

    UpdateRealtimeFilterParams();
  }

  void NoteOn(int raw_note, int velocity) {
    // Release previous occurrence if same raw key was already down.
    if (active_transposed_note[raw_note] >= 0) {
      core.noteOn(active_transposed_note[raw_note], 0, 0.0);
    }
    int transposed = static_cast<int>(std::lround(static_cast<double>(raw_note) + preset.transpose));
    transposed = std::max(0, std::min(127, transposed));
    active_transposed_note[raw_note] = transposed;
    sustained_notes[raw_note] = false;

    // Contract: velocity > 100 triggers 303 accent; velocity 1..100 plays normal unaccented 303 note.
    // rosic::Open303::noteOn checks `velocity >= 100`, so clamp 100 -> 99 for unaccented notes.
    const int vel_303 = (velocity > 100) ? velocity : std::min(velocity, 99);
    core.noteOn(transposed, vel_303, 0.0);
  }

  void NoteOff(int raw_note) {
    if (sustain_pedal) {
      sustained_notes[raw_note] = true;
      return;
    }
    int transposed = active_transposed_note[raw_note];
    if (transposed < 0) {
      transposed = static_cast<int>(std::lround(static_cast<double>(raw_note) + preset.transpose));
      transposed = std::max(0, std::min(127, transposed));
    }
    active_transposed_note[raw_note] = -1;
    sustained_notes[raw_note] = false;
    core.noteOn(transposed, 0, 0.0);
  }

  void AllNotesOff() {
    sustain_pedal = false;
    std::memset(sustained_notes, 0, sizeof(sustained_notes));
    for (int i = 0; i < 128; ++i) {
      active_transposed_note[i] = -1;
    }
    core.allNotesOff();
  }

  void RenderBlock(float* out_l, float* out_r) {
    const float drive_amt = static_cast<float>(
        cc_overdrive_override >= 0.0 ? cc_overdrive_override : preset.overdrive);
    const float width = static_cast<float>(preset.stereo_width);
    const float master_gain = static_cast<float>(channel_volume);

    const float lp_coeff = static_cast<float>(
        1.0 - std::exp(-2.0 * 3.141592653589793 * 180.0 / sample_rate));
    const float lfo_inc = static_cast<float>(0.65 / sample_rate);
    const float base_delay_samples = static_cast<float>(0.0085 * sample_rate);
    const float mod_depth_samples = static_cast<float>(0.0022 * sample_rate);

    for (int32_t i = 0; i < kAbiBlockSize; ++i) {
      float s = static_cast<float>(core.getSample());
      if (!std::isfinite(s)) {
        s = 0.0f;
      }

      // Optional asymmetric analog acid pedal overdrive stage
      if (drive_amt > 0.001f) {
        const float pre_gain = 1.0f + drive_amt * 9.5f;
        const float asym = 0.14f * drive_amt;
        float driven = std::tanh(s * pre_gain + asym) - std::tanh(asym);
        // 1-pole DC blocker (~15 Hz)
        float dc_out = driven - od_dc_x1 + 0.9975f * od_dc_y1;
        od_dc_x1 = driven;
        od_dc_y1 = dc_out;
        const float makeup = 1.0f / (1.0f + 0.45f * drive_amt);
        s = s * (1.0f - 0.75f * drive_amt) + dc_out * makeup * (0.75f + 0.25f * drive_amt);
      }

      s *= master_gain;

      // Soft safety limiter
      if (s > 1.25f || s < -1.25f) {
        s = 1.25f * std::tanh(s * 0.8f);
      }

      if (width <= 0.001f) {
        out_l[i] = s;
        out_r[i] = s;
      } else {
        // Keep sub/bass (<180 Hz) dead-center mono, widen upper acid harmonics via modulated BBD taps
        stereo_lp += lp_coeff * (s - stereo_lp);
        const float highs = s - stereo_lp;

        delay_buf[delay_write] = highs;

        chorus_phase += lfo_inc;
        if (chorus_phase >= 1.0f) {
          chorus_phase -= 1.0f;
        }
        const float lfo = std::sin(chorus_phase * 6.28318530718f);

        const auto read_tap = [&](float tap_delay) -> float {
          float read_pos = static_cast<float>(delay_write) - tap_delay;
          while (read_pos < 0.0f) {
            read_pos += static_cast<float>(kChorusDelayMask + 1);
          }
          size_t idx0 = static_cast<size_t>(read_pos) & kChorusDelayMask;
          size_t idx1 = (idx0 + 1) & kChorusDelayMask;
          float frac = read_pos - std::floor(read_pos);
          return delay_buf[idx0] + (delay_buf[idx1] - delay_buf[idx0]) * frac;
        };

        const float tap_l = read_tap(base_delay_samples + mod_depth_samples * lfo);
        const float tap_r = read_tap(base_delay_samples * 1.27f - mod_depth_samples * lfo);

        delay_write = (delay_write + 1) & kChorusDelayMask;

        out_l[i] = s + tap_l * (0.38f * width);
        out_r[i] = s - tap_r * (0.38f * width);
      }
    }
  }
};

}  // namespace

extern "C" {

WASM_EXPORT int32_t wasm_synth_get_block_size() {
  return kAbiBlockSize;
}

WASM_EXPORT void* wasm_synth_create(float sample_rate) {
  return Guarded(static_cast<void*>(nullptr), [sample_rate]() -> void* {
    auto inst = std::make_unique<Open303WasmSynth>(sample_rate);
    return static_cast<void*>(inst.release());
  });
}

WASM_EXPORT void wasm_synth_destroy(void* handle) {
  if (!handle) {
    return;
  }
  auto* inst = static_cast<Open303WasmSynth*>(handle);
  delete inst;
}

WASM_EXPORT int32_t wasm_synth_stage_asset(const char* rel_path,
                                           const uint8_t* bytes,
                                           int32_t len) {
  if (!IsSafeAssetPath(rel_path) || (!bytes && len > 0) || len < 0) {
    g_last_error = "invalid asset path or buffer";
    return 0;
  }
  return Guarded(static_cast<int32_t>(0), [&]() -> int32_t {
    if (len == 0) {
      g_staged_assets[rel_path] = {};
    } else {
      g_staged_assets[rel_path].assign(bytes, bytes + len);
    }
    return 1;
  });
}

WASM_EXPORT void wasm_synth_refresh_assets(void* handle) {
  (void)handle;
}

WASM_EXPORT void wasm_synth_set_polyphony(void* handle, int32_t voices) {
  if (!handle || voices < 1) {
    return;
  }
  auto* inst = static_cast<Open303WasmSynth*>(handle);
  inst->polyphony_limit = std::max<int32_t>(1, std::min<int32_t>(16, voices));
}

WASM_EXPORT int32_t wasm_synth_load_preset(void* handle,
                                           const uint8_t* bytes,
                                           int32_t len) {
  if (!handle || !bytes || len <= 0) {
    g_last_error = "invalid handle or preset buffer";
    return 0;
  }
  auto* inst = static_cast<Open303WasmSynth*>(handle);
  return Guarded(static_cast<int32_t>(0), [=]() -> int32_t {
    Open303Preset parsed;
    if (!ParsePresetBytes(bytes, len, &parsed)) {
      return 0;
    }
    inst->AllNotesOff();
    inst->ResetFxState();
    inst->ResetControllers();
    inst->ApplyPreset(parsed);
    return 1;
  });
}

WASM_EXPORT void wasm_synth_midi_event(void* handle,
                                       int32_t status,
                                       int32_t data1,
                                       int32_t data2) {
  if (!handle) {
    return;
  }
  auto* inst = static_cast<Open303WasmSynth*>(handle);

  const int msg = status & 0xF0;
  const int d1 = data1 & 0x7F;
  const int d2 = data2 & 0x7F;

  switch (msg) {
    case 0x80:  // Note Off
      inst->NoteOff(d1);
      break;
    case 0x90:  // Note On (vel=0 -> Note Off)
      if (d2 == 0) {
        inst->NoteOff(d1);
      } else {
        inst->NoteOn(d1, d2);
      }
      break;
    case 0xB0:  // Control Change
      switch (d1) {
        case 1:
        case 75:  // Mod Wheel / EnvMod
          inst->cc_env_mod_override = (static_cast<double>(d2) / 127.0) * 100.0;
          inst->UpdateRealtimeFilterParams();
          break;
        case 5:
        case 65:  // Portamento / Slide Time
          inst->core.setSlideTime(5.0 + (static_cast<double>(d2) / 127.0) * 240.0);
          break;
        case 7:  // Channel Volume
          inst->channel_volume = static_cast<double>(d2) / 127.0;
          break;
        case 16:
        case 76:  // Accent Amount
          inst->core.setAccent((static_cast<double>(d2) / 127.0) * 100.0);
          break;
        case 64:  // Sustain Pedal
          inst->sustain_pedal = (d2 >= 64);
          if (!inst->sustain_pedal) {
            for (int n = 0; n < 128; ++n) {
              if (inst->sustained_notes[n]) {
                inst->NoteOff(n);
              }
            }
          }
          break;
        case 70:  // Waveform blend (0 = saw .. 127 = square)
          inst->core.setWaveform(static_cast<double>(d2) / 127.0);
          break;
        case 71:  // Resonance (0 .. 100%)
          inst->cc_resonance_override = (static_cast<double>(d2) / 127.0) * 100.0;
          inst->UpdateRealtimeFilterParams();
          break;
        case 72:  // Filter Env Decay
          inst->core.setDecay(60.0 * std::pow(40.0, static_cast<double>(d2) / 127.0));
          break;
        case 74:  // Filter Cutoff (+/- 2.25 octaves around preset cutoff)
          inst->cc_cutoff_octaves = ((static_cast<double>(d2) - 64.0) / 64.0) * 2.25;
          inst->UpdateRealtimeFilterParams();
          break;
        case 94:  // Acid Overdrive
          inst->cc_overdrive_override = static_cast<double>(d2) / 127.0;
          break;
        case 120:  // All Sound Off
          inst->AllNotesOff();
          inst->ResetFxState();
          break;
        case 121:  // Reset All Controllers
          inst->ResetControllers();
          break;
        case 123:  // All Notes Off
          inst->AllNotesOff();
          break;
        default:
          break;
      }
      break;
    case 0xE0: {  // Pitch Bend
      const int value14 = ((d2 << 7) | d1) - 8192;
      inst->pitch_bend_norm = static_cast<double>(value14) / 8192.0;
      inst->core.setPitchBend(inst->pitch_bend_norm * inst->preset.pitch_bend_range);
      break;
    }
    default:
      break;
  }
}

WASM_EXPORT void wasm_synth_process_32(void* handle, float* out_l, float* out_r) {
  if (!handle || !out_l || !out_r) {
    return;
  }
  auto* inst = static_cast<Open303WasmSynth*>(handle);
  inst->RenderBlock(out_l, out_r);
}

WASM_EXPORT const char* wasm_synth_last_error() {
  return g_last_error.c_str();
}

WASM_EXPORT const char* wasm_synth_source_info() {
#ifndef OPEN303_WASM_SOURCE_COMMIT
#define OPEN303_WASM_SOURCE_COMMIT "unknown"
#endif
#ifndef OPEN303_WASM_SOURCE_URL
#define OPEN303_WASM_SOURCE_URL "https://github.com/signalsandsorcery/open303-wasm-headless"
#endif
  return "MIT " OPEN303_WASM_SOURCE_URL " " OPEN303_WASM_SOURCE_COMMIT;
}

}  // extern "C"
