#!/usr/bin/env python3
"""Compare L / R / mix quality metrics for a stereo WAV (DEV-163).

Stdlib only. Intended for Phase 0 mic-channel decisions on CoreS3 recordings.
"""

from __future__ import annotations

import argparse
import math
import struct
import sys
import tempfile
import wave
from dataclasses import dataclass
from pathlib import Path


CLIP_ABS_16 = 32767
NOISE_FLOOR_PERCENTILE = 10.0
FRAME_MS = 20.0


@dataclass(frozen=True)
class ChannelMetrics:
    name: str
    sample_count: int
    rms: float
    rms_dbfs: float
    noise_floor: float
    noise_floor_dbfs: float
    clip_count: int
    clip_rate: float


def _dbfs(amplitude: float) -> float:
    if amplitude <= 0.0:
        return float("-inf")
    return 20.0 * math.log10(amplitude / CLIP_ABS_16)


def _percentile(sorted_values: list[float], pct: float) -> float:
    if not sorted_values:
        return 0.0
    if len(sorted_values) == 1:
        return sorted_values[0]
    rank = (pct / 100.0) * (len(sorted_values) - 1)
    lo = int(math.floor(rank))
    hi = int(math.ceil(rank))
    if lo == hi:
        return sorted_values[lo]
    weight = rank - lo
    return sorted_values[lo] * (1.0 - weight) + sorted_values[hi] * weight


def _frame_rms_values(samples: list[float], frame_len: int) -> list[float]:
    if frame_len <= 0:
        return []
    values: list[float] = []
    for start in range(0, len(samples), frame_len):
        frame = samples[start : start + frame_len]
        if not frame:
            continue
        mean_sq = sum(s * s for s in frame) / len(frame)
        values.append(math.sqrt(mean_sq))
    return values


def metrics_for(name: str, samples: list[float], sample_rate: int) -> ChannelMetrics:
    if not samples:
        return ChannelMetrics(
            name=name,
            sample_count=0,
            rms=0.0,
            rms_dbfs=float("-inf"),
            noise_floor=0.0,
            noise_floor_dbfs=float("-inf"),
            clip_count=0,
            clip_rate=0.0,
        )

    mean_sq = sum(s * s for s in samples) / len(samples)
    rms = math.sqrt(mean_sq)
    clip_count = sum(1 for s in samples if abs(s) >= CLIP_ABS_16)
    frame_len = max(1, int(sample_rate * FRAME_MS / 1000.0))
    frame_rms = sorted(_frame_rms_values(samples, frame_len))
    noise_floor = _percentile(frame_rms, NOISE_FLOOR_PERCENTILE)

    return ChannelMetrics(
        name=name,
        sample_count=len(samples),
        rms=rms,
        rms_dbfs=_dbfs(rms),
        noise_floor=noise_floor,
        noise_floor_dbfs=_dbfs(noise_floor),
        clip_count=clip_count,
        clip_rate=clip_count / len(samples),
    )


def read_stereo_pcm16(path: Path) -> tuple[int, list[float], list[float]]:
    with wave.open(str(path), "rb") as wav:
        channels = wav.getnchannels()
        sample_width = wav.getsampwidth()
        sample_rate = wav.getframerate()
        frame_count = wav.getnframes()
        raw = wav.readframes(frame_count)

    if channels != 2:
        raise ValueError(f"expected stereo (2 channels), got {channels}")
    if sample_width != 2:
        raise ValueError(f"expected 16-bit PCM (sampwidth=2), got {sample_width}")

    sample_count = frame_count * channels
    unpack = struct.unpack(f"<{sample_count}h", raw)
    left = [float(unpack[i]) for i in range(0, sample_count, 2)]
    right = [float(unpack[i]) for i in range(1, sample_count, 2)]
    return sample_rate, left, right


def mix_channels(left: list[float], right: list[float]) -> list[float]:
    return [(l + r) / 2.0 for l, r in zip(left, right, strict=True)]


def format_dbfs(value: float) -> str:
    if math.isinf(value):
        return "-inf"
    return f"{value:8.2f}"


