"""Compare a compact cook with a reference build and its original MONSTER.AFS."""
import ctypes as c
from hashlib import sha256
import json
import math
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from storage.tools.board_lod import groups


def directory(f):
    magic, count = struct.unpack("<4sI", f.read(8))
    assert magic == b"AFS\0" and count == 11240
    f.seek(0)
    header = f.read((16+count*8+2047)&~2047)
    entries = list(struct.iter_unpack("<II", header[8:8+8*count]))
    return header, entries


def payload(f, row):
    offset, n = row
    assert f.tell() == offset and offset%2048 == 0 and n
    data = f.read((n+2047)&~2047)
    assert len(data) >= n and not any(data[n:])
    return data[:n]


def check_lod(payload, item, cuts):
    """Check every remap against the actual final material and UV intervals."""
    prefix, tag = struct.unpack_from("<I4s", payload, len(payload)-8)
    assert tag == b"BLOD" and prefix == item["prefix"]
    polygon = payload[:prefix]
    rows = list(groups(polygon, cuts))
    src = [key for key,_,refs in rows for _ in refs]
    counts = struct.unpack_from(f"<{len(rows)}H", payload, prefix)
    assert len(src) == item["full"] and sum(counts) == item["small"]
    assert prefix + 2*(len(rows)+sum(counts)) + 8 == len(payload)
    pos = prefix + len(rows)*2
    for count,(key,start,refs) in zip(counts,rows):
        assert count == 0 or count >= 3
        indices = struct.unpack_from(f"<{count}H", payload, pos)
        if key is None:
            assert indices == tuple(range(start, start+len(refs)))
        else:
            assert all(src[i] == key for i in indices)
        pos += count*2
    return polygon


