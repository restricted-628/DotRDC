"""Verify B023's source counts and per-cell palette contract against an NTSC-U disc."""
from hashlib import sha1, sha256
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "graphics" / "tools"))
from monster_inventory import Iso, image_reader
from cook_battle_textures import convert
from rh2_surface import indexed_uploads, storage_order


def check(path):
    with path.open("rb") as f:
        iso = Iso(f)
        read = image_reader(iso.read(*iso.find("SLUS_205.15")))
        physical, = struct.unpack("<H", read(0x2cd8a0 + 23 * 2, 2))
        assert physical == 102
        lba, _ = iso.find("DATA/BMODULE.MRG")
        module = iso.read(lba + physical * 16, 0x11c0)
        assert sha1(module).hexdigest() == "02e5e62c7cb28e776eeeea0246a0abacdd687ca9"
        # ADDIU a2, zero, count immediately before the JAL in both bookings and the draw.
        for pc, count, target in [(0xb30,150,0x101c30),(0xd48,150,0x101c30),(0x1028,160,0x1e00080)]:
            assert struct.unpack_from("<II",module,pc) == (0x24060000+count,0x0c000000+(target>>2))
        lba, _ = iso.find("DATA/MONSTER.MRG")
        model = iso.read(lba + physical * 512, 1<<20)
        _, flags, _, pos = struct.unpack_from("<4I", model)
        for clip in range(8):
            if flags & (1<<clip):
                pos += struct.unpack_from("<I",model,pos+4)[0]
        for bit in (8,9,10):
            if flags & (1<<bit):
                pos += struct.unpack_from("<I",model,pos+8)[0] if bit == 9 else 32768
        assert flags & (1<<11)
        size, = struct.unpack_from("<I",model,pos+8)
        source = model[pos:pos+size]
    assert sha256(source).hexdigest() == "b615056a2c95bc8299dbdfd02b29c90b67eb9faf99a88c1ac639d2dbc6ac95b2"
    texture, palette, row = convert(source)
    assert row["format"] == "pal8-argb8888" and row["sampler"] == [128,64]
    assert len(texture)==8192 and len(palette)==1024 and max(palette[3::4])==120
    pixels, direct = indexed_uploads(source,128,64)
    lookup = storage_order(128,64,direct)
    def morton(x,y,bits):
        return sum((((x>>k)&1)*2+((y>>k)&1))<<(2*k) for k in range(bits))
    for y in range(64):
        for x in range(128):
            full = (x//64)*4096 + morton(x%64,y,6)
            cell = (2*(x//32) + y//32)*1024 + morton(x%32,y%32,5)
            assert full == cell and pixels[lookup[full]] == texture[cell]
    print("B023: both bookings and draw count verified; model 102 slot 0, 8192 checked texels, 8 clamped views")


if __name__ == "__main__":
    check(Path(sys.argv[1]))
