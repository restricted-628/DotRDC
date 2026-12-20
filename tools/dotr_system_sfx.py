#!/usr/bin/env python3
"""Extract SYSTEM0.GRP PS2 ADPCM entries as mono PCM16 WAV files."""

from __future__ import annotations

import argparse
import math
import struct
import wave
from pathlib import Path


DATA_OFFSET = 0x800
COEFFICIENTS = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))


def clamp16(value: int) -> int:
    return max(-32768, min(32767, value))


def decode_psx_adpcm(data: bytes) -> list[int]:
    samples: list[int] = []
    previous_1 = 0
    previous_2 = 0
    for offset in range(0, len(data) - 15, 16):
        block = data[offset : offset + 16]
        predictor = block[0] >> 4
        shift = block[0] & 0x0F
        if predictor >= len(COEFFICIENTS):
            predictor = 0
        coefficient_1, coefficient_2 = COEFFICIENTS[predictor]
        for packed in block[2:]:
            for nibble in (packed & 0x0F, packed >> 4):
                if nibble >= 8:
                    nibble -= 16
                sample = (nibble << 12) >> shift
                sample += (previous_1 * coefficient_1 + previous_2 * coefficient_2 + 32) >> 6
                sample = clamp16(sample)
                samples.append(sample)
                previous_2 = previous_1
                previous_1 = sample
    return samples


def rms(samples: list[int]) -> int:
    if not samples:
        return 0
    return int(math.sqrt(sum(sample * sample for sample in samples) / len(samples)))


def write_wav(path: Path, rate: int, samples: list[int]) -> None:
    payload = struct.pack(f"<{len(samples)}h", *samples)
    with wave.open(str(path), "wb") as output:
        output.setnchannels(1)
        output.setsampwidth(2)
        output.setframerate(rate)
        output.writeframes(payload)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    data = args.archive.read_bytes()
    count = struct.unpack_from("<I", data, 0)[0]
    if not 0 < count <= 256:
        raise SystemExit(f"invalid SYSTEM0.GRP entry count: {count}")

    entries: list[tuple[int, int, int, int]] = []
    for index in range(count):
        volume, pan, pitch, flags, block_offset = struct.unpack_from(
            "<BBHHH", data, 8 + index * 8
        )
        entries.append((volume, pan, pitch, block_offset))

    args.output.mkdir(parents=True, exist_ok=True)
    for index, (volume, pan, pitch, block_offset) in enumerate(entries):
        start = DATA_OFFSET + block_offset * 16
        later_offsets = [entry[3] for entry in entries if entry[3] > block_offset]
        end = DATA_OFFSET + min(later_offsets) * 16 if later_offsets else len(data)
        samples = decode_psx_adpcm(data[start:end])
        rate = max(8000, round(48000 * pitch / 4096))
        path = args.output / f"sfx_{index:02d}.wav"
        write_wav(path, rate, samples)
        duration_ms = len(samples) * 1000 / rate
        print(
            f"{index:02d}: rate={rate:5d} Hz samples={len(samples):6d} "
            f"duration={duration_ms:7.2f} ms rms={rms(samples):5d} "
            f"volume={volume:3d} pan={pan:3d}"
        )


if __name__ == "__main__":
    main()
