"""Compare every pooled directory and ADPCM byte with the selected SFB2 set."""
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from audio_inputs import sound_banks
from monster_sfx import select, PATH


def verify(root, out):
    assets = sound_banks(root)
    select(root, out, assets)
    assert set(assets) == {PATH, "SFX/SYSTEM0.SFB", "SFX/CARD00.SFB"}
    image = (out / PATH).read_bytes()
    end = 683 * 2048
    seen = {}
    cues = samples = 0
    for member in range(683):
        bank = (root / f"M{member:03}.SFB").read_bytes()
        directory = image[member*2048:(member+1)*2048]
        nc, ns = struct.unpack_from("<II", bank, 8)
        cues += nc
        samples += ns
        assert struct.unpack_from("<4s4I", directory) == (b"SFA1", len(image), nc, ns, member)
        table = 32 + nc*8
        assert directory[20:table] == bank[20:table]
        assert not any(directory[table+16*ns:])
        # Replay representative complete waves in the simulator's small RAM.
        # Remap offsets in this fixture only; use the original directories
        # for the exhaustive SH-4 catalogue walk.
        replay = member in (0, 13, 35, 505, 682)
        if replay:
            small = bytearray(image[:683*2048])
            remap = {}
        for i in range(ns):
            at = table + i*16
            old, n = struct.unpack_from("<II", bank, at)
            pos, = struct.unpack_from("<I", directory, at)
            assert directory[at+4:at+16] == bank[at+4:at+16]
            wave = bank[old:old+n]
            span = (n+2047) & -2048
            assert pos % 2048 == 0 and pos+span <= len(image)
            assert image[pos:pos+n] == wave and not any(image[pos+n:pos+span])
            if wave not in seen:
                assert pos == end
                end += span
                seen[wave] = pos
            assert seen[wave] == pos
            if replay:
                remap[pos] = span
        if replay:
            offsets = {}
            for pos, span in sorted(remap.items(), reverse=True):
                offsets[pos] = len(small)
                small.extend(image[pos:pos+span])
            for i in range(ns):
                at = member*2048 + table + i*16
                pos, = struct.unpack_from("<I", image, at)
                struct.pack_into("<I", small, at, offsets[pos])
            for header in (0, member*2048):
                struct.pack_into("<I", small, header+4, len(small))
            (out / f"M{member:03}.bin").write_bytes(small)
    assert end == len(image)
    print(f"{cues} monster cues, {samples} samples, {len(seen)} shared payloads, {end} bytes")


if __name__ == "__main__":
    verify(Path(sys.argv[1]), Path(sys.argv[2]))
