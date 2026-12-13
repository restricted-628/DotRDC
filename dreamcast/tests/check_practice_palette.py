"""Round-trip the complete private practice pack against the original inputs."""
from hashlib import sha256
from pathlib import Path
import re
import struct
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from graphics.tools.cook_practice_palette import cook
from storage.tools.bind_afs_recipes import EXTENT


def rgba(word):
    return bytes([((word >> n) & 31) * 255 // 31 for n in (0, 5, 10)] +
                 [255 if word >= 32768 else 0])


def check(practice, opening, dest):
    plan = practice / "headers/practice_actor_plan.inc"
    archive = practice / "files/DATA/MONSTER.AFS"
    hud = opening / "files/UI/DUELHUD.PVR"
    pack, header = cook(plan, archive, hud, dest)
    data = pack.read_bytes()
    source = hud.read_bytes()
    assert len(data) == 772096 + 224 * 1024
    assert sha256(data[:772096]).hexdigest() == "9057cf6c3d4fed79c21a7208964506fd44d849e1b7100f3bbcccc725b74698ff"
    assert sha256(data).hexdigest() == "887bdb763b039d2b97e6ac4d082f7956519cd29a8c8bfc6f19bc5c778b81e191"
    assert sha256(header.read_bytes()).hexdigest() == "7aaec97d7118b9100e0e724136dbd7f144c3e54574afd097727616fb95dea190"
    for i in range(2):
        pos = 67584 * i
        book = list(struct.iter_unpack("<4H", data[pos:pos+2048]))
        for index, entry in enumerate(book):
            start = 1024 * i + index * 4
            assert all(rgba(w) == source[start:start+4] for w in entry)
        start = 2048 + 65536 * i
        assert data[pos+2048:pos+67584] == source[start:start+65536]

    def payload(row):
        off, size, stored = map(int, row.groups()[:3])
        body = data[off:off+size]
        assert off % 2048 == 0 and size % 2048 == 0 and len(body) == size == stored
        assert sha256(body).digest() == bytes(int(x, 16) for x in row[4].split(","))
        return body

    table = header.read_text()
    rows = list(EXTENT.finditer(table))
    assert len(rows) == 4 + 11 + 4 + 3
    assert b"".join(map(payload, rows[:4])) == data[:135168]
    catalogue = plan.read_text()
    old = catalogue.split("dotr_actor_extents[] = {")[1].split("};")[0]
    original = list(EXTENT.finditer(old))
    # The slot reader no longer has a CPU fallback for padded texture rows.
    plans = catalogue.split("dotr_actor_plans[] = {")[1].split(".physical_id = ")[1:]
    assert len(plans) == 29
    surfaces = 0
    for actor in plans:
        block = actor.split(".surface = {")[1].split("};")[0].split("\n        },")[0]
        textures = re.findall(r"\{(\d+), (\d+), (\d+)\}", block)
        assert len(textures) == int(actor.split(".surface_count = ")[1].split(",")[0])
        for ordinal, w, h in textures:
            off, size, stored = map(int, original[int(ordinal)].groups()[:3])
            assert off % 2048 == size % 2048 == 0 and size == stored == int(w) * int(h) * 2
            surfaces += 1
    assert surfaces == 123
    seen = {}
    with archive.open("rb") as stream:
        # Reproduce the former whole-surface and partial uploads in source order.
        for row, (physical, extent) in zip(rows[15:19], ((60,12), (156,46), (157,192), (368,303))):
            stream.seek(int(original[extent][1]))
            base = stream.read(int(original[extent][2]))
            alternate = bytearray(base)
            runs = catalogue.split(f"dotr_actor_runs_{physical}[] = {{")[1].split("};")[0]
            for dst, src, n in re.findall(r"\{(\d+), (\d+), (\d+)\}", runs):
                dst, src, n = int(dst), int(src), int(n)
                source_bytes = alternate if physical == 368 else base
                alternate[dst:dst+n] = source_bytes[src:src+n]
            assert payload(row) == base + alternate
        for lesson, palette in enumerate(rows[-3:]):
            colors = payload(palette)
            body = table.split(f"lesson_{lesson}_surfaces[] = {{")[1].split("};")[0]
            total = 0
            for line in body.strip().splitlines():
                ordinal, bank = map(int, re.match(r"\s*\{(\d+), (\d+),", line).groups())
                indices = payload(EXTENT.search(line))
                assert bank in (0, 1) and seen.setdefault(ordinal, indices) == indices
                stream.seek(int(original[ordinal][1]))
                raw = stream.read(int(original[ordinal][2]))
                assert len(raw) == 2 * len(indices)
                entries = list(struct.iter_unpack("<4s", colors))
                for (word,), index in zip(struct.iter_unpack("<H", raw), indices):
                    assert rgba(word) == entries[256 * bank + index][0]
                total += len(indices)
            assert total - 4096 == (196, 220, 252)[lesson] * 1024
    assert len(seen) == 10
    bad = dest / "bad.pvr"
    bad.write_bytes(source[:-1])
    try:
        cook(plan, archive, bad, dest)
    except ValueError:
        pass
    else:
        raise AssertionError("accepted a truncated HUD")
    print("PASS: 29 actor plans, 123 surfaces, 2 HUDs, 3 palette pairs, 11 indexed bindings, 4 animation pairs")


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        check(Path(sys.argv[1]), Path(sys.argv[2]), Path(tmp))