def verify_members(source, dest, sdk, polygons=None):
    """Verify stored payloads and their decoded or VQ relation to source."""
    changes = {int(k):v for k,v in json.loads((dest/"compact-monsters.json").read_text()).items()}
    totals = {}
    digest = {}
    with tempfile.TemporaryDirectory() as tmp:
        lib = Path(tmp)/"checks.so"
        subprocess.run(["cc", "-O2", "-std=c11", "-shared", "-fPIC", "-Idreamcast/storage",
                        "-Idreamcast/graphics", "-I", sdk/"addons/include",
                        "dreamcast/tests/actor_block.c", sdk/"addons/libLZ4/upstream/lib/lz4.c",
                        "-o", lib], check=True)
        host = c.CDLL(str(lib))
    arena = c.create_string_buffer(1100000)
    buf = c.c_void_p((c.addressof(arena)+31)&~31)
    peak_margin = peak = pixels = sse = 0
    probes = {}
    streams = original_strips = saved = decoded_saving = 0
    with source.open("rb") as a, (dest/"files/DATA/MONSTER.AFS").open("rb") as b:
        _, old = directory(a)
        header, new = directory(b)
        for key,(raw, packed) in enumerate(zip(old, new, strict=True)):
            orig, data = payload(a,raw), payload(b,packed)
            digest[key] = sha256(data).digest()
            if key not in changes:
                assert data == orig
                continue
            item = changes[key]
            kind = item["role"]
            assert packed[1] == item["size"] and raw[1] == item["original"]
            assert digest[key].hex() == item["sha256"]
            saving = ((raw[1]+2047)//2048-(packed[1]+2047)//2048)*2048
            assert saving > 0 or (saving == 0 and "lod" in item)
            group = totals.setdefault(kind, [0,0])
            group[0] += 1
            group[1] += saving
            if kind == "texture":
                error, maximum = c.c_uint(), c.c_uint()
                assert host.check_texture(orig,len(orig),data,len(data),c.byref(error),c.byref(maximum)) == 0
                assert (error.value,maximum.value) == (item["rgb_sse"],item["peak"])
                peak = max(peak, maximum.value)
                pixels += len(orig)//2
                sse += error.value
            else:
                lanes = bool(item.get("lanes"))
                assert not lanes or kind == "motion"
                if "boundaries" in item:
                    from check_battle_fields import geometry
                    assert not lanes
                    buf_raw = c.create_string_buffer(item["decoded"])
                    assert host.LZ4_decompress_safe(data, buf_raw, len(data), len(buf_raw)) == len(buf_raw)
                    cuts = sorted((int(i), j) for i,j in item["boundaries"].items())
                    before = geometry(orig, [i for i,_ in cuts])
                    prefix = buf_raw.raw
                    if "lod" in item:
                        prefix = check_lod(prefix, item["lod"], {j for _,j in cuts})
                    after = geometry(prefix, [j for _,j in cuts])
                    assert cuts[0] == (0,0) and cuts[-1] == (before[2],after[2])
                    assert all(0 < v-y <= u-x for (x,y),(u,v) in zip(cuts,cuts[1:]))
                    assert before[:2] == after[:2], key
                    assert before[3]-after[3] == 2*(before[2]-after[2])
                    streams += 1
                    original_strips += before[2]
                    saved += before[2]-after[2]
                    decoded_saving += len(orig)-len(prefix)
                    orig = buf_raw.raw
                    if polygons is not None:
                        polygons[key] = orig
                margin = host.check_block(buf,1099900,orig,len(orig),data,len(data),lanes)
                assert margin >= 0, (key,margin)
                peak_margin = max(peak_margin,margin)
                for tag in ((kind,lanes),len(data)%4,"largest"):
                    if tag not in probes or (tag=="largest" and len(orig)>len(probes[tag][0])):
                        probes[tag] = (orig,data,lanes)
        assert not a.read(1) and not b.read(1)
        assert a.tell()-b.tell() == sum(g[1] for g in totals.values())
        size = b.tell()
    archive = (dest/"afs-recipes/data_afs.generated.h").read_text()
    seal = ",".join(map(str,sha256(header).digest()))
    assert f'"DATA/MONSTER.AFS", {size}, {len(new)}, 9069, {{{seal}}}' in archive
    match = re.search(r'"DATA/MONSTER.AFS".*?, ids(\d+),', archive)
    ids = list(map(int,archive.split(f"ids{match[1]}[] = {{")[1].split("};")[0].split(",")))
    assert ids == sorted(set(ids)) and len(ids) == 9069
    print(totals, "MONSTER bytes", size, "peak extra bytes/member", peak_margin)
    print("repacked streams", streams, "strips", original_strips, "removed", saved,
          "corners saved", 2*saved, "decoded bytes saved", decoded_saving)
    print("verified",len(new),"members;",pixels,"VQ texels, peak",peak,
          "PSNR",10*math.log10(31**2*3*pixels/sse) if sse else "lossless")
    return changes, old, new, digest, ids, size, probes


def animation_ranges(text):
    """Read all three strip-indexed tables that the renderer consumes."""
    spans = {}
    for name,body in re.findall(r"dotr_actor_uv_span_t (\w+)\[\] = \{([^;]+)\};",text):
        spans[name] = body
    for name,body in re.findall(r"dotr_actor_cycle_t (\w+) = \{[^;]*?\.spans=\{([^;]+)\}\};",text):
        if body != "{0}":
            spans[name] = body
    return {name:[tuple(map(int,row.split(","))) for row in re.findall(r"\{([^{}]+)\}",body)]
            for name,body in spans.items()}


def check(base, source, dest, sdk, fixture):
    changes, old, new, digest, ids, size, probes = verify_members(source, dest, sdk)
    original = (base/"files/DATA/ACTORS.BIN").read_bytes()
    pack = (dest/"files/DATA/ACTORS.BIN").read_bytes()
    plan = (dest/"afs-recipes/practice_actor_plan.inc").read_text()
    assert f"dotr_actor_asset_bytes = {size}u;" in plan
    assert f"viewer_package_bytes = {size}" in (dest/"afs-recipes/monster_viewer_ranges.inc").read_text()
    lines = plan.split("field_pages[] = {")[1].split("};")[0].strip().splitlines()
    assert len(lines) == 621
    checked = set()
    def inline(text):
        table = text.split("dotr_actor_extents[] = {")[1].split("};")[0]
        for line in table.strip().splitlines():
            key, logical, stored, *sha = (int(v,0) for v in re.findall(r"0x[\da-f]+|\d+",line))
            assert len(sha)==32
            yield key, logical, stored, bytes(sha)

    reference = (base/"afs-recipes/practice_actor_plan.inc").read_text()
    keys = [ids[(k>>16)&32767] for k,*_ in inline(reference)]
    bodies = {int(p):keys[int(i)] for p,i in re.findall(
        r"\.physical_id = (\d+),\s*\.node_count = \d+,\s*\.body = \{\d+, (\d+),",reference)}
    for entry,actual in zip(inline(reference),inline(plan),strict=True):
        key,n,stored,_ = entry
        ordinal = ids[(key>>16)&32767]
        if ordinal not in changes:
            assert actual==entry
            continue
        item = changes[ordinal]
        assert not key&65535 and n==item["original"] and item["role"]!="texture"
        tag = 0xc0000000 if item.get("lanes") else 0x80000000
        assert actual==(key,item.get("decoded",n),tag|new[ordinal][1],digest[ordinal])
        checked.add(ordinal)
    print("verified inline CPU replacements",len(checked))
    viewer = "afs-recipes/monster_viewer_ranges.inc"
    assert (base/viewer).read_text().replace(f"viewer_package_bytes = {source.stat().st_size}",
            f"viewer_package_bytes = {size}") == (dest/viewer).read_text()
    static = []
    end = 0
    for line in lines:
        xax,physical,offset,n,span,*sha = map(int,re.findall(r"\d+",line.split("&")[0]))
        page = pack[offset:offset+n]
        assert offset == end and sha256(page).digest()==bytes(sha) and not any(pack[offset+n:offset+span])
        assert struct.unpack_from("<HH", page) == (xax, physical)
        end += span
        ref = bytearray(original[offset:offset+n])
        textures = {}
        for i in range(12+struct.unpack_from("<H",page,6)[0]):
            pos = 156+44*i
            key,logical,stored = struct.unpack_from("<III",ref,pos)
            if not key:
                continue
            assert key & 0x80000000 and not key&65535
            ordinal = ids[(key>>16)&32767]
            if i == 1:
                bodies[physical] = ordinal
            assert logical == old[ordinal][1]
            if ordinal in changes:
                checked.add(ordinal)
                actual = new[ordinal][1]
                if i>=12:
                    assert changes[ordinal]["role"]=="texture" and not ref[141+i-12]
                    ref[141+i-12] = 64
                    logical,stored = actual,(actual+2047)&~2047
                else:
                    assert changes[ordinal]["role"]!="texture"
                    logical = changes[ordinal].get("decoded", logical)
                    stored = actual | (0xc0000000 if changes[ordinal].get("lanes") else 0x80000000)
                struct.pack_into("<III32s",ref,pos,key,logical,stored,digest[ordinal])
            if i >= 12:
                # Direct DMA reserves sector padding too. Shared immutable
                # extents count once, even across different actors.
                assert stored == ((new[ordinal][1]+2047)&~2047)
                textures[ordinal] = stored
        assert ref==page
        if "NULL,NULL" in line:
            static.append((physical, textures))
    assert checked == set(changes) and pack[end:] == original[end:]
    assert set(bodies) == set(range(683))
    before,after = animation_ranges(reference),animation_ranges(plan)
    assert before.keys() == after.keys() and len(before) >= 7
    for name,spans in before.items():
        physical = int(re.search(r"\d+",name)[0])
        cuts = changes.get(bodies[physical],{}).get("boundaries")
        assert spans
        expected = [(cuts[str(a)],cuts[str(b)],*tail) for a,b,*tail in spans] if cuts else spans
        assert after[name] == expected, name
    print("verified animation tables",len(before),"ranges",sum(map(len,before.values())))
    # A reproducible texture stress sample, not a legal deck or route peak.
    # Do not include animated actors: their extra frames live outside the page.
    static.sort(key=lambda pair: (-sum(pair[1].values()), pair[0]))
    assert len(static) >= 10
    sample = static[:10]
    unique = {key:n for _,textures in sample for key,n in textures.items()}
    print("static pages", len(static), "ten largest by texture bytes",
          [physical for physical,_ in sample], "shared VRAM bytes", sum(unique.values()))
    with fixture.open("xb") as out:
        assert ("motion",True) in probes
        for orig,data,lanes in dict.fromkeys(probes.values()):
            out.write(struct.pack("<II",len(orig),len(data) | (lanes<<31))+orig+data)


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("enable assertions")
    check(*map(Path,sys.argv[1:]))
