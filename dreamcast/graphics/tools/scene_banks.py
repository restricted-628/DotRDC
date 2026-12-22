"""Index already-authenticated scene files in place with the SDK bank cooker."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def generate(sdk, bundle, title, dest, disc, campaign_map, effects=None):
    # name, relative path, CPU prefix, pixel format, final surface dimensions.
    plans = [
        ("title", "UI/TITLE.PVR", 2048, "PAL8BPP",
         [(512, 256), (128, 256), (512, 128), (128, 128), (512, 64), (128, 64), (256, 256)]),
        ("stone", "DATA/CAMSTONE.AFS", 4096, "PAL8BPP",
         [(512, 512)] + [(128, 128)] * 4 + [(256, 256), (128, 128), (128, 128), (256, 256)]),
        ("simon", "UI/CAMSELIM.PVR", 0, "ARGB1555", [(256, 256)]),
        ("kaiba", "UI/CAMKAIBA.PVR", 0, "ARGB1555", [(256, 256)]),
        ("windows", "UI/DUELHUD.PVR", 2048, "PAL8BPP", [(256, 256)] * 2),
        ("name", "UI/CAMNAME.PVR", 2048, "PAL4BPP", [(256, 256)]),
        ("tiles", "UI/NAMETILE.PVR", 2048, "PAL8BPP", [(128, 128)]),
    ]
    if campaign_map:
        plans.append(("map_font", "UI/MAPFONT.PVR", 0, "PAL4BPP", [(512, 512)]))
    paths = {"UI/TITLE.PVR": Path(title), "UI/MAPFONT.PVR": dest / "UI/MAPFONT.PVR"}
    if effects is not None:
        groups = [
            ("curse", "UI/DUELCRS.PVR", 2048, "PAL8BPP", [(32, 64)] * 2),
            ("numerals", "UI/DUELNUM.PVR", 2048, "PAL4BPP", [(16, 256)]),
            ("fan", "UI/DUELFAN.PVR", 0, "ARGB1555", [(32, 32)] * 2),
            ("seals", "UI/SEALS.PVR", 0, "ARGB1555", [(128, 128), (128, 64)]),
        ]
        plans.extend(groups)
        paths.update({path: effects / path for _, path, *_ in groups})
    headers = []
    for name, path, prefix, fmt, sizes in plans:
        raw = paths.get(path, bundle / "files" / path).read_bytes()
        if hashlib.sha256(raw).hexdigest() != disc[path]:
            raise ValueError(f"scene bank source changed: {path}")
        lengths = [w*h*{"PAL4BPP": 4, "PAL8BPP": 8, "ARGB1555": 16}[fmt] // 8
                   for w, h in sizes]
        if name == "stone":
            # Keep the original AFS directory + padded palette as one CPU span.
            # Prove every coalesced texture is exactly one physical member.
            offsets = [(2048, 1024)]
            cursor = prefix
            for length in lengths:
                offsets.append((cursor, length))
                cursor += length
            if (struct.unpack_from("<4sI", raw) != (b"AFS\0", len(offsets)) or
                    list(struct.iter_unpack("<II", raw[8:8+8*len(offsets)])) != offsets):
                raise ValueError("unexpected CAMSTONE member layout")
        key = f"catalog_{name}"
        with tempfile.TemporaryDirectory(dir=dest) as tmp:
            stage = Path(tmp)
            rows = []
            if prefix:
                (stage / "prefix").write_bytes(raw[:prefix])
                rows.append(dict(id=1, kind="data", file="prefix"))
            cursor = prefix
            for i, ((width, height), length) in enumerate(zip(sizes, lengths)):
                leaf = f"texture{i}"
                (stage / leaf).write_bytes(raw[cursor:cursor+length])
                rows.append(dict(id=i+2, kind="texture", layout=(width << 16) | height,
                                 file=leaf, requires=[1] if prefix else []))
                cursor += length
            recipe = stage / f"{key}.json"
            recipe.write_text(json.dumps(rows))
            subprocess.run([sys.executable, "-B", sdk / "utils/kos-overlay/bank.py",
                            recipe, stage / "out"], check=True)
            if cursor != len(raw) or (stage / f"out/{key}.bin").read_bytes() != raw:
                raise ValueError(f"scene bank layout mismatch: {path}")
            headers.append((stage / f"out/{key}.h").read_text())
            headers.append(f'const dotr_scene_recipe_t dotr_bank_{name} = '
                           f'{{"/cd/{path}", &{key}, PVR_TXR_SURFACE_{fmt}, '
                           f'{len(sizes)}, {2048 if name == "stone" else 0}}};')
    output = dest / "scene_banks.inc"
    output.write_text("\n".join(headers) + "\n")
    return output
