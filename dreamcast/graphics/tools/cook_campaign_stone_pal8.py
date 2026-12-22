"""Cook the mode-11 opening stone textures into one exact shared PAL8 bank."""
import argparse
from collections import defaultdict
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys
import tempfile

sys.path.append(str(Path(__file__).resolve().parents[2] / "storage" / "tools"))
from pack_data_afs import SECTOR, align, pack

PLAN_SHA = "cc4b303b49a36fb71c81fffb2615cec8e08db1492ce0f36910b2f863f2ff4733"
SOURCE_SHA = "5cbbe429b1ce98e5cc23e4cc457d50612bef6f92df578095547c6b4ab6ea440a"
DISC_NAME = "DATA/CAMSTONE.AFS"
READ_BYTES = 32 * 1024


def digest(data):
    return sha256(data).hexdigest()


def palette_entry(color):
    def channel(bits):
        return (bits << 3) | (bits >> 2)
    return bytes((channel(color & 31), channel(color >> 5 & 31),
                  channel(color >> 10 & 31), 255 if color >> 15 else 0))


def read_sources(plan_file, model_file):
    plan_bytes = plan_file.read_bytes()
    archive = model_file.read_bytes()
    if digest(plan_bytes) != PLAN_SHA or digest(archive) != SOURCE_SHA:
        raise ValueError("unexpected opening group/AFS pairing")
    plan = json.loads(plan_bytes)
    if plan["archive"]["sha256"] != SOURCE_SHA or plan["archive"]["bytes"] != len(archive):
        raise ValueError("opening group archive identity does not match")
    bindings = defaultdict(list)
    for model in plan["models"]:
        for surface in model["surfaces"]:
            bindings[surface["payload"]["ordinal"]].append((model["slot"], surface))
    sources = {}
    for ordinal, refs in sorted(bindings.items()):
        description = refs[0][1]
        layout, extent = description["layout"], description["payload"]
        length, offset = extent["bytes"], extent["offset"]
        if (layout["format"] != "twiddled-argb1555" or
                length != 2 * layout["width"] * layout["height"] or offset % SECTOR):
            raise ValueError(f"unexpected opening texture layout in member {ordinal}")
        payload = archive[offset:offset + length]
        if len(payload) != length or digest(payload) != extent["sha256"]:
            raise ValueError(f"source range differs in member {ordinal}")
        uses = []
        for slot, surface in refs:
            if surface["layout"] != layout or surface["payload"] != extent:
                raise ValueError(f"inconsistent users of member {ordinal}")
            uses.append({"slot": slot, "texture": surface["texture"], "samplers": surface["bindings"]})
        sources[ordinal] = (payload, layout, uses)
    return sources


def cook(plan, model, output):
    sources = read_sources(plan, model)
    colors = sorted({color for data, _, _ in sources.values()
                     for color, in struct.iter_unpack("<H", data)})
    if not colors or len(colors) > 256:
        raise ValueError("opening colors do not fit one palette bank")
    indices = {color: index for index, color in enumerate(colors)}
    palette = b"".join(map(palette_entry, colors)).ljust(1024, b"\0")
    payloads = [palette]
    descriptors = [{"kind": "palette"}]
    for source_ordinal, (data, layout, uses) in sources.items():
        payload = bytes(indices[color] for color, in struct.iter_unpack("<H", data))
        # Verify every resulting color and TEXA-expanded alpha by decoding
        # the emitted palette, including all texels used by bilinear samples.
        replay = bytearray()
        for index in payload:
            b, g, r, a = palette[index * 4:index * 4 + 4]
            replay.extend(struct.pack("<H", (a >> 7) << 15 |
                                      (r >> 3) << 10 | (g >> 3) << 5 | (b >> 3)))
        if replay != data:
            raise ValueError(f"palette round trip failed for member {source_ordinal}")
        payloads.append(payload)
        descriptors.append({
            "kind": "surface", "model_afs_ordinal": source_ordinal,
            "model_afs_payload_sha256": digest(data), "uses": uses,
            "format": "pal8-argb8888", "width": layout["width"], "height": layout["height"],
        })
    destination = output / DISC_NAME
    destination.parent.mkdir(parents=True)
    with tempfile.TemporaryDirectory(prefix="dotr-camstone-") as working:
        rows = []
        for ordinal, (payload, descriptor) in enumerate(zip(payloads, descriptors, strict=True)):
            path = Path(working) / str(ordinal)
            path.write_bytes(payload)
            rows.append((path, {**descriptor, "bytes": len(payload), "sha256": digest(payload)}))
        receipt = pack(destination, rows)
    receipt.update(schema="dotrdc-campaign-stone-pal8-v1", path="/cd/" + DISC_NAME,
                   reader_path=DISC_NAME, source_plan_sha256=PLAN_SHA,
                   source_model_afs_sha256=SOURCE_SHA, shared_palette_entries=len(colors),
                   vram_bytes=sum(map(len, payloads[1:])), scratch_bytes=READ_BYTES)
    for row, payload in zip(receipt["members"], payloads, strict=True):
        row["reads"] = [
            {"offset": row["offset"] + at, "destination_offset": at, "logical_bytes": len(chunk),
             "stored_bytes": align(len(chunk)), "sha256": digest(chunk)}
            for at in range(0, len(payload), READ_BYTES)
            for chunk in [payload[at:at + READ_BYTES]]
        ]
    (output / "ranges.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(f"{receipt['sha256']}  {DISC_NAME} ({receipt['bytes']} disc bytes, "
          f"{receipt['vram_bytes']} VRAM bytes, {len(colors)} palette entries)")
    return receipt


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("read_plan", type=Path)
    parser.add_argument("model_afs", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    cook(args.read_plan, args.model_afs, args.output)
