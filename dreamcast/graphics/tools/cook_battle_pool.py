"""Verify shared battle particle and smoke cells without borrowing live CLUT banks."""
import argparse
import csv
from pathlib import Path
import struct
from cook_battle_textures import convert, extract
from monster_inventory import digest


def shared_sampler(bindings, slot=0, members=None):
    # Physical MONSTER ordinals follow BMODULE offsets, not selector IDs.
    catalog = Path(__file__).resolve().parents[3] / "config/modules.tsv"
    with catalog.open() as f:
        offsets = {row["name"]: int(row["offset"], 0) for row in csv.DictReader(f, delimiter="\t")
                   if row["mrg"] == "BMODULE.MRG"}
    keys = set()
    smoke = ("b038", "b356")
    if members is None:
        members = smoke if slot else (*smoke, "b008", "b086", "b096", "b276", "b278",
                                      "b227", "b350", "b514", "b515", "b517", "b538", "b548", "b595", "b618")
    for name in members:
        ordinal, remainder = divmod(offsets[name], 32768)
        if remainder:
            raise ValueError(f"unaligned source member: {name}")
        key, = [key for model, index, key in bindings if (model, index) == (ordinal, slot)]
        keys.add(key)
    if len(keys) != 1:
        raise ValueError(f"battle particle slot {slot} is no longer shared")
    return keys.pop()


RIPPLES = "b048 b204 b226 b243 b253 b474 b578 b604 b619 b622 b639".split()


def ripple_cells(images, bindings):
    with (Path(__file__).resolve().parents[3] / "config/modules.tsv").open() as f:
        offsets = {row["name"]: int(row["offset"], 0) for row in csv.DictReader(f, delimiter="\t")}
    slots = {(model, index): sha for model, index, sha in bindings}
    for slot, size in enumerate(([128,128], [128,64], [128,64])):
        keys = set()
        for member in RIPPLES:
            ordinal, tail = divmod(offsets[member], 32768)
            if tail:
                raise ValueError(f"unaligned battle member: {member}")
            keys.add(slots[ordinal, slot])
        key, = keys
        indices, colors, layout = convert(images[key])
        if (layout["sampler"] != size or layout["uploaded"] != size or
                len(indices) != size[0]*size[1] or len(colors) != 1024):
            raise ValueError(f"unexpected ripple sampler {slot}")
        yield argb4444(indices, colors)


