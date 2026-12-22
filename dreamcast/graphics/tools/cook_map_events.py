"""Pack the 24 campaign picture records into exact, sector-sized PVR tiles."""
import argparse
from pathlib import Path
import struct
from cook_campaign_narration import SOURCE_SHA256, decode_image, storage_order
from cook_duel_panels import Iso, digest


def cook(path, dest):
    with path.open("rb") as stream:
        disc = Iso(stream)
        data = disc.read(*disc.find("DATA/TEXEVE.MRG"))
    if digest(data) != SOURCE_SHA256:
        raise ValueError("unexpected TEXEVE archive")
    table = ["static const map_tile_t tiles[] = {"]
    offsets = []
    payload = bytearray()
    pos = 0
    for index in range(24):
        offsets.append(len(table)-1)
        size, = struct.unpack_from("<I", data, pos+8)
        row = data[pos:pos+size]
        pos += size
        psm, clut, width, height = struct.unpack_from("<4H", row, 80)
        if row[:4] != b"RH2\0" or (psm, clut) != (19, 2) or width % 128 or height % 64:
            raise ValueError(f"unexpected picture layout {index}")
        image = decode_image(row, width, height)
        for y in range(0, height, 128):
            h = min(height-y, 128)
            order = storage_order(128, h, True)
            for x in range(0, width, 128):
                tile = struct.pack(f"<{len(order)}H", *(image[(y+i//128)*width+x+i%128] for i in order))
                sha = ",".join(map(str, bytes.fromhex(digest(tile))))
                table.append(f"    {{{x},{y},{h},{{.offset={len(payload)},.logical_bytes={len(tile)},"
                             f".stored_bytes={len(tile)},.sha256={{{sha}}}}}}},")
                payload.extend(tile)
    offsets.append(len(table)-1)
    table.extend(["};", "static const unsigned starts[] = {" + ",".join(map(str, offsets)) + "};",
                  f"enum {{ EVENT_BYTES = {len(payload)} }};"])
    (dest / "UI").mkdir(exist_ok=True, parents=True)
    (dest / "UI/MAPEVENT.PVR").write_bytes(payload)
    (dest / "campaign_map_events.inc").write_text("\n".join(table) + "\n")
    return digest(payload)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    print(cook(args.iso, args.out))
