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


def check_starters(practice, generated, base):
    """Independently sample every alternate, not the cooker's runs."""
    data = (generated / "files/UI/PRACPAL.PVR").read_bytes()
    original = (base / "files/UI/PRACPAL.PVR").read_bytes()
    atlas_start = len(original) + 9*65536 + 262144
    assert data[:len(original)] == original and len(data) == atlas_start + 163840 + 6144 + 65536
    text = (generated / "practice_actor_plan.inc").read_text()
    extents = list(EXTENT.finditer(text.split("dotr_actor_extents[] = {")[1].split("};")[0]))
    pairs = (generated / "practice_palette.inc").read_text().split("actor_pairs[] = {")[1].split("};")[0]
    table = {int(line.split("{")[1].split(",")[0]): EXTENT.search(line)
             for line in pairs.splitlines() if line.strip()}
    assert len(table) == 14

    def at(x, y):
        # Morton offset of the first byte of this ARGB1555 texel.
        return sum(((y & (1 << bit)) | ((x & (1 << bit)) << 1)) << (bit+1) for bit in range(8))

    with (practice / "files/DATA/MONSTER.AFS").open("rb") as stream:
        for physical, surface, sx, sy, dx, dy, w, h in (
                (95, 1, 64, 0, 0, 0, 64, 128), (152, 0, 0, 96, 0, 4, 128, 32),
                (539, 1, 64, 0, 0, 0, 64, 128), (612, 2, 64, 0, 0, 0, 64, 128),
                (670, 1, 64, 0, 0, 0, 64, 128),
                (272, 0, 168, 0, 104, 0, 40, 40), (394, 0, 87, 98, 9, 28, 41, 30),
                (682, 5, 84, 47, 74, 34, 13, 13),
                (291, 2, 0, 96, 37, 12, 37, 32), (392, 3, 64, 0, 0, 0, 64, 128)):
            block = text.split(f".physical_id = {physical},")[1].split(".surface = {")[1]
            surfaces = re.findall(r"\{(\d+), (\d+), (\d+)\}", block.split("\n        },")[0])
            ordinal, width, height = map(int, surfaces[surface])
            assert width == height == (256 if physical == 272 else 128)
            half = width * height * 2
            stream.seek(int(extents[ordinal][1]))
            source = stream.read(half)
            row = table[ordinal]
            start, size, stored = map(int, row.groups()[:3])
            pair = data[start:start+size]
            assert start % 2048 == 0 and size == stored == len(pair) == 2*half
            assert sha256(pair).digest() == bytes(int(v,16) for v in row[4].split(","))
            assert pair[:half] == source and pair[half:] != source
            for y in range(height):
                for x in range(width):
                    dst = at(x, y)
                    src = at(x-dx+sx, y-dy+sy) if dx <= x < dx+w and dy <= y < dy+h else dst
                    if physical == 682 and 96 <= x < 109 and 34 <= y < 47:
                        src = at(x-96+84, y-34+47)
                    assert pair[half+dst:half+dst+2] == source[src:src+2]
    print("PASS: unchanged Practice prefix; 10 direct duel pairs, 212992 alternate texels")
    check_atlases(practice, data, text, extents, atlas_start)


