"""Check every field recipe and run selected real SH-4 Compact packets.

Usage: check_field_mesh.py sdk first_practice compile-dir sh-elf-gcc [physical ...]
"""
import json
from pathlib import Path
import re
import struct
import sys
import tempfile
from hashlib import sha256

from check_starter_mesh import run_mesh


def check(base, practice, sdk):
    # Keep the original bodies for conservative packet ceilings, but run
    # the SH-4 probe on the same decoded strips as the new material pages.
    changes = {}
    polygons = {}
    if (base/"compact-monsters.json").exists():
        from check_compact_monsters import verify_members
        changes, *_ = verify_members(practice/"files/DATA/MONSTER.AFS", base, sdk, polygons)
    descriptions = json.loads((base/"field_actors.json").read_text())
    pack = (base/"files/DATA/ACTORS.BIN").read_bytes()
    source = (base/"afs-recipes/practice_actor_plan.inc").read_text().split("field_pages[] = {")[1]
    lines = source.split("};")[0].strip().splitlines()
    assert len(descriptions) == len(lines) == 621
    archive = (base/"afs-recipes/data_afs.generated.h").read_text()
    match = re.search(r'"DATA/MONSTER.AFS".*?, ids(\d+),', archive)
    ids = list(map(int,archive.split(f"ids{match[1]}[] = {{")[1].split("};")[0].split(",")))
    cursor = 0
    largest = (0,0)
    largest_sorted = (0,0)
    borrowed = set()
    with (practice/"files/DATA/MONSTER.AFS").open("rb") as f:
        for row, line in zip(descriptions,lines,strict=True):
            xax, physical, start, size, stored, *digest = map(int,re.findall(r"\d+",line.split("&")[0]))
            assert ("&field_blink_" + str(physical) in line) == bool(row.get("blink"))
            assert ("&field_cycle_" + str(physical) in line) == bool(row.get("multi"))
            row["sources"] = {}
            assert (xax,physical,start) == (row["xax"],row["physical"],cursor)
            page = pack[start:start+size]
            cursor += stored
            assert not any(pack[start+size:cursor]) and sha256(page).digest() == bytes(digest)
            assert struct.unpack_from("<4H",page) == (xax,physical,len(row["spheres"]),len(row["surfaces"]))
            assert stored in (2048,4096,6144)
            assert page[126:141] == bytes(row["identifiers"]).ljust(15,b"\0")
            books = list(row["books"])
            count = len(row["surfaces"])
            assert page[156+44*(12+count):] == struct.pack("<f",row["translation"]) + b"".join(
                struct.pack("<4f", *sphere) for sphere in row["spheres"])
            slots = list(range(5))
            for i, frames, channels, _ in row["clips"]:
                assert struct.unpack_from("<HH",page,8+i*4) == (frames,channels)
                slots.append(5+i)
            for i in range(7):
                if 5+i not in slots:
                    assert not any(page[8+i*4:12+i*4])
                    assert not any(page[156+44*(5+i):156+44*(6+i)])
            slots.extend(range(12,12+count))
            refs = row["body"] + [c[-1] for c in row["clips"]] + [s[-1] for s in row["surfaces"]]
            for j,(off,(digest,n)) in enumerate(zip(row["offsets"],refs,strict=True)):
                slot = slots[j]
                key, logical, storage, seal = struct.unpack_from("<III32s",page,156+44*slot)
                assert key & 0x8000ffff == 0x80000000
                ordinal = ids[(key>>16)&32767]
                item = changes.get(ordinal)
                if item:
                    assert item["original"] == n and seal.hex() == item["sha256"]
                    if slot >= 12:
                        assert item["role"] == "texture" and not books[slot-12]
                        books[slot-12] = 256
                        assert logical == item["size"] and storage == (logical+2047)&~2047
                    else:
                        assert item["role"] == ("body" if slot < 5 else "motion")
                        tag = 0xc0000000 if item.get("lanes") else 0x80000000
                        assert logical == item.get("decoded",n) and storage == tag | item["size"]
                else:
                    assert logical == n and storage == (n+2047)&~2047 and seal.hex() == digest
                f.seek(8+8*ordinal)
                assert struct.unpack("<II",f.read(8)) == (off,n)
                f.seek(off)
                raw = f.read(n)
                assert sha256(raw).hexdigest() == digest
                if slot >= 12:
                    i = slot - 12
                    w,h,_ = row["surfaces"][i]
                    book = row["books"][i]
                    assert struct.unpack_from("<HHH",page,36+6*i) == (key>>16,w,h)
                    assert n == (8*book+w*h//4 if book else w*h+1024 if i in row.get("graded",[]) else w*h*2)
                    if book:
                        assert min(raw[8*book:]) >= 256-book
                    if row.get("blink") or row.get("multi"):
                        row["sources"][i] = raw
                if j == 1:
                    poly = raw
                    if ordinal in polygons:
                        row["packed_polygon"] = polygons[ordinal]
            assert page[141:156] == bytes(b//4 for b in books).ljust(15,b"\0")
            # Count separate opaque and translucent list headers. A change
            # of list does not invalidate the other list's last material.
            at = corners = 0
            last, packets = [None,None], [0,0]
            row["alpha"] = {}
            for _ in range(row["strips"]):
                textured = poly[at+8] == 8
                skip = 12 if textured else 8
                header = poly[at:at+skip+2]
                if textured:
                    assert (struct.unpack_from("<H",poly,at+10)[0]&0x1fff) in row["identifiers"]
                blend = poly[at+1]
                assert blend in (8,33,37)
                layer = int(blend != 8)
                n, = struct.unpack_from("<H",poly,at+skip+6)
                packets[layer] += n + (header != last[layer])
                last[layer] = header
                if layer:
                    key = (blend & 7,poly[at+7])
                    row["alpha"][key] = row["alpha"].get(key,0)+n
                corners += n
                at += skip+8+n*(10 if textured else 2)
            assert at+2 == len(poly) and corners == row["corners"]
            assert 32*sum(packets) <= (768+112)*1024
            largest = max(largest, (32*packets[0],physical))
            largest_sorted = max(largest_sorted, (32*packets[1],physical))
            if 32*packets[1] > 112*1024:
                borrowed.add(physical)
            assert sum(packets)*32 <= 415520
    def check_image(row,blink,cursor):
        raw = row["sources"][blink["surface"]]
        w,h,_ = row["surfaces"][blink["surface"]]
        alternate = bytearray(raw)
        def address(x,y):
            side = min(w,h)
            pos = (max(x,y)//side)*side*side
            x,y = x%side,y%side
            for k in range(10):
                pos += ((x>>k & 1)*2 + (y>>k & 1)) << (2*k)
            return 2*pos
        if "span" in blink:
            if len(blink["cells"]) == 3:
                return cursor
            # Check all 6 cells and their unchanged bottom guard texels.
            for n,(sx,sy) in enumerate(blink["cells"]):
                for y in range(85):
                    for x in range(128):
                        a = cursor+address(n%2*128+x,n//2*85+y)
                        b = address(sx+x,sy+y) if y<80 else address(x,y)
                        assert pack[a:a+2] == raw[b:b+2]
            return cursor + len(raw)
        for track in blink["tracks"]:
            sx,sy = blink["cells"][track[6]]
            width,height,dx,dy = track[7:]
            for y in range(height):
                for x in range(width):
                    a,b = address(dx+x,dy+y),address(sx+x,sy+y)
                    alternate[a:a+2] = raw[b:b+2]
        end = cursor + 2*len(raw)
        assert raw != alternate and pack[cursor:end] == raw + alternate
        return end
    source_all = (base/"afs-recipes/practice_actor_plan.inc").read_text()
    for row in descriptions:
        prefix = "field_sheet_%d_images[] = {" % row["physical"]
        if prefix in source_all:
            records = source_all.split(prefix,1)[1].split("};")[0]
            for m in re.finditer(r"\{(\d+),(\d+),(\d+),(\d+),\{(\d+),(\d+),(\d+),\{([\d,]+)\}",records):
                i,graded,w,h,off,n,size = map(int,m.groups()[:7])
                assert off == cursor and n == size == 2*w*h and not n%2048
                assert graded == (i in row["graded"])
                assert sha256(pack[off:off+n]).digest()==bytes(map(int,m[8].split(',')))
                cursor += size
        for motion in row.get("multi") or ([row["blink"]] if row.get("blink") else []):
            cursor = check_image(row,motion,cursor)
        del row["sources"]
    assert cursor == len(pack) and largest == (415520,671)
    assert largest_sorted == (157344,512) and borrowed == {97,504,512,551,614,679}
    print(f"{len(lines)} field pages, {len(pack)} bytes; peak packet estimate {largest}",flush=True)
    return descriptions


def main(sdk, practice, base, cc, wanted):
    descriptions = check(base,practice,sdk)
    selected = [i for i,r in enumerate(descriptions) if r["physical"] in wanted]
    assert 0 < len(selected) == len(wanted)
    out = Path(tempfile.mkdtemp(prefix="field-mesh-",dir=base/"afs-recipes"))
    plan = (base/"afs-recipes/practice_actor_plan.inc").read_text()
    recipe_bytes = int(re.search(r"FIELD_RECIPE_BYTES = (\d+)", plan)[1])
    asm = [".section .data", ".balign 32", ".global _pages", "_pages:",
           f'.incbin "{base}/files/DATA/ACTORS.BIN", 0, {recipe_bytes}', ".global _bodies", "_bodies:"]
    parts = ["#define FIELD_MESH_PROBE 1", "static const unsigned page_indices[] = {" +
             ",".join(map(str,selected))+"};", "static const unsigned body_offsets[][5] = {"]
    pos = 0
    for i in selected:
        offsets = []
        row = descriptions[i]
        for j,(_,n) in enumerate(row["body"]):
            size = (n+2047)&~2047
            if j == 1 and "packed_polygon" in row:
                data = row["packed_polygon"]
                size = (len(data)+2047)&~2047
                path = out / f"polygon-{i}.bin"
                path.write_bytes(data.ljust(size,b"\0"))
                asm.append(f'.incbin "{path.resolve()}"')
            else:
                asm.append(f'.incbin "DATA/MONSTER.AFS", {row["offsets"][j]}, {size}')
            offsets.append(pos)
            pos += size
        parts.append("    {" + ",".join(map(str,offsets)) + "},")
    parts.append("};")
    # The simulator holds every selected body at once, plus the whole
    # recipe table and the test's 3 MiB scratch. The game loads by slot.
    assert pos + recipe_bytes <= 10*1024*1024
    parts.append("static const unsigned expected_alpha[][2][256] = {")
    for i in selected:
        histogram = descriptions[i]["alpha"]
        parts.append("{" + (",".join(f"[{int(dst==1)}][{a}]={n}" for (dst,a),n in histogram.items()) or "{0}") + "},")
    parts.append("};")
    print(out,flush=True)
    run_mesh(sdk,practice,cc,out,parts,asm,0,len(selected))


if __name__ == "__main__":
    main(*(Path(a).resolve() for a in sys.argv[1:4]),sys.argv[4],
         set(map(int,sys.argv[5:])) or {2,8,51,87,92,97,99,187,312,320,372,380,386,475,532,548,551,610,614,678})
