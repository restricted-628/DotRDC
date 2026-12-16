"""Build the two map effect sheets in one 16 KiB PAL8 transfer."""
import argparse
from pathlib import Path

from cook_campaign_sparks import SOURCE_ARCHIVE, SOURCE_RH2, OFFSET
from monster_inventory import Iso, digest
from rh2_surface import cook_surface


def cook(archive):
    if digest(archive) != SOURCE_ARCHIVE:
        raise ValueError("unexpected TEXEVE archive")
    raw = []
    for start, expected in ((OFFSET - 9600, "2fe967e1bf1df48c631841758bbaa03037c366ccca58ed682b4a0853510bf24b"),
                             (OFFSET, SOURCE_RH2)):
        rh = archive[start:start + 9600]
        if digest(rh) != expected:
            raise ValueError("unexpected map effect texture")
        payload, layout, _ = cook_surface(rh, 128, 64, False)
        if layout["upload_bytes"] != 8192 or layout["palette_bytes"] != 1024:
            raise ValueError("unexpected map effect surface")
        palette = payload[8192:]
        for index in payload[:8192]:
            r, g, b, a = palette[index*4:index*4+4]
            if (r, g, b) != (128, 128, 128):
                raise ValueError("expected neutral modulating texels")
            raw.append(a)
    levels = sorted(set(raw))
    if len(levels) != 108:
        raise ValueError("map palette needs review")
    codes = {a: 144+i for i,a in enumerate(levels)}
    packed = bytes(codes[a] for a in raw)
    if any(levels[c-144] != a for c,a in zip(packed, raw, strict=True)):
        raise ValueError("map alpha remap changed a texel")
    return packed, levels


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("disc", type=Path)
    parser.add_argument("dest", type=Path)
    args = parser.parse_args()
    with args.disc.open("rb") as f:
        iso = Iso(f)
        packed, levels = cook(iso.read(*iso.find("DATA/TEXEVE.MRG")))
    (args.dest / "UI").mkdir(parents=True, exist_ok=True)
    (args.dest / "UI/MAPFX.PVR").write_bytes(packed)
    colors = ",".join(f"0x{a:02x}ffffffu" for a in levels)
    sha = ",".join(f"0x{b:02x}" for b in bytes.fromhex(digest(packed)))
    (args.dest / "campaign_map_fx.inc").write_text(
        f"static const uint32_t map_fx_palette[108]={{{colors}}};\n"
        f"static const dotr_model_extent_t map_fx_range={{0,16384,16384,{{{sha}}}}};\n")
    print(digest(packed))