def check_atlases(practice, data, text, extents, start):
    """Compare all guarded texels with full source-space rectangle copies."""
    def at(x, y, side):
        block = (x//side + y//side) * side * side
        return block + sum(((y & (1<<b)) | ((x & (1<<b)) << 1)) << b
                           for b in range(side.bit_length()-1))

    checked = 0
    with (practice / "files/DATA/MONSTER.AFS").open("rb") as stream:
        for physical, surface, side in ((510,1,128), (622,5,256)):
            block = text.split(f".physical_id = {physical},")[1].split(".surface = {")[1]
            surfaces = re.findall(r"\{(\d+), (\d+), (\d+)\}", block.split("\n        },")[0])
            ordinal, width, height = map(int, surfaces[surface])
            stream.seek(int(extents[ordinal][1]))
            raw = struct.unpack(f"<{width*height}H", stream.read(2*width*height))
            source = [[raw[at(x,y,min(width,height))] for x in range(width)] for y in range(height)]
            size = 2*side*side
            payload = data[start:start+size]
            descriptor = text.split(f"atlas_{physical} = {{",1)[1].split("};",1)[0]
            assert f".offset = {start}, .logical_bytes = {size}" in descriptor
            assert sha256(payload).digest() == bytes(int(v,16) for v in re.findall(r"0x(..)", descriptor))
            start += size
            image = struct.unpack(f"<{side*side}H",payload)
            views = text.split(f"atlas_views_{physical}[] = {{")[1].split("};")[0]
            rows = [tuple(map(int,re.findall(r"-?\d+", r))) for r in views.splitlines() if r.strip()]
            if physical == 510:
                origins = [(64,0),(32,0),(0,0)] + [(16*i,32) for i in range(8)] + [(64,16)]
            else:
                origins = [(x,y) for y in (0,80) for x in range(0,256,32)]
            assert [r[:2] for r in rows] == origins
            for sx, sy, dx, dy, du, dv, flip in rows:
                if physical == 622:
                    w,h,xs,ys = 32,80,range(32),range(-1,80)
                    assert (dx,dy) == (0,0)
                elif sy == 32:
                    w,h,xs,ys = 16,32,range(-1,17),range(31,64)
                    assert (dx,dy) == (0,32)
                else:
                    w,h,xs,ys = 32,12,range(68,128),range(-1,32)
                    assert (dx,dy) == (64,0)
                reference = [line[:] for line in source]
                for n in range(h):
                    reference[dy+n][dx:dx+w] = source[sy+n][sx:sx+w]
                for y in ys:
                    for x in xs:
                        u,v = (y,x) if flip else (x,y)
                        assert 0 <= u+du < side and 0 <= v+dv < side
                        assert image[at(u+du,v+dv,side)] == reference[max(y,0)][max(x,0)]
                        checked += 1
        block = text.split(".physical_id = 670,")[1].split(".surface = {")[1]
        ordinal = int(re.findall(r"\{(\d+), \d+, \d+\}", block.split("\n        },")[0])[8])
        stream.seek(int(extents[ordinal][1]))
        original = stream.read(2656)
        sheet = data[start:start+6144]
        descriptor = text.split("atlas_670_sheet = {",1)[1].split("};",1)[0]
        assert len(sheet) == 6144 and f".offset = {start}, .logical_bytes = 6144" in descriptor
        assert sha256(sheet).digest() == bytes(int(v,16) for v in re.findall(r"0x(..)", descriptor))

        def sample(image, base, side, x, y):
            code = image[8*(256-base)+at(x//2,y//2,side//2)]
            assert code >= base
            pos = 8*(code-base) + 4*(x%2) + 2*(y%2)
            return image[pos:pos+2]

        for cell in range(8):
            for y in range(34):
                for x in range(-2,34):
                    u, v = max(0,x), y
                    if u < 32 and v < 32:
                        u += 32*(cell%4)
                        v += 32*(cell//4)
                    assert sample(original,180,64,u,v) == sample(sheet,0,128,36*(cell%3)+2+x,34*(cell//3)+y)
                    checked += 1
        start += len(sheet)
        block = text.split(".physical_id = 682,")[1].split(".surface = {")[1]
        entries = re.findall(r"\{(\d+), 128, 64\}", block.split("\n        },")[0])
        surfaces = re.findall(r"\{(\d+), \d+, \d+\}", block.split("\n        },")[0])
        for index, name in ((1,"sheet"), (2,"other")):
            ordinal = int(surfaces[index])
            assert surfaces[index] in entries
            stream.seek(int(extents[ordinal][1]))
            raw = struct.unpack("<8192H", stream.read(16384))
            sheet = data[start:start+32768]
            descriptor = text.split(f"atlas_682_{name} = {{",1)[1].split("};",1)[0]
            assert f".offset = {start}, .logical_bytes = 32768" in descriptor
            assert sha256(sheet).digest() == bytes(int(v,16) for v in re.findall(r"0x(..)", descriptor))
            image = struct.unpack("<16384H", sheet)
            for cell in range(8):
                for y in range(-1,33):
                    for x in range(-2,34):
                        u, v = max(0,x), max(0,y)
                        if u < 32 and v < 32:
                            u += 32*(cell%4)
                            v += 32*(cell//4)
                        assert raw[at(u,v,64)] == image[at(36*(cell%3)+2+x,34*(cell//3)+1+y,128)]
                        checked += 1
            start += len(sheet)
        assert start == len(data)
    print(f"PASS: 5 immutable atlases, 52 views, {checked} guarded texels")


if __name__ == "__main__":
    with TemporaryDirectory() as tmp:
        check(Path(sys.argv[1]), Path(sys.argv[2]), Path(tmp))
        if len(sys.argv) == 4:
            check_starters(Path(sys.argv[1]), Path(sys.argv[3]), Path(tmp))
