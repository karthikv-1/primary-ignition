#!/usr/bin/env python3
"""
Primary Ignition v2 — Cinema Sound Design Engine (Python numpy/scipy + FFmpeg BS.1770-4).
Completely replaces v1's raw synth/sweep/wobble audio with layered physical cinema SFX:
  - Spectral pink/brown noise textures (zero harsh white-noise hiss)
  - Warm saturated 30-55 Hz sub-bass beds
  - Synthetic cavernous metallic impulse-response convolution reverb
  - Sparse Poisson plasma arc crackles & tectonic rock crunch
  - True digital vacuum silence cutouts (exact 350 ms before ignition in Proof 02)
  - 2-pass FFmpeg loudnorm BS.1770-4 mastering (-15.0 LUFS target, -1.5 dBTP ceiling, zero clipping)
"""

from __future__ import annotations

import json
import os
import re
import subprocess
import sys
from pathlib import Path
from typing import Tuple

import numpy as np
from scipy import signal
from scipy.io import wavfile

SR = 48000
DUR_S = 5.0
N = int(SR * DUR_S)


# ---------------------------------------------------------------------------
# Core DSP primitives
# ---------------------------------------------------------------------------
def shaped_noise(n: int, slope: float, rng: np.random.Generator) -> np.ndarray:
    """FFT-shaped colored noise: slope=0.0 white, -0.5 pink (1/f power), -1.0 brown (1/f^2 power)."""
    w = rng.standard_normal(n)
    spec = np.fft.rfft(w)
    freqs = np.fft.rfftfreq(n, d=1.0 / SR)
    scale = np.ones_like(freqs)
    nz = freqs > 8.0
    scale[nz] = (freqs[nz] / 100.0) ** slope
    scale[~nz] = (8.0 / 100.0) ** slope * (freqs[~nz] / 8.0)
    out = np.fft.irfft(spec * scale, n=n)
    rms = np.sqrt(np.mean(out * out)) + 1e-12
    return out / rms


def butter_lp(x: np.ndarray, cutoff_hz: float, order: int = 4) -> np.ndarray:
    sos = signal.butter(order, min(cutoff_hz, SR * 0.45) / (SR * 0.5), btype="lowpass", output="sos")
    return signal.sosfilt(sos, x)


def butter_hp(x: np.ndarray, cutoff_hz: float, order: int = 3) -> np.ndarray:
    sos = signal.butter(order, max(cutoff_hz, 8.0) / (SR * 0.5), btype="highpass", output="sos")
    return signal.sosfilt(sos, x)


def butter_bp(x: np.ndarray, lo_hz: float, hi_hz: float, order: int = 3) -> np.ndarray:
    nyq = SR * 0.5
    lo = max(10.0, min(lo_hz, nyq * 0.85))
    hi = max(lo + 20.0, min(hi_hz, nyq * 0.92))
    sos = signal.butter(order, [lo / nyq, hi / nyq], btype="bandpass", output="sos")
    return signal.sosfilt(sos, x)


def pan_stereo(mono: np.ndarray, pan: np.ndarray | float) -> np.ndarray:
    """Equal-power stereo panner, pan in [-1, +1]. Returns shape (N, 2)."""
    p = np.clip(pan, -1.0, 1.0)
    ang = (p + 1.0) * (np.pi * 0.25)
    return np.stack([mono * np.cos(ang), mono * np.sin(ang)], axis=-1)


def soft_sat(x: np.ndarray, drive: float = 1.6) -> np.ndarray:
    return np.tanh(x * drive) / np.tanh(drive)


def ms_noise(n: int, slope: float, rng: np.random.Generator, width: float = 0.42) -> np.ndarray:
    """Stereo correlated mid/side noise so bass & roars stay mono-compatible (+0.5..+0.8 correlation)."""
    mid = shaped_noise(n, slope, rng)
    side = shaped_noise(n, slope, rng) * width
    return np.stack([mid + side, mid - side], axis=-1)


