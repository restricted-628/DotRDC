"""Cook field actors without retaining their models in the resident."""
import argparse
from concurrent.futures import ProcessPoolExecutor
import json
from pathlib import Path
import struct

from prepare_duel_actors import (BODY, ELF, MONSTER, Iso, References, convert, digest,
                                 extent, image_reader, members, node_spheres)

# Physical MONSTER ordinals, not XAX IDs. Include player-built decks, not
# only the opponents' decks. Inline plans already provide these bodies.
INLINE = (
    0, 3, 5, 21, 22, 29, 34, 54, 55, 56, 57, 58, 60,
    61, 75, 80, 86, 95, 100, 108, 130, 132, 136, 144, 151, 152,
    156, 157, 160, 169, 190, 210, 223, 266, 272, 285, 291, 300, 321,
    346, 352, 365, 368, 382, 392, 394, 397, 434, 458, 476, 505, 510,
    522, 539, 612, 622, 626, 631, 633, 647, 670, 682,
)
# Authored texture clocks and non-opaque surfaces outside the simple pair path.
SPECIAL = (
    49, 53, 168, 182, 184, 185, 202, 273, 307, 356, 504, 512, 557,
    561, 565, 601, 617, 629, 644, 646, 668, 671, 674, 676, 677, 679,
)
FIELD = tuple(i for i in range(683) if i not in INLINE)

# Dual pairs have independent clocks; the sheets use one counted tick
# and wrap each surface at its own cell count.
DUAL = (92, 475)
SHEETS = (8, 548)
PAIRED = (
    38, 39, 43, 44, 47, 48, 50, 51, 52, 66, 70, 81, 87,
    89, 96, 104, 141, 150, 180, 183, 186, 187, 192, 195, 199, 200,
    201, 203, 204, 207, 221, 245, 373, 374, 378, 385, 387, 462, 467,
    576, 577, 578, 579, 610, 611, 641, 648, 653, 656, 667,
)
# Authored transparent corner counts; special blend cases are checked below.
BLENDED = {
    8: 2844, 40: 122, 51: 112, 96: 634, 97: 3798, 98: 3200, 117: 2312,
    175: 74, 206: 2432, 221: 20, 245: 20, 312: 2654, 347: 96, 366: 220,
    377: 1672, 380: 1902, 383: 270, 390: 1672, 398: 82, 405: 242, 414: 50,
    422: 52, 429: 48, 430: 152, 431: 100, 432: 242, 464: 178, 497: 208,
    511: 140, 514: 12, 530: 92, 537: 212, 545: 518, 551: 4490, 589: 3442,
    607: 140, 614: 4692, 616: 3366, 624: 1868, 673: 418, 678: 92, 680: 844,
}

BLENDED.update({53:32, 168:60, 182:604, 184:468, 202:468, 307:1656, 504:4916,
                512:4916, 557:226, 674:166, 676:132, 677:44, 679:4348})


