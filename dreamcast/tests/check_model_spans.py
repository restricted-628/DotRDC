"""Run the game's read-only model preflight over all original member extents."""
import argparse
import ctypes
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast/graphics/tools"))
from complete_scene_models import Iso, image_reader, original_members


def members(disc):
    iso = Iso(disc)
    read = image_reader(iso.read(*iso.find("SLUS_205.15")))
    for i, j, _, _, blob in original_members(read, iso.read(*iso.find("DATA/MODEL.MRG"))):
        yield f"model {i}:{j}", bytes(blob)
    lba, size = iso.find("DATA/MONSTER.MRG")
    if size != 683 * 1048576:
        raise ValueError("unexpected monster archive")
    disc.seek(2048 * lba)
    for i in range(683):
        yield f"monster {i}", disc.read(1048576)


def check(validate, disc):
    total = bad = 0
    for name, blob in members(disc):
        if not validate(blob, len(blob)):
            raise ValueError(f"rejected {name}")
        total += 1
        head = struct.unpack_from("<28I", blob)
        for limit in (0, 111, head[2] - 1, head[3] - 1):
            if validate(blob, limit):
                raise ValueError(f"accepted truncated {name} length {limit}")
            bad += 1
        # Exercise interior errors, including a late invalid channel.
        changes = [(80, len(blob)), (head[20], 0x2ffffffc)]
        if head[15] and struct.unpack_from("<I", blob, head[14])[0]:
            changes.append((head[14] + 16, head[3]))
        if head[1] & 255:
            start = head[3]
            _, size, _, _, nodes, at, _ = struct.unpack_from("<7I", blob, start)
            table, _, kind = struct.unpack_from("<3I", blob, start + at)
            stride = 24 if kind & 4 else 16
            changes.extend([(start + 4, len(blob)), (start + at, size),
                            (start + table + (nodes - 1) * stride, size)])
        probe = ctypes.create_string_buffer(blob, len(blob))
        for offset, value in changes:
            struct.pack_into("<I", probe, offset, value)
            if validate(probe, len(blob)):
                raise ValueError(f"accepted malformed {name} at {offset}")
            probe[offset:offset+4] = blob[offset:offset+4]
            bad += 1
    if total != 980:
        raise ValueError("incomplete catalogue")
    print(f"{total} accepted, {bad} malformed/truncated rejected")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("disc", type=Path)
    with parser.parse_args().disc.open("rb") as disc, tempfile.TemporaryDirectory() as tmp:
        lib = str(Path(tmp) / "spans.so")
        subprocess.run(["cc", "-std=c11", "-O2", "-Wall", "-Werror", "-shared", "-fPIC",
                        "-Isrc", "-x", "c", "-", "-o", lib], cwd=ROOT, check=True, text=True,
                       input='typedef unsigned int u32;\n#include "battle/model_span_dc.h"\n'
                             'int validate(const u32 *h, u32 n) {return model_pack_span(h,n);}')
        validate = ctypes.CDLL(lib).validate
        validate.argtypes = [ctypes.c_void_p, ctypes.c_uint]
        check(validate, disc)