def cavern_ir(dur_s: float = 2.2, seed: int = 101, dark_hz: float = 1600.0) -> np.ndarray:
    """Synthetic cavernous dark metallic space-dock/canyon stereo impulse response (phase-coherent)."""
    rng = np.random.default_rng(seed)
    m = int(SR * dur_s)
    t = np.arange(m) / SR
    tail_mid = shaped_noise(m, -0.65, rng)
    ir = np.zeros((m, 2), dtype=np.float64)
    for ch in range(2):
        n = 0.72 * tail_mid + 0.28 * shaped_noise(m, -0.65, rng)
        env = np.exp(-t * 2.15) * (1.0 - np.exp(-t * 65.0))
        tail = butter_lp(n * env, dark_hz, order=4)
        for d_ms, g in [(28, 0.35), (53, 0.26), (91, 0.22), (147, 0.16), (223, 0.11)]:
            idx = int((d_ms + ch * 6) * SR / 1000.0)
            if idx < m:
                tail[idx] += g
        ir[:, ch] = tail
    ir = butter_hp(ir.T, 28.0, order=2).T
    norm = np.max(np.abs(np.sum(ir, axis=1))) + 1e-9
    return ir / (norm * 0.38)


def convolve_stereo(sig: np.ndarray, ir: np.ndarray, wet: float = 0.28) -> np.ndarray:
    """Stereo wet/dry FFT convolution returning shape (len(sig), 2)."""
    n = sig.shape[0]
    out = np.zeros_like(sig)
    for ch in range(2):
        conv = signal.fftconvolve(sig[:, ch], ir[:, ch], mode="full")[:n]
        out[:, ch] = sig[:, ch] * (1.0 - wet) + conv * wet * 0.22
    return out


def time_varying_lowpass(x: np.ndarray, cutoff_arr: np.ndarray, block: int = 256) -> np.ndarray:
    """Smooth block-interpolated 2-pole lowpass for organic rising tension without LFO wobbles."""
    n = x.shape[0]
    y = np.zeros(n, dtype=np.float64)
    z1 = 0.0
    z2 = 0.0
    for i in range(0, n, block):
        j = min(n, i + block)
        fc = float(np.clip(cutoff_arr[i], 30.0, SR * 0.42))
        a = np.exp(-2.0 * np.pi * fc / SR)
        g = 1.0 - a
        seg = x[i:j]
        for k in range(seg.shape[0]):
            z1 += g * (seg[k] - z1)
            z2 += g * (z1 - z2)
            y[i + k] = z2
    return y


def add_plasma_crackles(
    t: np.ndarray,
    rate_hz_env: np.ndarray,
    amp_env: np.ndarray,
    rng: np.random.Generator,
    lo_hz: float = 900.0,
    hi_hz: float = 4800.0,
) -> np.ndarray:
    """Sparse high-voltage electrical arc snaps (bandpassed micro-bursts, zero hiss)."""
    n = t.shape[0]
    out = np.zeros((n, 2), dtype=np.float64)
    idx = 0
    while idx < n:
        r = max(0.2, float(rate_hz_env[idx]))
        step = int(rng.exponential(SR / r))
        idx += max(step, int(SR * 0.012))
        if idx >= n:
            break
        a = float(amp_env[idx])
        if a < 0.02:
            continue
        dur = int(rng.uniform(0.012, 0.055) * SR)
        end = min(n, idx + dur)
        m = end - idx
        lt = np.arange(m) / SR
        burst = rng.standard_normal(m) * np.exp(-lt * rng.uniform(55.0, 140.0))
        burst = butter_bp(burst, rng.uniform(lo_hz, lo_hz * 1.6), rng.uniform(hi_hz * 0.7, hi_hz), order=3)
        # Tiny sharp transient pop
        burst[: min(12, m)] *= np.linspace(0.2, 1.0, min(12, m))
        burst *= a * rng.uniform(0.35, 1.0)
        pan = rng.uniform(-0.82, 0.82)
        out[idx:end] += pan_stereo(burst, pan)
    return out


