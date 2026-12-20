#!/usr/bin/env python3
"""Pack native model files in a disposable disc staging directory."""
import argparse
import ctypes
from ctypes.util import find_library
import json
from pathlib import Path
import re
import struct
import zlib

BLOCK_BYTES = 32768
HEADERS = ('practice_assets.h', 'practice_motion_assets.h', 'practice_shadow_assets.h')
EXTENSIONS = {'CHK': 'CL4', 'ANM': 'AL4', 'NML': 'NL4', 'SHD': 'SL4'}
ASSET = re.compile(r'("/cd/ASSETS/([^"\/]+)\.(CHK|ANM|NML|SHD)",\s*(\d+)u?,\s*(0x[0-9a-fA-F]+|\d+)u?)')


def codec(path):
    lz4 = ctypes.CDLL(path)
    lz4.LZ4_compress_HC.argtypes = (ctypes.c_char_p, ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int)
    lz4.LZ4_decompress_safe.argtypes = (ctypes.c_char_p, ctypes.c_void_p, ctypes.c_int, ctypes.c_int)
    lz4.LZ4_compressBound.argtypes = (ctypes.c_int,)
    return lz4


def pack(raw, lz4, level, compressed, decoded):
    result = bytearray(struct.pack('<4sI', b'DLZ4', len(raw)))
    for pos in range(0, len(raw), BLOCK_BYTES):
        block = raw[pos:pos + BLOCK_BYTES]
        size = lz4.LZ4_compress_HC(block, compressed, len(block), len(compressed), level)
        if size <= 0:
            raise ValueError('LZ4 compression failed')
        if size < len(block):
            payload = compressed.raw[:size]
            restored = lz4.LZ4_decompress_safe(payload, decoded, size, len(block))
            if restored != len(block) or decoded.raw[:restored] != block:
                raise ValueError('LZ4 round-trip failed')
        else:
            payload = block
        result.extend(struct.pack('<H', len(payload)))
        result.extend(payload)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('out', type=Path)
    parser.add_argument('--library', default=find_library('lz4'))
    parser.add_argument('--level', type=int, choices=range(3, 13), default=9)
    args = parser.parse_args()
    if not args.library:
        parser.error('host liblz4 is required. Provide its path with --library')
    lz4 = codec(args.library)
    compressed = ctypes.create_string_buffer(lz4.LZ4_compressBound(BLOCK_BYTES))
    decoded = ctypes.create_string_buffer(BLOCK_BYTES)
    headers = [(args.out / 'generated' / name) for name in HEADERS]
    contents = {header: header.read_text() for header in headers}
    assets = args.out / 'disc/ASSETS'
    results = {}
    for source in contents.values():
        for match in ASSET.finditer(source):
            _, stem, ext, length, crc = match.groups()
            name = f'{stem}.{ext}'
            if name in results:
                continue
            raw = (assets / name).read_bytes()
            if len(raw) != int(length) or zlib.crc32(raw) != int(crc, 0):
                raise ValueError(f'Asset does not match its descriptor: {name}')
            packed = pack(raw, lz4, args.level, compressed, decoded)
            target = name
            if len(packed) < len(raw):
                target = f'{stem}.{EXTENSIONS[ext]}'
                (assets / target).write_bytes(packed)
            results[name] = dict(path=target, decoded_bytes=len(raw),
                                 stored_bytes=min(len(raw), len(packed)), crc32=zlib.crc32(raw))
    if not results:
        raise ValueError('No raw model assets found in the staging headers')
    for header, source in contents.items():
        def replace(match):
            prefix, stem, ext, _, _ = match.groups()
            name = f'{stem}.{ext}'
            return prefix.replace(f'/{name}"', f'/{results[name]["path"]}"', 1)
        header.write_text(ASSET.sub(replace, source))
    for name, entry in results.items():
        if entry['path'] != name:
            (assets / name).unlink()
    report = dict(level=args.level, block_bytes=BLOCK_BYTES, assets=results)
    (args.out / 'model-lz4.json').write_text(json.dumps(report, indent=2) + '\n')
    for ext in EXTENSIONS:
        rows = [entry for name, entry in results.items() if name.endswith('.' + ext)]
        raw = sum(row['decoded_bytes'] for row in rows)
        packed = sum(row['stored_bytes'] for row in rows)
        print(f'{ext} assets={len(rows)} decoded={raw} stored={packed} saved={raw-packed}')


if __name__ == '__main__':
    main()