def sheet_span(model, surface, tracks, cells):
    # Every sample, including its bilinear footprint, must remain inside
    # the view. Only the 6-cell sheet needs the unchanged bottom guard.
    t, = tracks
    w, h = (surface["layout"][k] for k in ("width", "height"))
    count, width, height = t[3], t[7], t[8]
    pitch = h // 3
    if (t[:3] != (1,1,255) or count not in (3,6) or t[4] != 1 or t[6] or t[9:] != (0,0)
            or width != 128 or w != width*(count//3) or not 0 < height <= pitch
            or cells != [(i*width % w, i*width//w*height) for i in range(count)]
            or (height != pitch and (height,count) not in ((80,6),(41,3)))):
        raise ValueError("unsupported actor sheet clock or layout")
    limit = pitch if count == 6 else height
    indices, pos = [], 0
    poly = model["streams"]["polygon"]["data"]
    for n, draw in enumerate(model["draws"]):
        corners = draw["corners"]
        if draw["texture"] == surface["texture"]:
            indices.append(n)
            for _, u, v in struct.iter_unpack("<Hff", poly[pos+20:pos+20+10*corners]):
                if not (0.5 <= u*w <= width-0.5 and 0.5 <= v*h <= limit-0.5):
                    raise ValueError("sheet filtering outside guarded cell")
        pos += 16+2*corners if draw["texture"] is None else 20+10*corners
    if not indices or indices != list(range(indices[0],indices[-1]+1)):
        raise ValueError("disjoint sheet strips")
    return indices[0], indices[-1]+1


def describe(job):
    disc, lba, physical, xax = job
    with disc.open("rb") as f:
        data = Iso(f).read(lba + 512*physical, 1 << 20)
    model = convert(data, References())
    h = struct.unpack_from("<28I", data)
    spheres = node_spheres(extent(data, h[4], h[5]))
    streams = dict(model["streams"])
    inherited = model["inherited_blend"]
    if inherited and physical == 53:
        # All six untextured strips have zero source alpha: both authored
        # destination factors leave the existing framebuffer unchanged.
        if inherited["affected_draws"] != list(range(1134,1140)):
            raise ValueError("changed transparent strips")
        streams["polygon"] = inherited["src_alpha_inverse_src_alpha"]
    if physical == 679:
        if not model["composition"] or model["composition"]["affected_draws"] != list(range(128)):
            raise ValueError("changed subtractive prefix")
        streams["polygon"] = model["composition"]["polygon"]
    joints = {row[2] for row in struct.iter_unpack("<iHH3f3i3f", streams["skeleton"]["data"])}
    if (not 2 <= len(spheres) == model["nodes"] <= 230 or spheres[0][3] <= 0
            or len(joints | {0}) > 162 or model["vertices"] > 7040
            or not 1 <= streams["material"]["bytes"]//48 <= 10
            or streams["material"]["bytes"] % 48 or "polygon" not in streams
            or sum(d["corners"] for d in model["draws"] if d.get("blend_enabled", d["section"] == 4))
                != BLENDED.get(physical, 0)):
        raise ValueError(f"unsupported geometry: {physical}")
    def ref(payload):
        return payload["sha256"], payload["bytes"]

    clips = [(c["index"], c["frames"], c["channels"], ref(c["payload"])) for c in model["motions"]]
    if [c[0] for c in clips] not in ([0, 2], [0, 1, 2, 4, 5, 6], [0, 2, 4, 5, 6], [0, 2, 3, 4, 5, 6], list(range(7))):
        raise ValueError(f"unsupported motions: {physical}")
    textures, identifiers, books = [], [], []
    moving, graded, cutouts = [], [], []
    for i, surface in enumerate(model["surfaces"]):
        layout = surface["layout"]
        w, h = layout["width"], layout["height"]
        book = layout.get("codebook_entries", 0)
        expected = 8*book + w*h//4 if book else 2*w*h
        pal = layout["format"] == "pal8-argb8888"
        if pal:
            graded.append(i)
            expected = w*h + 1024
        elif not surface["opaque"]:
            cutouts.append(i)
        if (i >= 15 or not 0 <= surface["texture"] < 256
                or (not surface["opaque"] and physical not in SPECIAL)
                or layout["format"] != ("pal8-argb8888" if pal else "vq-argb1555" if book else "twiddled-argb1555")
                or layout.get("sample_address_bias", 0) != (8*(book-256) if book else 0)
                or expected != surface["payload"]["bytes"] or expected % 32):
            raise ValueError(f"unsupported surface: {physical}/{i}")
        if motion := surface["motion"]:
            if book or physical not in SPECIAL + PAIRED + DUAL + SHEETS + (678,):
                raise ValueError(f"unsupported moving texture: {physical}/{i}")
            tracks = list(struct.iter_unpack("<BBBB7H", motion["tracks"]["data"]))
            cells = list(struct.iter_unpack("<2H", motion["cells"]["data"]))
            if motion["cursors"]["data"] != b"".join(struct.pack("<IbbBB",0,0,int(t[0]==3),0,0) for t in tracks):
                raise ValueError(f"unexpected initial cursor: {physical}")
            motion = dict(surface=i, tracks=tracks, cells=cells)
            if physical in SHEETS:
                motion["span"] = sheet_span(model, surface, tracks, cells)
            moving.append(motion)
        books.append(book)
        textures.append((w, h, ref(surface["payload"])))
        identifiers.append(surface["texture"])
    wanted = {8:3, 548:4, 92:2, 475:2}.get(physical, int(physical in PAIRED or physical == 678))
    if physical not in SPECIAL and len(moving) != wanted:
        raise ValueError(f"missing animation: {physical}")
    if sorted(set(identifiers)) != identifiers or any(
            d["texture"] is not None and d["texture"] not in identifiers for d in model["draws"]):
        raise ValueError(f"invalid sampler IDs: {physical}")
    extra = {}
    if physical == 671:
        # Ta_Eff_109 requests camera 19 on XAX 737, not the other data
        # beyond the declared motion, six RH2s and first CMOT.
        from prepare_monster_events import camera
        if xax != 737 or data[4:8] != struct.pack("<I", 0x8029f805):
            raise ValueError("unexpected summon model")
        at = struct.unpack_from("<I", data, 12)[0]
        for magic, offset in [(0x1a544f4d, 4)] * 2 + [(0x324852, 8)] * 6:
            if struct.unpack_from("<I", data, at)[0] != magic:
                raise ValueError("unexpected summon track layout")
            at += struct.unpack_from("<I", data, at + offset)[0]
        size = struct.unpack_from("<I", data, at + 8)[0]
        extra["summon_camera"] = camera(extent(data, at, size)).hex()
    if physical in SPECIAL:
        extra.update(program=moving, graded=graded, cutouts=cutouts)
        moving = []
    return dict(**extra, physical=physical, xax=xax, identifiers=identifiers, translation=model["translation_factor"], spheres=spheres,
                body=[ref(streams[k]) for k in BODY], clips=clips, surfaces=textures, books=books,
                blink=moving[0] if len(moving)==1 else None, multi=moving if len(moving)>1 else None,
                vertices=model["vertices"], strips=model["strips"],
                corners=sum(d["corners"] for d in model["draws"]))


def generate(disc, package, output):
    with disc.open("rb") as f:
        iso = Iso(f)
        elf = iso.read(*iso.find("SLUS_205.15"))
        lba, size = iso.find("DATA/MONSTER.MRG")
        if digest(elf) != ELF or size != 683 << 20:
            raise ValueError("unexpected monster source")
        from hashlib import sha256
        check = sha256()
        for i in range(683):
            check.update(iso.read(lba + 512*i, 1 << 20))
        if check.hexdigest() != MONSTER:
            raise ValueError("unexpected MONSTER.MRG")
    read = image_reader(elf)
    ids = struct.unpack("<854H", read(0x2cd8a0, 1708))
    decks = list(struct.iter_unpack("<41H", read(0x2d0970, 51*82)))[26:]
    units = {c & 4095 for deck in decks for c in deck[1:] if (c & 4095) < 683}
    if (len(FIELD) != 621 or len(set(INLINE + FIELD)) != 683 or len(units) != 379
            or any(ids.count(i) != 1 for i in FIELD)):
        raise ValueError("wrong field roster or nonunique mapping")
    catalog = dict(members(package))
    jobs = [(disc, lba, i, ids.index(i)) for i in FIELD]
    rows = []
    with ProcessPoolExecutor(max_workers=4) as pool:
        for row in pool.map(describe, jobs):
            refs = row["body"] + [c[-1] for c in row["clips"]] + [s[-1] for s in row["surfaces"]]
            row["offsets"] = [catalog[ref] for ref in refs]
            rows.append(row)
    output.write_text(json.dumps(rows, separators=(",", ":")) + "\n")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ("disc", "package", "output"):
        cli.add_argument(name, type=Path)
    generate(**vars(cli.parse_args()))
