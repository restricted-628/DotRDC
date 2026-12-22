"""Bind all board leader classes to verified textures in the selected MODEL.AFS."""
import argparse
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

from complete_scene_models import LEADER_BASES, original_members
from cook_practice import ELF, MODEL, Payloads, Skeleton, convert
from monster_inventory import Iso, digest, extent, image_reader
from prepare_field_bounds import node_spheres, sphere_initializer
from prepare_viewer_room import ARCHIVE

BASE_PLAN = "1a6491329db4ffc4bac4762b90fd2c2c68ee76d27f7d9e318a1216a7e95c2f30"
LEADER_PLAN = "03575e95e766c0deeab2821fb40e2c0fa90e9a6a93ef951c71acc4d0b6ef0813"


def generate(disc, package, output):
    with disc.open("rb") as stream:
        iso = Iso(stream)
        elf = iso.read(*iso.find("SLUS_205.15"))
        archive = iso.read(*iso.find("DATA/MODEL.MRG"))
    afs = package.read_bytes()
    if digest(elf) != ELF or digest(archive) != MODEL or digest(afs) != ARCHIVE:
        raise ValueError("unexpected duel leader source or cooked package")
    count, = struct.unpack_from("<I", afs, 4)
    members = {digest(extent(afs, off, size)): (off, size)
               for off, size in struct.iter_unpack("<II", afs[8:8+8*count])}

    # Keep the signed-off stage plan intact. Its two private surface slots
    # are the only members that can vary; all other bytes must be identical.
    plan = (output.parent / "practice_assets_ranges.inc").read_bytes()
    bounds = (output.parent / "practice_field_bounds.inc").read_text()
    if digest(plan) != BASE_PLAN:
        raise ValueError("unexpected base leader binding")
    shared = None
    rows = []
    with TemporaryDirectory() as tmp:
        pool = Payloads(Path(tmp))
        for ordinal, part, slot, _, data in original_members(image_reader(elf), archive):
            if ordinal < LEADER_BASES[0]:
                continue
            side, index = divmod(len(rows), 21)
            if side >= 2 or ordinal != LEADER_BASES[side]+index or part or slot != side+5:
                raise ValueError("unexpected leader class order")
            model = convert(data, pool)
            skeleton = Skeleton(data)
            root, = node_spheres(extent(data, skeleton.header[4], skeleton.header[5]))
            name = f"dotr_practice_leader_sphere_{slot} = {sphere_initializer(root)};"
            if name not in bounds or model["motions"] or model["nodes"] != 1:
                raise ValueError(f"unexpected leader skeleton at {ordinal}")
            identity = model["streams"], model["translation_factor"], root
            if shared is None:
                shared = identity
            if identity != shared or model["composition"] or model["inherited_blend"]:
                raise ValueError(f"leader {ordinal} requires separate geometry")
            surface, = model["surfaces"]
            layout = surface["layout"]
            if (surface["texture"] or surface["motion"] or layout["format"] != "twiddled-argb1555"
                    or (layout["width"], layout["height"]) != (128, 256)):
                raise ValueError(f"unsupported leader texture at {ordinal}")
            sha = surface["payload"]["sha256"]
            offset, size = members[sha]
            if size != 65536 or offset % 2048:
                raise ValueError(f"invalid leader member at {ordinal}")
            values = ", ".join(f"0x{x:02x}" for x in bytes.fromhex(sha))
            rows.append(f"    {{{offset}, {size}, {size}, {{{values}}}}},")
    if len(rows) != 42 or len(set(rows)) != 42:
        raise ValueError("incomplete leader set")
    # Freeze the class order as well as the set of valid texture hashes.
    table = ("static const dotr_model_extent_t duel_leader_images[] = {\n"
             + "\n".join(rows) + "\n};\n").encode("ascii")
    if digest(table) != LEADER_PLAN:
        raise ValueError("leader class-to-surface bindings changed")
    output.write_bytes(table)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for arg in ("disc", "package", "output"):
        cli.add_argument(arg, type=Path)
    args = cli.parse_args()
    generate(args.disc, args.package, args.output)