def add_fighter_passby(
    t: np.ndarray,
    center_s: float,
    dur_s: float,
    pan_start: float,
    pan_end: float,
    pitch_hz: float,
    gain: float,
    rng: np.random.Generator,
) -> np.ndarray:
    """Filtered Doppler pass-by: rushing ion exhaust + subtle resonant twin-engine whine."""
    n = t.shape[0]
    rel = (t - center_s) / max(dur_s * 0.5, 0.05)
    env = np.exp(-rel * rel * 2.2)
    # Realistic smooth Doppler frequency shift (no cartoon sweep!)
    vel_frac = -np.tanh(rel * 1.4) * 0.14
    freq = pitch_hz * (1.0 + vel_frac)
    phase = 2.0 * np.pi * np.cumsum(freq) / SR
    engine = (np.sin(phase) * 0.35 + np.sin(phase * 1.98) * 0.16)
    engine = butter_bp(engine, pitch_hz * 0.65, pitch_hz * 2.4, order=2)

    rush = butter_bp(shaped_noise(n, -0.55, rng), 260.0, 2100.0, order=3)
    mono = (engine * 0.38 + rush * 0.72) * env * gain
    pan = np.interp(rel, [-1.5, 1.5], [pan_start, pan_end])
    return pan_stereo(mono, pan)


def apply_fade_edges(x: np.ndarray, in_ms: float = 18.0, out_ms: float = 35.0) -> np.ndarray:
    y = x.copy()
    ni = min(y.shape[0], int(SR * in_ms / 1000.0))
    no = min(y.shape[0], int(SR * out_ms / 1000.0))
    if ni > 0:
        y[:ni] *= (0.5 - 0.5 * np.cos(np.linspace(0, np.pi, ni)))[:, None]
    if no > 0:
        y[-no:] *= (0.5 + 0.5 * np.cos(np.linspace(0, np.pi, no)))[:, None]
    return y


def apply_hard_silence(x: np.ndarray, start_s: float, end_s: float, fade_ms: float = 8.0) -> np.ndarray:
    """Exact digital zero vacuum cutout window."""
    y = x.copy()
    s = int(start_s * SR)
    e = int(end_s * SR)
    f = int(fade_ms * SR / 1000.0)
    if s > f:
        y[s - f : s] *= (0.5 + 0.5 * np.cos(np.linspace(0, np.pi, f)))[:, None]
    y[s:e] = 0.0
    if e + f < y.shape[0]:
        y[e : e + f] *= (0.5 - 0.5 * np.cos(np.linspace(0, np.pi, f)))[:, None]
    return y