def argb4444(indices, colors):
    table = [struct.pack("<H", sum(((v + 8) // 17) << (4*i) for i, v in enumerate(pixel)))
             for pixel in struct.iter_unpack("4B", colors)]
    return b"".join(table[i] for i in indices)


def particle_cells(images, sha):
    indices, colors, layout = convert(images[sha])
    if (layout["sampler"] != [128, 64] or layout["uploaded"] != [128, 64] or
            len(indices) != 8192 or len(colors) != 1024):
        raise ValueError("unexpected battle particle sampler")
    # Twiddled indices already have the two 64x64 Morton squares in order.
    # Use the nearest 4-bit components (including fractional alpha).
    return argb4444(indices, colors)


def emitter_sheet(images, bindings, members, slot, width, height=64):
    data, palette, layout = convert(images[shared_sampler(bindings, slot, members)])
    if (palette or layout["sampler"] != [width, height] or layout["uploaded"] != [width, height] or
            layout["format"] != "twiddled-argb1555" or len(data) != width*height*2):
        raise ValueError(f"unexpected emitter sampler: {members} slot {slot}")
    return data


def burst_sheets(images, bindings):
    # One sector-aligned range per distinct model sheet. Decode the CLUT
    # offline; the small exact VQ sheet needs no expansion.
    narrow = ("b261", "b587", "b643")
    wide = ("b100", "b141")
    for members, slot, height, fmt in (
        (narrow, 0, 64, "pal8-argb8888"), (narrow, 1, 64, "pal8-argb8888"),
        (("b587",), 2, 128, "pal8-argb8888"),
        ((*wide, "b599"), 0, 128, "pal8-argb8888"), (wide, 1, 128, "vq-argb1555"),
        (("b599",), 1, 128, "twiddled-argb1555"), (("b599",), 2, 128, "pal8-argb8888"),
    ):
        data, colors, layout = convert(images[shared_sampler(bindings, slot, members)])
        if (layout["sampler"] != [128, height] or layout["uploaded"] != [128, height] or
                layout["format"] != fmt or len(colors) != (1024 if fmt.startswith("pal") else 0)):
            raise ValueError(f"unexpected burst sampler: {members} slot {slot}")
        sheet = argb4444(data, colors) if colors else data
        if fmt.startswith("vq"):
            # Fill unused low indices to keep the whole direct read in
            # three sectors. Existing 2x2 vector indices stay unchanged.
            sheet = bytes(8 * layout["index_base"]) + sheet
        if len(sheet) != (6144 if fmt.startswith("vq") else height * 256):
            raise ValueError("unexpected burst extent")
        yield sheet


def orbit_sheets(disc, images, bindings, cells):
    if particle_cells(images, shared_sampler(bindings, 2, ("b520", "b760"))) != cells:
        raise ValueError("orbit slot 2 no longer matches the shared particle sheet")
    data, colors, layout = convert(images[shared_sampler(bindings, 1, ("b425",))])
    if (layout["sampler"] != [128, 128] or layout["uploaded"] != [128, 128] or
            len(data) != 16384 or len(colors) != 1024):
        raise ValueError("unexpected B425 sampler")
    yield argb4444(data, colors)
    if (particle_cells(images, shared_sampler(bindings, 2, ("b425",))) !=
            particle_cells(images, shared_sampler(bindings, 1, ("b350",)))):
        raise ValueError("B425 no longer shares BATDARK")
    yield emitter_sheet(images, bindings, ("b428", "b520"), 0, 128)
    # Three 32-wide columns, already padded to the sampler's power-of-two width.
    data, colors, layout = convert(images[shared_sampler(bindings, 1, ("b428",))])
    if (layout["sampler"] != [128, 64] or layout["uploaded"] != [96, 64] or
            len(data) != 8192 or len(colors) != 1024):
        raise ValueError("unexpected B428 sampler")
    yield argb4444(data, colors)
    yield particle_cells(images, shared_sampler(bindings, 1, ("b760",)))
    yield particle_cells(images, shared_sampler(bindings, 0, ("b547",)))
    if (emitter_sheet(images, bindings, ("b547",), 1, 128) !=
            emitter_sheet(images, bindings, ("b272",), 1, 128)):
        raise ValueError("B547 no longer shares BATBLM1")
    yield emitter_sheet(images, bindings, ("b615",), 0, 128)
    # Category 4 sheet 15, cell family 0x9b. Include the border texels
    # around the four inset rectangles for the bilinear sampler.
    from cook_b540_trail import effect_atlas, twiddled
    atlas = effect_atlas(disc)
    cells = bytearray(16384)
    for y in range(64):
        for x in range(128):
            src = 2 * twiddled(128+x, 64+y, 256)
            dst = 2 * twiddled(x, y, 64)
            cells[dst:dst+2] = atlas[src:src+2]
    yield cells


def arc_sheets(disc, images, bindings, dest):
    from cook_b540_trail import effect_atlas
    from monster_inventory import Iso
    from cook_tutorial_curse import ARCHIVE_SHA

    # Model slots are per member, not per shape. A duplicate must still
    # be byte-identical at its actual uploaded address in the earlier pack.
    models = {
        "b035": (0,),
        "b077": (1, 2, 3,),
        "b090": (1, 2,),
        "b208": (3, 2, 4,),
        "b230": (5, 2,),
        "b245": (1, 6, 2,),
        "b254": (7, 5,),
        "b288": (8, 2,),
        "b478": (1, 8, 2,),
        "b525": (8, 2, 5,),
        "b772": (6, 2, 9,),
        "b843": (5, 1, 2, 10,),
        "b075": (1, 4,),
        "b076": (1,),
        "b171": (2,),
        "b042": (1,),
        "b155": (1,),
        "b160": (1,),
        "b473": (1,),
        "b024": (1,),
        "b050": (1,),
        "b239": (1,),
        "b251": (2, 5, 13,),
        "b368": (2, 5, 14,),
        "b480": (1, 15, 2,),
        "b109": (1, 15, 10,),
        "b240": (1, 13, 4,),
        "b095": (1, 15, 3,),
        "b213": (5, 15, 2,),
        "b534": (5, 13, 3,),
        "b110": (6, 16),
        "b459": (7, 17),
        "b460": (6, 16),
        "b469": (4, 18),
        "b164": (6, 16),
        "b586": (7, 17),
        "b609": (7, 17),
        "b210": (6, 16),
        "b536": (6, 16),
        "b559": (8, 19),
        "b410": (7, 17),
        "b497": (4, 18),
        "b190": (6, 16),
    }
    sheets = {}
    for member, slots in models.items():
        for slot, image in enumerate(slots):
            key = shared_sampler(bindings, slot, (member,))
            if sheets.setdefault(image, key) != key:
                raise ValueError(f"arc sampler mismatch: {member} slot {slot}")
    reused = {0: ("BATRAD", 0), 2: ("BATBLM1", 0), 3: ("BATSHOW", 32768),
              4: ("BATSHOW", 0), 6: ("BATLINE", 16384), 8: ("BATORBIT", 32768),
              9: ("BATBURST", 65536)}
    columns = bytearray()
    for i in (13, 14, 15):
        data, clut, layout = convert(images[sheets[i]])
        if (clut or layout["sampler"] != [32, 128] or layout["uploaded"] != [32, 128]
                or layout["format"] != "twiddled-argb1555" or len(data) != 8192):
            raise ValueError(f"unexpected column sheet {i}")
        if i == 13:
            if data != (dest / "UI/BATRAD.PVR").read_bytes()[16384:24576]:
                raise ValueError("changed radial column")
        else:
            columns.extend(data)
    (dest / "UI/BATCOL.PVR").write_bytes(columns)
    bolts = bytearray()
    for i in range(16, 20):
        data, clut, layout = convert(images[sheets[i]])
        if (clut or layout["sampler"] != [128, 64] or layout["uploaded"] != [128, 64]
                or layout["format"] != "twiddled-argb1555" or len(data) != 16384):
            raise ValueError(f"unexpected bolt sheet {i}")
        bolts.extend(data)
    (dest / "UI/BATBOLT.PVR").write_bytes(bolts)
    for i in range(11):
        data, clut, layout = convert(images[sheets[i]])
        size = [128, 128 if i in (5, 9) else 64]
        pal = i in (1, 5, 9)
        if (layout["sampler"] != size or layout["uploaded"] != size or
                layout["format"] != ("pal8-argb8888" if pal else "twiddled-argb1555")):
            raise ValueError(f"unexpected arc sheet {i}")
        if pal:
            data = argb4444(data, clut)
        if i in reused:
            name, offset = reused[i]
            packed = (dest / f"UI/{name}.PVR").read_bytes()
            if packed[offset:offset+len(data)] != data:
                raise ValueError(f"changed arc sheet in {name}")
        else:
            yield data

    with disc.open("rb") as f:
        iso = Iso(f)
        archive = iso.read(*iso.find("DATA/TEXEFF.MRG"))
    if digest(archive) != ARCHIVE_SHA:
        raise ValueError("wrong arc effect archive")
    at = 0
    for _ in range(3):
        n, = struct.unpack_from("<I", archive, at+8)
        record = archive[at:at+n]
        at += n
    data, clut, layout = convert(record)
    if clut or len(data) != 16384 or layout["sampler"] != [128, 64]:
        raise ValueError("unexpected shared smoke sampler")
    yield data
    # Upper half of the common atlas. Two independent 128x128 Morton
    # ranges keep each direct read within 32 KiB.
    atlas = effect_atlas(disc)
    yield atlas[:32768]
    yield atlas[65536:98304]


def shower_sheets(images, bindings):
    from cook_b540_trail import twiddled
    for group in (("b103",), ("b274",), ("b244", "b419")):
        yield emitter_sheet(images, bindings, group, 1, 128)
    for group, slot in ((("b103",), 2), (("b244", "b419"), 0)):
        data, colors, layout = convert(images[shared_sampler(bindings, slot, group)])
        if (layout["sampler"] != [128, 128] or layout["uploaded"] != [128, 128] or
                len(data) != 16384 or len(colors) != 1024):
            raise ValueError("unexpected shower band")
        if slot == 0 and convert(images[shared_sampler(bindings, 2, ("b274",))])[:2] != (data, colors):
            raise ValueError("B274 no longer shares the B244/B419 band")
        yield argb4444(data, colors)
    # The other two controllers use cell 3 of their line sheet.
    for name in ("b103", "b274"):
        sheet = emitter_sheet(images, bindings, (name,), 0, 256, 128)
        dst = bytearray(8192)
        for y in range(64):
            for x in range(64):
                src = 2 * twiddled(156+x, y, 128)
                at = 2 * twiddled(x, y, 64)
                dst[at:at+2] = sheet[src:src+2]
        yield dst


def beam_sheets(images, bindings):
    from cook_b540_trail import twiddled
    yield emitter_sheet(images, bindings, ("b047",), 0, 128, 128)
    yield emitter_sheet(images, bindings, ("b102", "b600"), 0, 128, 128)
    indices, colors, layout = convert(images[shared_sampler(bindings, 1, ("b102",))])
    if (layout["sampler"] != [128, 128] or layout["uploaded"] != [128, 128] or
            len(indices) != 16384 or len(colors) != 1024):
        raise ValueError("unexpected B102 streak sampler")
    # A 32x64 strip is not contiguous in the original square. Store
    # the five cells as independent Morton rectangles, four then one.
    for cell in range(5):
        dst = bytearray(2048)
        for y in range(64):
            for x in range(32):
                dst[twiddled(x, y, 32)] = indices[twiddled(x+cell%4*32, y+cell//4*64, 128)]
        yield argb4444(dst, colors)


def drift_sheets(disc, images, bindings, cells):
    from cook_b540_trail import effect_atlas, twiddled
    from cook_tutorial_curse import ARCHIVE_SHA
    from monster_inventory import Iso
    from rh2_surface import raster
    # B057: one fixed streak cell and eight 16x16 frames down the right edge.
    atlas = effect_atlas(disc)
    for left, top, side, count in ((176, 96, 32, 1), (240, 0, 16, 8)):
        sheet = bytearray(2 * side * side * count)
        for y in range(side * count):
            for x in range(side):
                src = 2 * twiddled(left+x, top+y, 256)
                dst = 2 * twiddled(x, y, side)
                sheet[dst:dst+2] = atlas[src:src+2]
        yield sheet
    # B416: the second emitter shares the battle particles, the first
    # samples category 4 ID 2. The ring and spark setups have no draws.
    if particle_cells(images, shared_sampler(bindings, 1, ("b416",))) != cells:
        raise ValueError("B416 no longer shares BATPOOL")
    with disc.open("rb") as file:
        iso = Iso(file)
        raw = iso.read(*iso.find("DATA/TEXEFF.MRG"))
    record = raw[2*9088:3*9088]
    if digest(raw) != ARCHIVE_SHA or digest(record) != "17ddb80866fa11c968e34fc65d744fdc8512c27f7a264ceb30b21b1c3256280f":
        raise ValueError("unexpected B416 sampler")
    yield raster(record, 128, 64)


def radial_sheets(disc, images, bindings):
    from cook_b540_trail import effect_atlas, twiddled
    shared_sampler(bindings, 0, ("b396", "b606", "b008"))
    shared_sampler(bindings, 2, ("b549", "b520"))
    shared_sampler(bindings, 1, ("b549", "b428"))
    first = emitter_sheet(images, bindings, ("b236",), 0, 128)
    if first != emitter_sheet(images, bindings, ("b396", "b606"), 1, 128):
        raise ValueError("radial smoke sheets differ")
    yield first
    yield emitter_sheet(images, bindings, ("b396",), 2, 32, 128)
    # B236 uses category 4 slot 15, not the B396 model's narrow band.
    # Retain both horizontal neighbours of the authored 143..174 panel.
    atlas = effect_atlas(disc)
    band = bytearray(64*128*2)
    for y in range(128):
        for x in range(64):
            src = 2 * twiddled(128+x, y, 256)
            dst = 2 * twiddled(x, y, 64)
            band[dst:dst+2] = atlas[src:src+2]
    yield band
    yield emitter_sheet(images, bindings, ("b549",), 0, 128)
    if shared_sampler(bindings, 0, ("b631",)) != shared_sampler(bindings, 1, ("b425",)):
        raise ValueError("B631 no longer shares the B425 particle sheet")
    data, palette, layout = convert(images[shared_sampler(bindings, 1, ("b631",))])
    if (layout["sampler"] != [128, 32] or layout["uploaded"] != [128, 32] or
            len(data) != 4096 or len(palette) != 1024):
        raise ValueError("unexpected B631 sampler")
    yield argb4444(data, palette)


def cook(disc, dest):
    images, bindings = extract(disc)
    payload = particle_cells(images, shared_sampler(bindings))
    dark = particle_cells(images, shared_sampler(bindings, 1, ("b350",)))
    smoke, palette, layout = convert(images[shared_sampler(bindings, 1)])
    if (palette or layout["sampler"] != [256, 64] or layout["uploaded"] != [256, 64] or
            layout["format"] != "twiddled-argb1555" or len(smoke) != 32768):
        raise ValueError("unexpected smoke strip sampler")
    result = dest / "UI/BATPOOL.PVR"
    result.parent.mkdir(exist_ok=True, parents=True)
    result.write_bytes(payload)
    (dest / "UI/BATDARK.PVR").write_bytes(dark)
    (dest / "UI/BATRISE.PVR").write_bytes(emitter_sheet(images, bindings, ("b197",), 0, 64))
    (dest / "UI/BATRING.PVR").write_bytes(emitter_sheet(images, bindings, ("b227", "b514"), 1, 256))
    for slot, height in enumerate((128, 64)):
        (dest / f"UI/BATBLM{slot}.PVR").write_bytes(emitter_sheet(images, bindings, ("b272",), slot, 128, height))
    (dest / "UI/BATSWAY.PVR").write_bytes(b"".join(
        emitter_sheet(images, bindings, ("b636",), slot, 128) for slot in range(3)))
    (dest / "UI/BATSMOKE.PVR").write_bytes(smoke)
    (dest / "UI/BATBURST.PVR").write_bytes(b"".join(burst_sheets(images, bindings)))
    (dest / "UI/BATORBIT.PVR").write_bytes(b"".join(orbit_sheets(disc, images, bindings, payload)))
    (dest / "UI/BATRAD.PVR").write_bytes(b"".join(radial_sheets(disc, images, bindings)))
    (dest / "UI/BATSHOW.PVR").write_bytes(b"".join(shower_sheets(images, bindings)))
    (dest / "UI/BATBEAM.PVR").write_bytes(b"".join(beam_sheets(images, bindings)))
    (dest / "UI/BATDRIFT.PVR").write_bytes(b"".join(drift_sheets(disc, images, bindings, payload)))
    # B447's second slot is the existing BATPOOL. Its first is independent.
    if shared_sampler(bindings, 1, ("b447",)) != shared_sampler(bindings):
        raise ValueError("B447 spark sheet no longer aliases BATPOOL")
    for m, owner, slot in (("b269", "b272", 1), ("b489", "b615", 0), ("b545", "b447", 0)):
        if (emitter_sheet(images, bindings, (m,), 0, 128) !=
                emitter_sheet(images, bindings, (owner,), slot, 128)):
            raise ValueError(f"{m} no longer shares the {owner} sheet")
    (dest / "UI/BATLINE.PVR").write_bytes(b"".join(
        emitter_sheet(images, bindings, (m,), 0, 128)
        for m in ("b447", "b496")))
    (dest / "UI/BATRIP.PVR").write_bytes(b"".join(ripple_cells(images, bindings)))
    (dest / "UI/BATARC.PVR").write_bytes(b"".join(arc_sheets(disc, images, bindings, dest)))
    (dest / "UI/CRAIN.PVR").write_bytes(b"".join(rain_views(disc)))
    from cook_c_scene import install
    install(disc, dest)
    from cook_b_mesh import install as install_b_mesh
    install_b_mesh(images, bindings, dest, disc)
    return digest(payload)


def rain_views(disc):
    """Direct Morton views: five slot-15 crops, slot 9, slot-15 strip, slots 2/6."""
    from cook_b540_trail import effect_atlas, twiddled
    source = effect_atlas(disc)
    for left, top, width, height in ((143, 0, 32, 64), (176, 0, 64, 32),
                                     (128, 129, 128, 64), (10, 0, 64, 128),
                                     (128, 128, 128, 64)):
        dst = bytearray(width * height * 2)
        for y in range(height):
            for x in range(width):
                a = 2 * twiddled(left + x, top + y, 256)
                b = 2 * twiddled(x, y, min(width, height))
                dst[b:b+2] = source[a:a+2]
        yield bytes(dst)
    from cook_c_effect_sheets import pack
    from monster_inventory import Iso
    with disc.open("rb") as stream:
        iso = Iso(stream)
        data, meta = pack(iso.read(*iso.find("DATA/TEXEFF.MRG")), [31, 6, 15])
    for slot in (9, 2, 6):
        sheet = meta["images"][slot]
        if (sheet["width"], sheet["height"]) != (128, 64):
            raise ValueError(f"unexpected effect sheet {slot}")
        if slot == 2:
            # Eight 16x16 cells down the right edge of slot 15.
            cells = [2 * twiddled(240, y, 256) for y in range(0, 128, 16)]
            yield b"".join(source[a:a+512] for a in cells)
        offset = sheet["bands"][0]["offset"]
        yield data[offset:offset + sheet["bytes"]]


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("disc", type=Path)
    p.add_argument("dest", type=Path)
    args = p.parse_args()
    print(cook(args.disc, args.dest))
