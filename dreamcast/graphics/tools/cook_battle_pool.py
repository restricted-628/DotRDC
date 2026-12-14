"""Make B096's two physical particle cells independent of the four live CLUT banks."""
import argparse
from pathlib import Path
import struct
from cook_battle_textures import convert, extract
from monster_inventory import digest


def cook(disc, dest):
    images, bindings = extract(disc)
    # Physical MONSTER ordinal from the B096 dispatch, not its selector.
    sha, = [key for model, slot, key in bindings if (model, slot) == (106, 0)]
    indices, colors, layout = convert(images[sha])
    if (layout["sampler"] != [128, 64] or layout["uploaded"] != [128, 64] or
            len(indices) != 8192 or len(colors) != 1024):
        raise ValueError("unexpected B096 particle sampler")
    # Twiddled indices already have the two 64x64 Morton squares in order.
    # Use the nearest 4-bit components (including fractional alpha).
    table = [struct.pack("<H", sum(((v + 8) // 17) << (4*i) for i, v in enumerate(pixel)))
             for pixel in struct.iter_unpack("4B", colors)]
    payload = b"".join(table[i] for i in indices)
    result = dest / "UI/BATPOOL.PVR"
    result.parent.mkdir(exist_ok=True, parents=True)
    result.write_bytes(payload)
    return digest(payload)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("disc", type=Path)
    p.add_argument("dest", type=Path)
    args = p.parse_args()
    print(cook(args.disc, args.dest))