# ---------------------------------------------------------------------------
# Proof 01: Living Station Hull Flyover (5.0s)
# Deep cavernous rumble + warm sub-bass + 3 gentle Doppler fighter pass-bys
# ---------------------------------------------------------------------------
def build_proof_01() -> np.ndarray:
    rng = np.random.default_rng(1001)
    t = np.arange(N) / SR
    ir = cavern_ir(2.2, seed=21, dark_hz=900.0)

    # Massive hull interior sub-bass bed (33 Hz / 49.5 Hz warm saturated reactor pulse)
    sub_mod = 0.85 + 0.15 * np.sin(2.0 * np.pi * 0.28 * t)
    sub = (np.sin(2.0 * np.pi * 33.0 * t) * 0.58 + np.sin(2.0 * np.pi * 49.5 * t) * 0.24) * sub_mod
    sub = butter_lp(soft_sat(sub, 1.3), 120.0, order=3)

    # Cavernous stereo brown/pink air rumble (zero harsh HF hiss!)
    rum_l = butter_lp(butter_hp(shaped_noise(N, -0.95, rng), 26.0, 2), 210.0, 4)
    rum_r = butter_lp(butter_hp(shaped_noise(N, -0.95, rng), 26.0, 2), 210.0, 4)
    rumble = np.stack([rum_l, rum_r], axis=-1) * 0.58

    # Distant low-mid turbine air convection along trench walls
    mid_l = butter_bp(shaped_noise(N, -0.7, rng), 110.0, 520.0, 3)
    mid_r = butter_bp(shaped_noise(N, -0.7, rng), 110.0, 520.0, 3)
    convect = np.stack([mid_l, mid_r], axis=-1) * 0.11

    mix = pan_stereo(sub * 0.62, 0.0) + rumble + convect

    # Subtle distant metallic structural hull groan
    groan_env = np.exp(-((t - 2.35) ** 2) / 0.55)
    groan = butter_bp(shaped_noise(N, -0.8, rng), 65.0, 165.0, 4) * groan_env * 0.42
    mix += pan_stereo(groan, -0.25)

    # 3 subtle Doppler fighter pair pass-bys synced to the patrolling silhouettes
    mix += add_fighter_passby(t, center_s=1.25, dur_s=1.55, pan_start=-0.78, pan_end=0.72, pitch_hz=310.0, gain=0.22, rng=rng)
    mix += add_fighter_passby(t, center_s=2.85, dur_s=1.70, pan_start=0.80, pan_end=-0.65, pitch_hz=265.0, gain=0.14, rng=rng)
    mix += add_fighter_passby(t, center_s=4.05, dur_s=1.45, pan_start=-0.55, pan_end=0.75, pitch_hz=360.0, gain=0.09, rng=rng)

    mix = convolve_stereo(mix, ir, wet=0.34)
    mix = butter_lp(mix.T, 4200.0, order=3).T
    return apply_fade_edges(mix, in_ms=25.0, out_ms=60.0)


