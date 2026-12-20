#!/usr/bin/env python3
"""Validate native title-screen assets before building a Dreamcast disc."""

from __future__ import annotations

import argparse
import struct
from pathlib import Path


SAMPLE_RATE = 48_000
BACKGROUND_BYTES = 640 * 480 * 2


def validate_pcm(path: Path) -> None:
    with path.open("rb") as stream:
        header = stream.read(16)
    if len(header) != 16:
        raise ValueError("PCM header is truncated")

    data_bytes, frames, loop_start, loop_end = struct.unpack("<4I", header)
    if data_bytes != frames * 4:
        raise ValueError("expected stereo PCM16: data byte count is not frames * 4")
    if not 0 <= loop_start <= loop_end <= frames:
        raise ValueError("invalid loop points")
    if path.stat().st_size < 16 + data_bytes:
        raise ValueError("PCM payload is truncated")

    print(f"PCM: {path}")
    print(
        "  format: signed little-endian stereo PCM16; "
        f"playback rate established by PS2 AutoDMA: {SAMPLE_RATE} Hz"
    )
    print(f"  frames: {frames:,} ({frames / SAMPLE_RATE:.2f} seconds before looping)")
    print(f"  loop: {loop_start:,}..{loop_end:,}")
    print(f"  loop seconds: {loop_start / SAMPLE_RATE:.2f}..{loop_end / SAMPLE_RATE:.2f}")


def validate_background(path: Path) -> None:
    actual = path.stat().st_size
    if actual != BACKGROUND_BYTES:
        raise ValueError(
            f"RGB565 background must be {BACKGROUND_BYTES} bytes, got {actual}"
        )
    print(f"RGB565 background: {path} ({actual:,} bytes)")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pcm", type=Path)
    parser.add_argument("--background", type=Path)
    args = parser.parse_args()

    validate_pcm(args.pcm)
    if args.background:
        validate_background(args.background)


if __name__ == "__main__":
    main()