def print_report(
    path: Path,
    sample_rate: int,
    channels: list[ChannelMetrics],
) -> None:
    print(f"file: {path}")
    print(f"sample_rate: {sample_rate}")
    print(
        f"noise_floor: {NOISE_FLOOR_PERCENTILE:g}th percentile of "
        f"{FRAME_MS:g} ms frame RMS"
    )
    print()
    header = (
        f"{'ch':<5} {'n':>10} {'rms':>12} {'rms_dBFS':>10} "
        f"{'noise':>12} {'noise_dBFS':>10} {'clips':>8} {'clip_rate':>10}"
    )
    print(header)
    print("-" * len(header))
    for m in channels:
        print(
            f"{m.name:<5} {m.sample_count:10d} {m.rms:12.2f} "
            f"{format_dbfs(m.rms_dbfs):>10} {m.noise_floor:12.2f} "
            f"{format_dbfs(m.noise_floor_dbfs):>10} {m.clip_count:8d} "
            f"{m.clip_rate:10.4%}"
        )


def write_probe_wav(path: Path, sample_rate: int = 16000, seconds: float = 0.25) -> None:
    """Stereo fixture: louder sine on L, quieter sine on R, one clipped sample on L."""
    n = int(sample_rate * seconds)
    frames = bytearray()
    for i in range(n):
        t = i / sample_rate
        left = int(20000 * math.sin(2 * math.pi * 440 * t))
        right = int(2000 * math.sin(2 * math.pi * 880 * t))
        if i == n // 2:
            left = CLIP_ABS_16
        frames.extend(struct.pack("<hh", left, right))

    path.parent.mkdir(parents=True, exist_ok=True)
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(2)
        wav.setsampwidth(2)
        wav.setframerate(sample_rate)
        wav.writeframes(bytes(frames))


def analyze(path: Path) -> list[ChannelMetrics]:
    sample_rate, left, right = read_stereo_pcm16(path)
    mixed = mix_channels(left, right)
    report = [
        metrics_for("L", left, sample_rate),
        metrics_for("R", right, sample_rate),
        metrics_for("mix", mixed, sample_rate),
    ]
    print_report(path, sample_rate, report)
    return report


def self_test(tmp_dir: Path) -> int:
    probe = tmp_dir / "stereo_probe.wav"
    write_probe_wav(probe)
    report = {m.name: m for m in analyze(probe)}

    errors: list[str] = []
    if not (report["L"].rms > report["R"].rms > 0):
        errors.append("expected L RMS > R RMS > 0 on probe fixture")
    if report["L"].clip_count < 1:
        errors.append("expected at least one clipped sample on L")
    if report["R"].clip_count != 0:
        errors.append("expected no clipped samples on R")
    if not (report["R"].rms < report["mix"].rms < report["L"].rms):
        errors.append("expected R < mix < L for RMS on probe fixture")

    if errors:
        for err in errors:
            print(f"SELF-TEST FAIL: {err}", file=sys.stderr)
        return 1

    print("SELF-TEST PASS")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Print RMS, noise floor, and clip rate for L / R / mix of a stereo WAV."
    )
    parser.add_argument(
        "wav",
        nargs="?",
        type=Path,
        help="path to a 16-bit stereo WAV",
    )
    parser.add_argument(
        "--self-test",
        action="store_true",
        help="write a small stereo probe WAV and check L/R/mix metrics",
    )
    parser.add_argument(
        "--write-probe",
        type=Path,
        metavar="PATH",
        help="write a deterministic stereo probe WAV and exit",
    )
    args = parser.parse_args(argv)

    if args.write_probe is not None:
        write_probe_wav(args.write_probe)
        print(f"wrote {args.write_probe}")
        return 0

    if args.self_test:
        with tempfile.TemporaryDirectory(prefix="analyze_wav_") as tmp:
            return self_test(Path(tmp))

    if args.wav is None:
        parser.error("wav path is required unless --self-test or --write-probe is set")

    try:
        analyze(args.wav)
    except (OSError, ValueError, struct.error, wave.Error, EOFError) as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