# ---------------------------------------------------------------------------
# Proof 02: Charge -> EXACT 350ms Dead Vacuum Silence -> High-Speed Beam Roar
# Grounded turbine tension + crackling arcs -> silence (1.65-2.00s) -> roar!
# ---------------------------------------------------------------------------
def build_proof_02() -> np.ndarray:
    rng = np.random.default_rng(2002)
    t = np.arange(N) / SR
    ir = cavern_ir(1.9, seed=42, dark_hz=2400.0)
    out = np.zeros((N, 2), dtype=np.float64)

    # ---- PART A: 0.00 -> 1.65s Grounded electromagnetic turbine tension + crackling arcs ----
    chg_u = np.clip(t / 1.65, 0.0, 1.0)
    chg_env = (0.18 + 0.82 * (chg_u ** 1.45)) * (t < 1.66)

    # Filtered harmonic mechanical turbine bed (NO cartoon sine siren!)
    base_f = 42.0 + 48.0 * (chg_u ** 1.6)
    ph = 2.0 * np.pi * np.cumsum(base_f) / SR
    turb_raw = (
        np.sin(ph) * 0.50
        + np.sin(ph * 1.503) * 0.24
        + np.sin(ph * 2.01) * 0.16
        + np.sin(ph * 3.005) * 0.09
    )
    turb = time_varying_lowpass(soft_sat(turb_raw, 1.5), 110.0 + 520.0 * (chg_u ** 1.8))

    # Pressurized magnetic wind/roar climbing smoothly into the cutout
    mag_l = time_varying_lowpass(butter_hp(shaped_noise(N, -0.6, rng), 35.0, 2), 180.0 + 1850.0 * (chg_u ** 2.0))
    mag_r = time_varying_lowpass(butter_hp(shaped_noise(N, -0.6, rng), 35.0, 2), 180.0 + 1850.0 * (chg_u ** 2.0))
    part_a = (pan_stereo(turb * 0.62, 0.0) + np.stack([mag_l, mag_r], axis=-1) * 0.42) * chg_env[:, None]

    # Crackling high-voltage plasma arcs ramping along the 8 ribs
    arc_rate = 6.0 + 28.0 * (chg_u ** 1.6)
    arc_amp = (0.15 + 0.85 * chg_u) * (t < 1.65)
    part_a += add_plasma_crackles(t, arc_rate, arc_amp, rng, lo_hz=900.0, hi_hz=5200.0) * 0.48
    part_a = convolve_stereo(part_a, ir, wet=0.22)

    # ---- PART B: 2.00 -> 5.00s Thunderous composite plasma roar + sub-bass punch (NO LFO wobble!) ----
    tb = np.maximum(0.0, t - 2.0)
    active_b = t >= 2.0

    # Massive initial ignition sub-bass thump (36-52 Hz) + bright crisp broadband transient snap
    punch_env = np.exp(-tb * 4.6) * active_b
    punch_sub = np.sin(2.0 * np.pi * (52.0 * np.exp(-tb * 2.2) + 34.0) * tb) * punch_env * 0.95
    snap_env = np.exp(-tb * 18.0) * active_b
    snap = butter_bp(shaped_noise(N, -0.35, rng), 450.0, 4600.0, order=3) * snap_env * 0.72

    # Sustained high-speed composite plasma lance roar (correlated mid/side stereo pink/brown noise)
    beam_env = (1.0 - np.exp(-tb * 22.0)) * active_b * (0.85 + 0.25 * np.clip(tb / 3.0, 0.0, 1.0))
    n_lo = ms_noise(N, -0.85, rng, width=0.22)
    n_mid = ms_noise(N, -0.45, rng, width=0.45)
    n_hi = ms_noise(N, -0.35, rng, width=0.52)
    roar_st = np.stack([
        butter_lp(butter_hp(n_lo[:, 0], 28.0, 2), 260.0, 4) * 0.75
        + butter_bp(n_mid[:, 0], 220.0, 1950.0, 3) * 0.55
        + butter_bp(n_hi[:, 0], 1800.0, 4800.0, 3) * 0.16,
        butter_lp(butter_hp(n_lo[:, 1], 28.0, 2), 260.0, 4) * 0.75
        + butter_bp(n_mid[:, 1], 220.0, 1950.0, 3) * 0.55
        + butter_bp(n_hi[:, 1], 1800.0, 4800.0, 3) * 0.16,
    ], axis=-1)

    # Constant visceral sub-bass spine beneath beam
    beam_sub = (np.sin(2.0 * np.pi * 38.0 * tb) * 0.52 + np.sin(2.0 * np.pi * 57.0 * tb) * 0.20)
    beam_sub = butter_lp(soft_sat(beam_sub, 1.4), 140.0, 3)

    # High-speed air/plasma shearing crackle as camera flies alongside beam
    beam_crackle = add_plasma_crackles(t, np.full(N, 14.0), active_b.astype(np.float64) * 0.36, rng, 1100.0, 4600.0)

    part_b = (roar_st * 0.72 + pan_stereo(beam_sub * 0.65, 0.0)) * beam_env[:, None]
    part_b += pan_stereo(punch_sub + snap, 0.0) + beam_crackle * 0.32

    out = part_a + part_b
    out = butter_lp(out.T, 6200.0, order=3).T
    # Enforce exact 350 ms digital vacuum silence window (1.650s -> 2.000s)!
    out = apply_hard_silence(out, start_s=1.65, end_s=2.00, fade_ms=8.0)
    return apply_fade_edges(out, in_ms=15.0, out_ms=45.0)


