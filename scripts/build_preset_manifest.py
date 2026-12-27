#!/usr/bin/env python3
"""
Open303 Headless WebAssembly Preset Library & Schema-v1 Manifest Builder.

Upstream DSP Copyright (c) 2009 Robin Schmidt (MIT License).
Headless WebAssembly wrapper & presets Copyright (c) 2026 Signals & Sorcery contributors (MIT License).

Generates 32 categorized TB-303 presets across:
  - Acid Classic
  - Squelch Resonance
  - Deep Sub 303
  - Overdriven Acid
  - Acid Arp & Pluck
mapped to canonical roles (bass, lead, arp), writing individual preset JSON files
and Schema-v1 preset-manifest.json.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
from pathlib import Path
from typing import Any

# rosic::TeeBeeFilter::modes constants
FILTER_LP_18 = 3
FILTER_LP_24 = 4
FILTER_BP_12_12 = 9
FILTER_BP_6_18 = 10
FILTER_TB_303 = 15

FILTER_MODE_NAMES: dict[int, str] = {
    FILTER_LP_18: "LP_18",
    FILTER_LP_24: "LP_24",
    FILTER_BP_12_12: "BP_12_12",
    FILTER_BP_6_18: "BP_6_18",
    FILTER_TB_303: "TB_303",
}

CANONICAL_ROLES = {"bass", "lead", "arp"}


def slugify(text: str) -> str:
    slug = re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")
    return slug or "unnamed"


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def make_303_patch(
    name: str,
    category: str,
    role: str,
    *,
    waveform: float = 0.0,
    cutoff: float = 620.0,
    resonance: float = 58.0,
    env_mod: float = 42.0,
    decay: float = 460.0,
    accent: float = 60.0,
    volume: float = -6.0,
    filter_mode: int = FILTER_TB_303,
    filter_drive: float = 0.0,
    slide_time: float = 60.0,
    normal_attack: float = 3.0,
    accent_attack: float = 3.0,
    accent_decay: float = 200.0,
    amp_decay: float = 1230.0,
    amp_sustain: float = -60.0,
    amp_release: float = 2.0,
    tanh_drive: float = 36.9,
    tanh_offset: float = 4.37,
    pre_hpf: float = 44.5,
    fb_hpf: float = 150.0,
    post_hpf: float = 24.2,
    sq_phase: float = 189.0,
    transpose: float = 0.0,
    overdrive: float = 0.0,
    stereo_width: float = 0.16,
    comment: str = "",
) -> dict[str, Any]:
    assert role in CANONICAL_ROLES, f"Invalid role: {role}"
    return {
        "format": "open303-wasm-v1",
        "name": name,
        "category": category,
        "role": role,
        "comment": comment.strip(),
        "waveform": round(waveform, 4),
        "tuning": 440.0,
        "cutoff": round(cutoff, 2),
        "resonance": round(resonance, 2),
        "envMod": round(env_mod, 2),
        "decay": round(decay, 2),
        "accent": round(accent, 2),
        "volume": round(volume, 2),
        "filterMode": int(filter_mode),
        "filterModeName": FILTER_MODE_NAMES.get(filter_mode, f"MODE_{filter_mode}"),
        "filterDrive": round(filter_drive, 2),
        "slideTime": round(slide_time, 2),
        "normalAttack": round(normal_attack, 2),
        "accentAttack": round(accent_attack, 2),
        "accentDecay": round(accent_decay, 2),
        "ampDecay": round(amp_decay, 2),
        "ampSustain": round(amp_sustain, 2),
        "ampRelease": round(amp_release, 2),
        "tanhShaperDrive": round(tanh_drive, 2),
        "tanhShaperOffset": round(tanh_offset, 2),
        "preFilterHpf": round(pre_hpf, 2),
        "feedbackHpf": round(fb_hpf, 2),
        "postFilterHpf": round(post_hpf, 2),
        "squarePhaseShift": round(sq_phase, 2),
        "transpose": round(transpose, 2),
        "pitchBendRange": 2.0,
        "overdrive": round(overdrive, 4),
        "stereoWidth": round(stereo_width, 4),
    }


PRESET_DEFINITIONS: list[dict[str, Any]] = [
    # =========================================================================
    # 1. Acid Classic (7 presets)
    # =========================================================================
    make_303_patch(
        "Phuture 1987 Saw", "Acid Classic", "bass",
        waveform=0.0, cutoff=540.0, resonance=68.0, env_mod=52.0, decay=420.0, accent=66.0,
        slide_time=60.0, overdrive=0.08, stereo_width=0.14,
        comment="Authentic Chicago 1987 sawtooth acid bassline",
    ),
    make_303_patch(
        "Silver Box Hollow Square", "Acid Classic", "bass",
        waveform=1.0, cutoff=490.0, resonance=62.0, env_mod=48.0, decay=480.0, accent=60.0,
        slide_time=60.0, overdrive=0.04, stereo_width=0.14,
        comment="Classic woody hollow TB-303 square wave bass",
    ),
    make_303_patch(
        "Warehouse 303 Roller", "Acid Classic", "bass",
        waveform=0.15, cutoff=640.0, resonance=72.0, env_mod=44.0, decay=390.0, accent=72.0,
        slide_time=58.0, overdrive=0.12, stereo_width=0.18,
        comment="Punchy late-night warehouse acid bassline",
    ),
    make_303_patch(
        "Detroit Night Drive", "Acid Classic", "lead",
        waveform=0.0, cutoff=820.0, resonance=64.0, env_mod=56.0, decay=580.0, accent=58.0,
        slide_time=68.0, overdrive=0.10, stereo_width=0.24,
        comment="Expressive melodic techno 303 saw lead",
    ),
    make_303_patch(
        "Pure Transistor Saw", "Acid Classic", "bass",
        waveform=0.0, cutoff=460.0, resonance=46.0, env_mod=36.0, decay=520.0, accent=50.0,
        slide_time=60.0, overdrive=0.0, stereo_width=0.08,
        comment="Clean uncolored vintage TB-303 sawtooth",
    ),
    make_303_patch(
        "Hybrid Saw-Square Acid", "Acid Classic", "bass",
        waveform=0.52, cutoff=580.0, resonance=65.0, env_mod=50.0, decay=450.0, accent=64.0,
        sq_phase=189.0, overdrive=0.06, stereo_width=0.16,
        comment="Blended saw + phase-shifted 303 square acid voice",
    ),
    make_303_patch(
        "Second Summer Acid Lead", "Acid Classic", "lead",
        waveform=1.0, cutoff=920.0, resonance=70.0, env_mod=60.0, decay=500.0, accent=68.0,
        slide_time=62.0, overdrive=0.10, stereo_width=0.26,
        comment="Bright 1989 UK rave square-wave acid lead",
    ),

    # =========================================================================
    # 2. Squelch Resonance (7 presets)
    # =========================================================================
    make_303_patch(
        "Liquid Squelch Lead", "Squelch Resonance", "lead",
        waveform=0.0, cutoff=720.0, resonance=88.0, env_mod=76.0, decay=360.0, accent=82.0,
        slide_time=64.0, overdrive=0.14, stereo_width=0.28,
        comment="High-resonance liquid diode-ladder squelch",
    ),
    make_303_patch(
        "Rubber Band 303", "Squelch Resonance", "bass",
        waveform=1.0, cutoff=430.0, resonance=85.0, env_mod=68.0, decay=340.0, accent=78.0,
        fb_hpf=120.0, slide_time=72.0, overdrive=0.08, stereo_width=0.18,
        comment="Bouncy elastic square resonance with extended slide",
    ),
    make_303_patch(
        "Self-Oscillating Whistle", "Squelch Resonance", "lead",
        waveform=0.0, cutoff=980.0, resonance=96.0, env_mod=82.0, decay=420.0, accent=85.0,
        filter_drive=3.0, overdrive=0.16, stereo_width=0.30,
        comment="Near-self-oscillating resonant 303 whistle lead",
    ),
    make_303_patch(
        "Alien Bubble Matrix", "Squelch Resonance", "arp",
        waveform=0.35, cutoff=610.0, resonance=91.0, env_mod=88.0, decay=260.0, accent=84.0,
        accent_decay=160.0, slide_time=48.0, overdrive=0.12, stereo_width=0.32,
        comment="chirping resonant acid bubbles for fast patterns",
    ),
    make_303_patch(
        "Laser Zap 18dB", "Squelch Resonance", "lead",
        waveform=0.0, cutoff=560.0, resonance=86.0, env_mod=94.0, decay=280.0, accent=80.0,
        filter_mode=FILTER_LP_18, normal_attack=1.2, overdrive=0.15, stereo_width=0.26,
        comment="3-pole LP_18 ultra-steep envelope zap lead",
    ),
    make_303_patch(
        "Wet Bandpass Squelch", "Squelch Resonance", "lead",
        waveform=0.0, cutoff=860.0, resonance=84.0, env_mod=72.0, decay=390.0, accent=76.0,
        filter_mode=FILTER_BP_6_18, filter_drive=4.0, overdrive=0.18, stereo_width=0.30,
        comment="6/18 asymmetric bandpass vocal acid squelch",
    ),
    make_303_patch(
        "Hypnotic Chirp Bass", "Squelch Resonance", "bass",
        waveform=0.20, cutoff=480.0, resonance=82.0, env_mod=64.0, decay=310.0, accent=75.0,
        fb_hpf=135.0, slide_time=55.0, overdrive=0.10, stereo_width=0.16,
        comment="Tight resonant bassline with vocal accent chirps",
    ),

    # =========================================================================
    # 3. Deep Sub 303 (6 presets)
    # =========================================================================
    make_303_patch(
        "Subterranean Dub 303", "Deep Sub 303", "bass",
        waveform=1.0, cutoff=300.0, resonance=34.0, env_mod=26.0, decay=640.0, accent=42.0,
        filter_mode=FILTER_LP_24, pre_hpf=22.0, fb_hpf=85.0, post_hpf=16.0,
        transpose=-12.0, volume=-4.5, overdrive=0.05, stereo_width=0.06,
        comment="Extended low-end 24dB sub-octave dub 303 bass",
    ),
    make_303_patch(
        "Warm Round Square Sub", "Deep Sub 303", "bass",
        waveform=1.0, cutoff=340.0, resonance=42.0, env_mod=30.0, decay=540.0, accent=48.0,
        pre_hpf=25.0, fb_hpf=95.0, post_hpf=18.0, volume=-5.0, overdrive=0.04, stereo_width=0.08,
        comment="Deep hollow square bass with lowered feedback highpass",
    ),
    make_303_patch(
        "Minimal Techno Undertow", "Deep Sub 303", "bass",
        waveform=0.0, cutoff=320.0, resonance=48.0, env_mod=34.0, decay=380.0, accent=55.0,
        pre_hpf=24.0, fb_hpf=100.0, slide_time=65.0, volume=-5.0, overdrive=0.06, stereo_width=0.10,
        comment="Dark rolling minimal techno sub-acid groove",
    ),
    make_303_patch(
        "Low Cutoff Saw Roller", "Deep Sub 303", "bass",
        waveform=0.0, cutoff=360.0, resonance=54.0, env_mod=28.0, decay=460.0, accent=60.0,
        fb_hpf=110.0, volume=-5.0, overdrive=0.08, stereo_width=0.10,
        comment="Muted sawtooth bass that blooms on velocity > 100 accents",
    ),
    make_303_patch(
        "Deep Sustained Analog Sub", "Deep Sub 303", "bass",
        waveform=0.65, cutoff=310.0, resonance=30.0, env_mod=24.0, decay=780.0, accent=45.0,
        amp_sustain=-6.0, amp_release=35.0, pre_hpf=20.0, fb_hpf=80.0, post_hpf=15.0,
        volume=-5.0, stereo_width=0.05,
        comment="Devil-Fish-style sustained VCA deep sub bass",
    ),
    make_303_patch(
        "Afterhours Sub Pulse", "Deep Sub 303", "bass",
        waveform=0.85, cutoff=380.0, resonance=50.0, env_mod=38.0, decay=340.0, accent=52.0,
        pre_hpf=26.0, fb_hpf=105.0, slide_time=50.0, volume=-5.0, overdrive=0.05, stereo_width=0.10,
        comment="Punchy club-ready sub pulse 303",
    ),

    # =========================================================================
    # 4. Overdriven Acid (6 presets)
    # =========================================================================
    make_303_patch(
        "Rave Distortion Screamer", "Overdriven Acid", "lead",
        waveform=0.0, cutoff=880.0, resonance=84.0, env_mod=74.0, decay=440.0, accent=85.0,
        filter_drive=8.0, overdrive=0.72, stereo_width=0.26, volume=-6.5,
        comment="Aggressive 90s rave overdriven sawtooth 303 screamer",
    ),
    make_303_patch(
        "Hard Acid Pedal Crunch", "Overdriven Acid", "bass",
        waveform=0.0, cutoff=560.0, resonance=76.0, env_mod=62.0, decay=380.0, accent=80.0,
        filter_drive=6.0, overdrive=0.64, stereo_width=0.18, volume=-6.5,
        comment="Punchy TB-303 driven into asymmetric stompbox saturation",
    ),
    make_303_patch(
        "Devilish Fuzz Square", "Overdriven Acid", "lead",
        waveform=1.0, cutoff=740.0, resonance=80.0, env_mod=68.0, decay=460.0, accent=82.0,
        tanh_drive=48.0, filter_drive=7.0, overdrive=0.68, stereo_width=0.24, volume=-6.5,
        comment="Hot-rodded square wave 303 fuzz lead",
    ),
    make_303_patch(
        "Industrial Acid Bite", "Overdriven Acid", "bass",
        waveform=0.25, cutoff=620.0, resonance=78.0, env_mod=70.0, decay=310.0, accent=88.0,
        accent_decay=170.0, filter_drive=10.0, overdrive=0.80, stereo_width=0.20, volume=-7.0,
        comment="Snarling industrial techno acid bass",
    ),
    make_303_patch(
        "Bandpass Overdrive Howl", "Overdriven Acid", "lead",
        waveform=0.0, cutoff=960.0, resonance=86.0, env_mod=76.0, decay=500.0, accent=84.0,
        filter_mode=FILTER_BP_12_12, filter_drive=9.0, overdrive=0.74, stereo_width=0.28,
        volume=-6.5,
        comment="12/12 bandpass filter screaming through tube overdrive",
    ),
    make_303_patch(
        "Clipped Warehouse Riff", "Overdriven Acid", "bass",
        waveform=0.40, cutoff=520.0, resonance=72.0, env_mod=58.0, decay=420.0, accent=76.0,
        slide_time=66.0, filter_drive=5.0, overdrive=0.52, stereo_width=0.18, volume=-6.0,
        comment="Warm console-clipped warehouse 303 riff bass",
    ),

    # =========================================================================
    # 5. Acid Arp & Pluck (6 presets)
    # =========================================================================
    make_303_patch(
        "Snappy Acid Pluck", "Acid Arp & Pluck", "arp",
        waveform=0.0, cutoff=520.0, resonance=66.0, env_mod=68.0, decay=180.0, accent=65.0,
        amp_decay=380.0, normal_attack=0.8, slide_time=35.0, overdrive=0.08, stereo_width=0.28,
        comment="Ultra-snappy short-decay 303 pluck for 16th-note arps",
    ),
    make_303_patch(
        "Fast Trance 303 Arp", "Acid Arp & Pluck", "arp",
        waveform=0.0, cutoff=760.0, resonance=74.0, env_mod=64.0, decay=230.0, accent=70.0,
        amp_decay=520.0, normal_attack=1.2, slide_time=42.0, overdrive=0.16, stereo_width=0.34,
        comment="Classic 140 BPM hypnotic trance acid arpeggio",
    ),
    make_303_patch(
        "Crisp Square Pluck", "Acid Arp & Pluck", "arp",
        waveform=1.0, cutoff=640.0, resonance=60.0, env_mod=62.0, decay=195.0, accent=60.0,
        amp_decay=410.0, normal_attack=0.9, slide_time=38.0, overdrive=0.05, stereo_width=0.30,
        comment="Woody percussive square-wave 303 arpeggio pluck",
    ),
    make_303_patch(
        "Percolating Rubber Sequence", "Acid Arp & Pluck", "arp",
        waveform=0.60, cutoff=480.0, resonance=78.0, env_mod=72.0, decay=210.0, accent=74.0,
        accent_decay=140.0, amp_decay=460.0, slide_time=46.0, overdrive=0.10, stereo_width=0.28,
        comment="Bouncy percolating acid sequence voice",
    ),
    make_303_patch(
        "Staccato Micro-Acid", "Acid Arp & Pluck", "arp",
        waveform=0.0, cutoff=600.0, resonance=56.0, env_mod=58.0, decay=130.0, accent=62.0,
        amp_decay=260.0, normal_attack=0.6, slide_time=28.0, overdrive=0.06, stereo_width=0.25,
        comment="Razor-tight micro-decay 303 pointillist arp",
    ),
    make_303_patch(
        "Shimmering Acid Sequence Lead", "Acid Arp & Pluck", "lead",
        waveform=0.20, cutoff=840.0, resonance=72.0, env_mod=66.0, decay=270.0, accent=72.0,
        amp_decay=640.0, slide_time=52.0, overdrive=0.18, stereo_width=0.36,
        comment="Wide stereo melodic acid sequence lead",
    ),
]


def main() -> int:
    root_dir = Path(__file__).resolve().parent.parent
    parser = argparse.ArgumentParser(
        description="Generate 32 categorized Open303 presets and Schema-v1 preset-manifest.json."
    )
    parser.add_argument(
        "--data-dir",
        type=Path,
        default=root_dir / "presets",
        help="Directory where individual preset JSON files are written",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=root_dir / "presets" / "preset-manifest.json",
        help="Output path for Schema-v1 preset-manifest.json",
    )
    parser.add_argument(
        "--compact",
        action="store_true",
        help="Write minified JSON manifest without indentation",
    )
    args = parser.parse_args()

    if len(PRESET_DEFINITIONS) != 32:
        raise AssertionError(f"Expected 32 presets, found {len(PRESET_DEFINITIONS)}")

    data_dir = args.data_dir.resolve()
    data_dir.mkdir(parents=True, exist_ok=True)

    manifest_presets: list[dict[str, Any]] = []
    role_counts: dict[str, int] = {}
    category_counts: dict[str, int] = {}
    seen_ids: set[str] = set()

    for patch in PRESET_DEFINITIONS:
        cat_slug = slugify(patch["category"])
        name_slug = slugify(patch["name"])
        preset_id = f"factory/{cat_slug}/{name_slug}"
        if preset_id in seen_ids:
            raise ValueError(f"Duplicate preset ID: {preset_id}")
        seen_ids.add(preset_id)

        rel_path = f"{cat_slug}/{name_slug}.json"
        out_file = data_dir / rel_path
        out_file.parent.mkdir(parents=True, exist_ok=True)

        patch_bytes = (json.dumps(patch, indent=2, ensure_ascii=False) + "\n").encode("utf-8")
        out_file.write_bytes(patch_bytes)

        role = patch["role"]
        cat = patch["category"]
        role_counts[role] = role_counts.get(role, 0) + 1
        category_counts[cat] = category_counts.get(cat, 0) + 1

        manifest_presets.append(
            {
                "id": preset_id,
                "name": patch["name"],
                "category": cat,
                "role": role,
                "fxpPath": rel_path,
                "sha256": sha256_bytes(patch_bytes),
                "sizeBytes": len(patch_bytes),
                "requiredAssets": [],
                "shuffleEligible": True,
                "filterMode": patch["filterModeName"],
                "overdrive": patch["overdrive"],
            }
        )

    manifest = {
        "schemaVersion": 1,
        "engine": "open303-wasm",
        "stats": {
            "totalPresets": len(manifest_presets),
            "shuffleEligible": sum(1 for p in manifest_presets if p["shuffleEligible"]),
            "externalAssetCount": 0,
            "categories": dict(sorted(category_counts.items())),
            "roles": dict(sorted(role_counts.items())),
        },
        "assets": {},
        "presets": manifest_presets,
    }

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", encoding="utf-8") as fh:
        if args.compact:
            json.dump(manifest, fh, separators=(",", ":"), ensure_ascii=False)
        else:
            json.dump(manifest, fh, indent=2, ensure_ascii=False)
            fh.write("\n")

    print(
        f"Wrote {len(manifest_presets)} presets into {data_dir} and manifest {args.output} "
        f"({args.output.stat().st_size / 1024:.1f} KB)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
