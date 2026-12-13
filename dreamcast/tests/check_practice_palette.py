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
    assert len(data) == 772096
    assert sha256(data).hexdigest() == "9057cf6c3d4fed79c21a7208964506fd44d849e1b7100f3bbcccc725b74698ff"
    assert sha256(header.read_bytes()).hexdigest() == "2b387b1adf1fc5183f38055ec31e6e2ec505bb4448f1eb343237d02a4a908754"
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
    assert len(rows) == 4 + 11 + 3
    assert b"".join(map(payload, rows[:4])) == data[:135168]
    old = plan.read_text().split("dotr_actor_extents[] = {")[1].split("};")[0]
    original = list(EXTENT.finditer(old))
    seen = {}
    with archive.open("rb") as stream:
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
    print("PASS: 2 private HUDs, 3 palette pairs, 11 actor bindings, 10 unique images")


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        check(Path(sys.argv[1]), Path(sys.argv[2]), Path(tmp))