# ---------------------------------------------------------------------------
# Proof 03: Planet Obliteration (5.0s)
# Tectonic crunch & drill -> colossal delayed detonation boom -> debris wash -> eerie drop
# ---------------------------------------------------------------------------
def build_proof_03() -> np.ndarray:
    rng = np.random.default_rng(3003)
    t = np.arange(N) / SR
    ir = cavern_ir(2.6, seed=77, dark_hz=1200.0)

    # ---- 0.00 -> 2.20s Roaring plasma drill + tectonic rock crunch ----
    drill_env = np.clip(1.0 - (t - 1.95) / 0.35, 0.0, 1.0) * (t < 2.35)
    n_dr = ms_noise(N, -0.55, rng, width=0.38)
    drill_st = np.stack([butter_bp(n_dr[:, 0], 90.0, 1400.0, 3), butter_bp(n_dr[:, 1], 90.0, 1400.0, 3)], axis=-1)
    drill_sub = butter_lp(soft_sat(np.sin(2.0 * np.pi * 41.0 * t), 1.5), 110.0, 3) * 0.45
    drill = (drill_st * 0.42 + pan_stereo(drill_sub, -0.14)) * drill_env[:, None]

    # Tectonic grinding crust fractures building from 0.4s -> 2.2s
    crunch_rate = 3.0 + 18.0 * np.clip(t / 2.15, 0.0, 1.0) ** 1.5
    crunch_amp = np.clip(t / 1.8, 0.0, 1.0) * (t < 2.25)
    crunch = add_plasma_crackles(t, crunch_rate, crunch_amp, rng, lo_hz=90.0, hi_hz=950.0) * 0.90
    crunch_body = butter_lp(shaped_noise(N, -0.85, rng), 320.0, 4) * (crunch_amp ** 1.4) * 0.45

    # ---- 2.22s -> Colossal delayed low-end detonation shockwave (NO slide-whistle!) ----
    td = np.maximum(0.0, t - 2.22)
    on_d = t >= 2.22

    # Deep sub-bass seismic chest slam (30-50 Hz layered low rumble, smooth decay)
    boom_env = np.exp(-td * 1.15) * (1.0 - np.exp(-td * 32.0)) * on_d
    sub_boom = (
        np.sin(2.0 * np.pi * 32.0 * td) * 0.65
        + np.sin(2.0 * np.pi * 44.0 * td) * 0.35
        + np.sin(2.0 * np.pi * 58.0 * td) * 0.14
    ) * boom_env
    sub_boom = butter_lp(soft_sat(sub_boom, 1.8), 115.0, order=3)

    # Wide broadband explosion blast wave (correlated brown/pink noise roar, low-passed smoothly over time)
    blast_cut = 3200.0 * np.exp(-td * 0.72) + 180.0
    n_bl = ms_noise(N, -0.75, rng, width=0.35)
    blast_l = time_varying_lowpass(butter_hp(n_bl[:, 0], 24.0, 2), blast_cut)
    blast_r = time_varying_lowpass(butter_hp(n_bl[:, 1], 24.0, 2), blast_cut)
    blast_env = np.exp(-td * 0.85) * (1.0 - np.exp(-td * 48.0)) * on_d
    blast = np.stack([blast_l, blast_r], axis=-1) * blast_env[:, None] * 1.15

    # Planar shockwave ring whoosh ripping past camera at ~3.35s
    ring_rel = (t - 3.35) / 0.42
    ring_env = np.exp(-ring_rel * ring_rel * 1.9)
    ring_noise = butter_bp(shaped_noise(N, -0.45, rng), 180.0, 2600.0, 3) * ring_env * 0.58
    ring_pan = np.clip(ring_rel * 0.75, -0.9, 0.9)
    ring = pan_stereo(ring_noise, ring_pan)

    # Crackling debris wash fading after shockwave into eerie cavernous deep-space rumble
    deb_rate = 24.0 * np.exp(-td * 0.75) * on_d + 2.5 * (t > 4.0)
    deb_amp = np.exp(-td * 0.95) * on_d * 0.55
    debris = add_plasma_crackles(t, deb_rate, deb_amp, rng, lo_hz=260.0, hi_hz=2800.0) * 0.52

    # Sudden eerie drop-off around 4.10s leaving cavernous dark low rumble
    after_duck = np.where(t < 4.05, 1.0, 0.24 + 0.76 * np.exp(-(t - 4.05) * 4.5))
    eerie_sub = butter_lp(shaped_noise(N, -1.0, rng), 95.0, 4) * 0.28 * np.clip((t - 3.6) / 0.6, 0.0, 1.0)
    eerie = pan_stereo(eerie_sub, 0.0)

    mix = drill + crunch + pan_stereo(crunch_body, 0.0)
    mix += (pan_stereo(sub_boom * 1.10, 0.0) + blast + ring + debris) * after_duck[:, None] + eerie
    mix = convolve_stereo(mix, ir, wet=0.30)
    mix = butter_lp(mix.T, 5400.0, order=3).T
    return apply_fade_edges(mix, in_ms=20.0, out_ms=100.0)


