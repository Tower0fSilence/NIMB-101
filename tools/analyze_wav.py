#!/usr/bin/env python3
"""Pure-Python analysis for NIMB-101 offline renders.

No numpy/scipy are installed in this environment, so this uses a small
iterative radix-2 FFT and the standard-library ``wave`` module.  It reports
the things peak/RMS alone missed in the E2 verification: whether a render is
self-oscillating, where its dominant pitch sits, whether more than one tone
is present, and how much of the energy is high-band hiss.

Usage:
    python tools/analyze_wav.py render.wav
    python tools/analyze_wav.py --offset 2 --window 1 --json render.wav
"""
from __future__ import annotations

import argparse
import json
import math
import sys
import wave
from typing import Dict, List, Sequence


def db(x: float) -> float:
    return 20.0 * math.log10(x) if x > 0.0 else -120.0


def rms(samples: Sequence[float]) -> float:
    if not samples:
        return 0.0
    return math.sqrt(sum(x * x for x in samples) / len(samples))


def read_wav_channel(path: str, channel: int = 0) -> tuple[int, List[float]]:
    """Read one channel.  Averaging L+R is wrong for this stereo feedback board:
    anti-phase energy can cancel and leave only hiss in the 'mono' spectrum."""
    with wave.open(path, "rb") as w:
        rate = w.getframerate()
        channels = w.getnchannels()
        width = w.getsampwidth()
        frames = w.readframes(w.getnframes())
    if width != 2:
        raise ValueError("only 16-bit PCM WAV files are supported")
    raw = list(frames)
    count = len(raw) // 2
    out: List[float] = []
    for i in range(count):
        lo = raw[2 * i]
        hi = raw[2 * i + 1]
        v = lo | (hi << 8)
        if v >= 0x8000:
            v -= 0x10000
        out.append(v / 32768.0)
    if channels == 2:
        if channel == 0:
            out = out[0::2]
        elif channel == 1:
            out = out[1::2]
        elif channel == 2:
            out = [(out[2 * i] + out[2 * i + 1]) * 0.5 for i in range(count // 2)]
        else:
            raise ValueError("channel must be 0 (left), 1 (right) or 2 (average)")
    elif channels != 1:
        raise ValueError(f"unsupported channel count: {channels}")
    return rate, out


def read_wav_mono(path: str) -> tuple[int, List[float]]:
    """Backwards-compatible name; callers that care should use read_wav_channel."""
    return read_wav_channel(path, 0)


def fft(a: List[complex]) -> None:
    """In-place iterative radix-2 Cooley-Tukey FFT."""
    n = len(a)
    if n & (n - 1):
        raise ValueError("FFT length must be a power of two")
    j = 0
    for i in range(1, n):
        bit = n >> 1
        while j & bit:
            j ^= bit
            bit >>= 1
        j ^= bit
        if i < j:
            a[i], a[j] = a[j], a[i]
    length = 2
    while length <= n:
        ang = -2.0 * math.pi / length
        wlen = complex(math.cos(ang), math.sin(ang))
        half = length >> 1
        for i in range(0, n, length):
            w = 1.0 + 0.0j
            for k in range(i, i + half):
                u = a[k]
                v = a[k + half] * w
                a[k] = u + v
                a[k + half] = u - v
                w *= wlen
        length <<= 1


def spectrum(samples: Sequence[float], rate: int, n: int = 8192) -> Dict[str, object]:
    if len(samples) < n:
        n = 1 << (len(samples) - 1).bit_length()
        n = max(16, min(n, 8192))
    if len(samples) < n:
        return {"error": "render shorter than the analysis window"}
    segment = list(samples[-n:])  # caller slices the wanted offset already
    mean = sum(segment) / n
    win = [0.5 - 0.5 * math.cos(2.0 * math.pi * i / (n - 1)) for i in range(n)]
    data = [complex((segment[i] - mean) * win[i], 0.0) for i in range(n)]
    fft(data)

    mags = [math.hypot(z.real, z.imag) / (n * 0.5) for z in data[: n // 2 + 1]]
    bin_hz = rate / n
    lo = max(1, int(20.0 / bin_hz))
    hi = min(len(mags) - 1, int(16000.0 / bin_hz))
    peak_i = max(range(lo, hi + 1), key=lambda i: mags[i])
    peak_hz = peak_i * bin_hz

    total = sum(m * m for m in mags[lo : hi + 1])
    centroid = sum(i * bin_hz * m * m for i, m in enumerate(mags[lo : hi + 1], lo)) / total if total else 0.0

    def band(a: float, b: float) -> float:
        ia = max(lo, int(a / bin_hz))
        ib = min(hi, int(b / bin_hz))
        return sum(m * m for m in mags[ia : ib + 1])

    bass = band(20.0, 500.0)
    mid = band(500.0, 2000.0)
    upper = band(2000.0, 6000.0)
    hiss = band(6000.0, 8000.0)
    air = band(8000.0, 16000.0)
    # The deliberately broad five-band split used to check the wall-of-sound
    # claim: bottom, low mids, upper mids, presence and air.
    low = band(20.0, 60.0)
    low_mid = band(60.0, 250.0)
    upper_mid = band(250.0, 2000.0)
    presence = band(2000.0, 8000.0)

    # Local maxima, at least 25 Hz apart, for the beating/multiple-tone check.
    peaks: List[tuple[float, float]] = []
    for i in range(lo + 1, hi):
        if mags[i] > mags[i - 1] and mags[i] >= mags[i + 1]:
            hz = i * bin_hz
            if not peaks or hz - peaks[-1][0] >= 25.0:
                peaks.append((hz, mags[i]))
    peaks.sort(key=lambda p: p[1], reverse=True)
    top = [{"hz": round(hz, 1), "db": round(db(m / max(mags[peak_i], 1e-12)), 1)}
           for hz, m in peaks[:5]]

    return {
        "fft_size": n,
        "bin_hz": round(bin_hz, 2),
        "peak_hz": round(peak_hz, 1),
        "peak_db": round(db(mags[peak_i]), 1),
        "centroid_hz": round(centroid, 1),
        "top_peaks": top,
        "bands_db": {
            "20_500": round(db(math.sqrt(bass)), 1),
            "500_2000": round(db(math.sqrt(mid)), 1),
            "2000_6000": round(db(math.sqrt(upper)), 1),
            "6000_8000": round(db(math.sqrt(hiss)), 1),
            "8000_16000": round(db(math.sqrt(air)), 1),
        },
        "bands5_db": {
            "20_60": round(db(math.sqrt(low)), 1),
            "60_250": round(db(math.sqrt(low_mid)), 1),
            "250_2000": round(db(math.sqrt(upper_mid)), 1),
            "2000_8000": round(db(math.sqrt(presence)), 1),
            "8000_16000": round(db(math.sqrt(air)), 1),
        },
        "hiss_ratio_db": round(db(math.sqrt(hiss / total)) if total else -120.0, 1),
        "air_ratio_db": round(db(math.sqrt(air / total)) if total else -120.0, 1),
    }


def analyse(path: str, offset: float, window: float, fft_n: int,
            channel: int = 0) -> Dict[str, object]:
    rate, mono = read_wav_channel(path, min(channel, 2))
    if channel == 3:
        _, right = read_wav_channel(path, 1)
        start = max(0, int(offset * rate))
        stop = min(len(mono), int((offset + window) * rate) if window > 0 else len(mono))
        if rms(right[start:stop]) > rms(mono[start:stop]):
            mono = right
    total_seconds = len(mono) / rate
    start = max(0, int(offset * rate))
    stop = min(len(mono), int((offset + window) * rate) if window > 0 else len(mono))
    seg = mono[start:stop]
    peak = max((abs(x) for x in seg), default=0.0)
    out: Dict[str, object] = {
        "file": path,
        "rate": rate,
        "seconds": round(total_seconds, 3),
        "window": [round(start / rate, 3), round(stop / rate, 3)],
        "peak_dbfs": round(db(peak), 1),
        "rms_dbfs": round(db(rms(seg)), 1),
        "spectrum": spectrum(seg, rate, fft_n),
    }
    return out


def main(argv: Sequence[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("wav")
    ap.add_argument("--offset", type=float, default=2.0,
                    help="seconds into the render to analyse (default: 2)")
    ap.add_argument("--window", type=float, default=1.0,
                    help="analysis window in seconds; 0 means to the end")
    ap.add_argument("--fft", type=int, default=8192, help="FFT size, power of two")
    ap.add_argument("--channel", type=int, choices=(0, 1, 2, 3), default=0,
                    help="0 left (default), 1 right, 2 L+R average, 3 loudest")
    ap.add_argument("--json", action="store_true", help="emit JSON only")
    args = ap.parse_args(argv)
    result = analyse(args.wav, args.offset, args.window, args.fft, args.channel)
    if args.json:
        print(json.dumps(result, indent=2, sort_keys=True))
        return 0
    sp = result["spectrum"]
    print(f"{result['file']}: {result['seconds']:.2f} s @ {result['rate']} Hz")
    print(f"  window {result['window'][0]:.2f}-{result['window'][1]:.2f} s"
          f"  peak {result['peak_dbfs']:.1f} dBFS  RMS {result['rms_dbfs']:.1f} dBFS")
    if not isinstance(sp, dict) or "error" in sp:
        print(f"  spectrum: {sp}")
        return 0
    print(f"  dominant {sp['peak_hz']:.1f} Hz ({sp['peak_db']:.1f} dB),"
          f" centroid {sp['centroid_hz']:.1f} Hz")
    print("  strongest partials: " + ", ".join(
        f"{p['hz']:.0f} Hz ({p['db']:.0f} dB)" for p in sp["top_peaks"]))
    bands = sp["bands_db"]
    print("  bands: " + "  ".join(f"{k} {v:.1f} dB" for k, v in bands.items()))
    bands5 = sp["bands5_db"]
    print("  five-band: " + "  ".join(f"{k} {v:.1f} dB" for k, v in bands5.items()))
    print(f"  6-8 kHz hiss share: {sp['hiss_ratio_db']:.1f} dB")
    return 0


if __name__ == "__main__":
    sys.exit(main())
