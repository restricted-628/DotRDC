"""Bind the five visible viewer models to existing MODEL.AFS members, privately."""
import argparse
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from complete_scene_models import original_members
from cook_practice import ELF, MODEL, Payloads, Skeleton, convert
from monster_inventory import Iso, digest, extent, image_reader
from prepare_field_bounds import node_spheres, sphere_initializer
from rh2_surface import storage_order

ARCHIVE = "5cbbe429b1ce98e5cc23e4cc457d50612bef6f92df578095547c6b4ab6ea440a"


def generate(disc, package, output):
    with disc.open("rb") as stream:
        iso = Iso(stream)
        elf = iso.read(*iso.find("SLUS_205.15"))
        archive = iso.read(*iso.find("DATA/MODEL.MRG"))
    afs = package.read_bytes()
    if digest(elf) != ELF or digest(archive) != MODEL or digest(afs) != ARCHIVE:
        raise ValueError("unexpected viewer source or cooked package")
    read = image_reader(elf)
    ordinal = struct.unpack("<H", read(0x292ba4 + 4*8, 2))[0] + 1
    numbers = struct.unpack("<6h", read(0x2cecb8 + 80, 12))
    if ordinal != 34 or numbers != tuple(range(100, 106)):
        raise ValueError("unexpected group 4 set 1")
    count, = struct.unpack_from("<I", afs, 4)
    members = {}
    for offset, size in struct.iter_unpack("<II", afs[8:8+8*count]):
        members.setdefault(digest(extent(afs, offset, size)), (offset, size))

    rows, images, plans, spheres = {}, {}, [], []
    def bind(desc):
        sha = desc["sha256"]
        offset, size = members[sha]
        stored = (size + 2047) & ~2047
        if desc["bytes"] != size or any(afs[offset+size:offset+stored]):
            raise ValueError("wrong member size or padding")
        if sha not in rows:
            array = ", ".join(f"0x{x:02x}" for x in bytes.fromhex(sha))
            rows[sha] = (len(rows), f"    {{ {offset}, {size}, {stored}, {{ {array} }} }},")
        return rows[sha][0]

    with TemporaryDirectory() as tmp:
        pool = Payloads(Path(tmp))
        for group, i, slot, _, data in original_members(read, archive):
            if group != ordinal or slot == 39:  # booked, not drawn
                continue
            model = convert(data, pool)
            if slot != 34 + len(plans) or i != len(plans) or any(d["weighted"] for d in model["draws"]):
                raise ValueError("unexpected viewer topology")
            body = data[:model["rh0_bytes"]]
            skeleton = Skeleton(body)
            bounds = node_spheres(extent(body, skeleton.header[4], skeleton.header[5]))
            if len(bounds) != model["nodes"] or bounds[0][3] <= 0:
                raise ValueError("invalid room bounds")
            first = len(spheres)
            spheres.extend(bounds)
            ids = [bind(model["streams"][k]) for k in ("vertex","polygon","skin","material","skeleton")]
            channels = frames = 0
            if model["motions"]:
                clip, = model["motions"]
                channels, frames = clip["channels"], clip["frames"]
                if clip["index"] or channels != 2 or not 0 < frames < 65536:
                    raise ValueError("unsupported viewer motion")
                ids.append(bind(clip["payload"]))
            else:
                ids.append(255)

            textures = []
            for texture in model["surfaces"]:
                layout = texture["layout"]
                w, h = layout["width"], layout["height"]
                if (texture["texture"] != len(textures) or layout["format"] != "twiddled-argb1555"
                        or w*h*2 != texture["payload"]["bytes"] or w*h % 1024):
                    raise ValueError("unsupported viewer surface")
                animated = slot in (36, 37) and not textures
                if bool(texture["motion"]) != animated:
                    raise ValueError("unexpected texture clock")
                if animated:
                    # Each 16 KiB subview must have exactly the ordering of a
                    # standalone twiddled image. No runtime retwiddle or copy.
                    if (w, h) != (256, 128) or storage_order(w, h, True) != [
                            (p // 64)*256 + p % 64 + cell*64 for cell in range(4)
                            for p in storage_order(64, 128, True)]:
                        raise ValueError("non-contiguous animated cells")
                    if any(b["clamp"] != 5 for b in texture["bindings"]):
                        raise ValueError("animated cell requires clamp on both axes")
                    for key, expected in (("tracks", "0101ff040100051000004000800000000000"),
                                          ("cells", "000000004000000080000000c0000000"),
                                          ("cursors", "0000000000000000")):
                        desc = texture["motion"][key]
                        if desc["sha256"] != digest(bytes.fromhex(expected)) or desc["sha256"] not in members:
                            raise ValueError("changed counted frame cycle")
                key = (bind(texture["payload"]), w, h)
                textures.append(images.setdefault(key, len(images)))
            if not 1 <= len(textures) <= 3:
                raise ValueError("unexpected texture count")
            # Only texture 0 of these two slots is translucent.
            polygon = (pool.path / model["streams"]["polygon"]["sha256"]).read_bytes()
            cursor = 0
            for d in model["draws"]:
                mixed = slot in (36, 37) and d["texture"] == 0
                if d.get("blend_enabled", d["section"] == 4) != mixed:
                    raise ValueError("unexpected translucent face")
                # This recipe contains only textured type-84 strips. Verify
                # their UV domain before scaling U by four in the TA writer.
                if d["texture"] is None or polygon[cursor + 12] != 84:
                    raise ValueError("unexpected room strip format")
                cursor += 20
                corners = extent(polygon, cursor, d["corners"] * 10)
                if mixed and any(not (0 <= u <= .25 and 0 <= v <= 1)
                                 for _, u, v in struct.iter_unpack("<Hff", corners)):
                    raise ValueError("animated strip escapes its cell")
                cursor += len(corners)
            if polygon[cursor:] != b"\xff\0":
                raise ValueError("unexpected room polygon tail")
            def array(values):
                return "{ " + ", ".join(map(str, values)) + " }"
            plans.append(f"    {{ {array(ids)}, {array(textures)}, {len(textures)}, {first}, "
                         f"{len(bounds)}, {channels}, {frames}, {model['strips']}, {skeleton.factor.hex()}f }},")
    if len(plans) != 5 or len(images) != 7 or len(rows) >= 255:
        raise ValueError("unexpected viewer plan")
    output.write_text("\n".join([
        f"enum {{ ROOM_BYTES = {len(afs)} }};",
        "static const dotr_model_extent_t ranges[] = {",
        *(row for _, row in rows.values()), "};",
        "static const room_image_t images[] = {",
        *(f"    {{ {n}, {w}, {h} }}," for n, w, h in images), "};",
        "static const dotr_model_node_sphere_t spheres[] = {",
        *(f"    {sphere_initializer(s)}," for s in spheres), "};",
        "static const room_plan_t plans[] = {", *plans, "};", ""]))
    print(f"viewer: {len(plans)} models, {len(spheres)} nodes, {len(rows)} members, "
          f"{len(images)} images, {sum(w*h*2 for n,w,h in images)} texture bytes")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for arg in ("disc", "package", "output"):
        cli.add_argument(arg, type=Path)
    args = cli.parse_args()
    generate(args.disc, args.package, args.output)