# ---------------------------------------------------------------------------
# Write Float32 WAV + 2-Pass FFmpeg BS.1770-4 Mastering (-15.0 LUFS, zero clip)
# ---------------------------------------------------------------------------
def write_and_master(audio: np.ndarray, out_wav: Path, target_lufs: float = -15.0, target_tp: float = -1.5) -> dict:
    out_wav.parent.mkdir(parents=True, exist_ok=True)
    raw_wav = out_wav.with_suffix(".raw.wav")
    # Pre-normalize to avoid hitting float ceiling before loudnorm
    peak = float(np.max(np.abs(audio))) + 1e-9
    scaled = (audio / peak * 0.85).astype(np.float32)
    wavfile.write(str(raw_wav), SR, scaled)

    # Pass 1: measure EBU R128 / BS.1770-4 loudness
    p1 = subprocess.run(
        [
            "ffmpeg", "-y", "-hide_banner", "-i", str(raw_wav),
            "-af", f"loudnorm=I={target_lufs}:TP={target_tp}:LRA=14:print_format=json",
            "-f", "null", "-",
        ],
        capture_output=True, text=True, check=True,
    )
    m = re.search(r"\{[^{}]*\"input_i\"[^{}]*\}", p1.stderr, re.DOTALL)
    if not m:
        raise RuntimeError(f"Failed to parse loudnorm pass 1 output:\n{p1.stderr[-500:]}")
    stats = json.loads(m.group(0))

    # Pass 2: apply linear gain normalization + true-peak safety limiter (preserves vacuum silence!)
    flt = (
        f"loudnorm=I={target_lufs}:TP={target_tp}:LRA=14:"
        f"measured_I={stats['input_i']}:measured_TP={stats['input_tp']}:"
        f"measured_LRA={stats['input_lra']}:measured_thresh={stats['input_thresh']}:"
        f"offset={stats['target_offset']}:linear=true:print_format=summary"
    )
    subprocess.run(
        [
            "ffmpeg", "-y", "-v", "error", "-i", str(raw_wav),
            "-af", flt, "-ar", str(SR), "-ac", "2", "-c:a", "pcm_s24le", str(out_wav),
        ],
        check=True,
    )
    raw_wav.unlink(missing_ok=True)
    return stats


def main() -> int:
    out_dir = Path("target/v2_proof/audio")
    out_dir.mkdir(parents=True, exist_ok=True)

    jobs = [
        ("proof_01_living_station.wav", build_proof_01),
        ("proof_02_charge_and_beam_chase.wav", build_proof_02),
        ("proof_03_planet_obliteration.wav", build_proof_03),
    ]
    for name, fn in jobs:
        sig = fn()
        wav_path = out_dir / name
        stats = write_and_master(sig, wav_path, target_lufs=-15.0, target_tp=-1.5)
        print(f"[audio_v2] wrote {wav_path} | raw_I={stats['input_i']} LUFS, raw_TP={stats['input_tp']} dBTP")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
