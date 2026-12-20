#!/usr/bin/env python3
"""Transcode retail movie 2 (EDMV_A5.PSS) to bounded Dreamcast streams."""
import argparse
import ctypes
import hashlib
import json
import struct
import subprocess
from pathlib import Path

import numpy as np

WIDTH, HEIGHT, TEX_WIDTH, TEX_HEIGHT, FPS = 320, 224, 512, 256, 15
FRAME_BYTES = TEX_WIDTH * TEX_HEIGHT * 2
PCM_PREFIX = 2048
SOURCE_SHA = '217e3301eebe772168ed78fdff0808c43af06d498bc61460d381d7a43283b3da'


def extract_pcm(pss, destination):
    # MPEG-PS private stream 1 packets carry the Sony stereo PCM substream.
    # Parse packet lengths instead of searching through video payload bytes.
    audio = bytearray()
    pos = 0
    while pos + 6 <= len(pss):
        assert pss[pos:pos + 3] == b'\0\0\1', hex(pos)
        stream = pss[pos + 3]
        if stream == 0xba:
            pos += 14 + (pss[pos + 13] & 7)
            continue
        if stream == 0xb9:
            break
        end = pos + 6 + int.from_bytes(pss[pos + 4:pos + 6], 'big')
        assert pos < end <= len(pss)
        if stream == 0xbd:
            payload = pos + 9 + pss[pos + 8]
            assert pss[payload:payload + 4] == b'\xff\xa0\0\0'
            audio.extend(pss[payload + 4:end])
        pos = end
    assert audio[:4] == b'SShd' and audio[32:36] == b'SSbd'
    size, encoding, rate, channels, interleave = struct.unpack_from('<5I', audio, 4)
    assert (size, encoding, rate, channels, interleave) == (24, 1, 48000, 2, 512)
    sample_bytes, = struct.unpack_from('<I', audio, 36)
    assert 0 < sample_bytes <= len(audio) - 40 and sample_bytes % (2 * interleave) == 0
    stereo = np.frombuffer(audio, dtype='<i2', count=sample_bytes // 2, offset=40).reshape(-1, 2, interleave // 2)
    stereo = stereo.transpose(0, 2, 1).reshape(-1, 2)
    # The current AICA worker accepts 24 kHz interleaved s16 stereo.
    reduced = ((stereo[::2].astype(np.int32) + stereo[1::2].astype(np.int32)) // 2).astype('<i2')
    assert len(reduced) == 120 * 24000
    with destination.open('wb') as output:
        output.write(struct.pack('<4I', reduced.nbytes, len(reduced), 0, 0))
        output.write(bytes(PCM_PREFIX - 16))
        output.write(reduced.tobytes())
    return len(reduced)


def build(video, out, ffmpeg, library):
    source = video.read_bytes()
    assert len(source) == 146751492 and hashlib.sha256(source).hexdigest() == SOURCE_SHA
    asset = out / 'disc/ASSETS/LANCEND.VID'
    asset.parent.mkdir(parents=True, exist_ok=True)
    pcm = out / 'disc/audio/0090.pcm'
    pcm.parent.mkdir(parents=True, exist_ok=True)
    samples = extract_pcm(source, pcm)
    lz4 = ctypes.CDLL(library)
    lz4.LZ4_compress_fast.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int]
    lz4.LZ4_decompress_safe.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int, ctypes.c_int]
    capacity = lz4.LZ4_compressBound(FRAME_BYTES)
    compressed = ctypes.create_string_buffer(capacity)
    restored = ctypes.create_string_buffer(FRAME_BYTES)
    previous = np.zeros((TEX_HEIGHT, TEX_WIDTH), dtype='<u2')
    frame = previous.copy()
    frames = 0
    args = [ffmpeg, '-hide_banner', '-loglevel', 'error', '-i', str(video), '-an',
            '-vf', f'fps={FPS},scale={WIDTH}:{HEIGHT}:flags=area', '-pix_fmt', 'rgb565le',
            '-f', 'rawvideo', 'pipe:1']
    with asset.open('wb') as target, subprocess.Popen(args, stdout=subprocess.PIPE) as transcode:
        target.write(struct.pack('<4sIII', b'DMV1', 0, FPS, FRAME_BYTES))
        while raw := transcode.stdout.read(WIDTH * HEIGHT * 2):
            assert len(raw) == WIDTH * HEIGHT * 2
            frame[:HEIGHT, :WIDTH] = np.frombuffer(raw, dtype='<u2').reshape(HEIGHT, WIDTH)
            delta = np.bitwise_xor(frame, previous)
            count = lz4.LZ4_compress_fast(delta.ctypes.data, compressed, FRAME_BYTES, capacity, 1)
            assert count > 0
            if count < FRAME_BYTES:
                assert lz4.LZ4_decompress_safe(compressed, restored, count, FRAME_BYTES) == FRAME_BYTES
                assert restored.raw == delta.tobytes()
                encoded = compressed.raw[:count]
            else:
                encoded = delta.tobytes()
            target.write(struct.pack('<I', len(encoded)))
            target.write(encoded)
            previous, frame = frame, previous
            frames += 1
        assert transcode.wait() == 0 and abs(frames / FPS - samples / 24000) < 0.2
        target.seek(4)
        target.write(struct.pack('<I', frames))
    report = dict(source=video.name, sha256=hashlib.sha256(source).hexdigest(), frames=frames, fps=FPS,
                  frame_dimensions=[WIDTH, HEIGHT], texture_dimensions=[TEX_WIDTH, TEX_HEIGHT],
                  video_bytes=asset.stat().st_size, audio_bytes=pcm.stat().st_size, round_trip=True)
    (out / 'lancaster-ending.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('movie', type=Path)
    parser.add_argument('out', type=Path)
    parser.add_argument('--ffmpeg', default='ffmpeg')
    parser.add_argument('--lz4', default='liblz4.dylib')
    args = parser.parse_args()
    build(args.movie, args.out, args.ffmpeg, args.lz4)
