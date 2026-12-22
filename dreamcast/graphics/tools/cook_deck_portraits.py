"""Cook the private Deck Edit leader index and paired direct-VRAM extents."""
import argparse
from pathlib import Path
import struct

from cook_duel_panels import Iso, PICMINI_SHA256, digest, encode_pairs


def cook(path):
    with path.open("rb") as stream:
        disc = Iso(stream)
        data = disc.read(*disc.find("DATA/PICMINI.MRG"))
    if len(data) != 699 * 4096 or digest(data) != PICMINI_SHA256:
        raise ValueError("unexpected NTSC-U PICMINI archive")
    # The source rectangle samples 40x32; clamp the last column of 683
    # rather than sampling the start of the next row.
    special = {52: (40, 33), 683: (39, 32), 687: (40, 34), 688: (40, 33)}
    def read(row):
        size = special.get(row, (40, 32))
        record = data[row*4096:(row+1)*4096]
        if (record[:4] != b"RH2\0" or struct.unpack_from("<I", record, 32)[0] != 800 or
                struct.unpack_from("<4H", record, 80) != (19, 2, *size) or
                struct.unpack_from("<2I", record, 848) != size):
            raise ValueError(f"unexpected Deck leader dimensions at row {row}")
        return record, size[0]

    payload = bytearray()
    hashes = []
    for first in range(0, 699, 2):
        pair = encode_pairs(read(row) for row in range(first, min(first+2, 699)))
        payload.extend(pair)
        hashes.append(bytes.fromhex(digest(pair)))
    return payload, hashes


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    payload, hashes = cook(args.iso)
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / "DECKFACE.PVR").write_bytes(payload)
    (args.out.parent / "deck_faces.inc").write_text(
        "".join("{" + ",".join(map(str, h)) + "},\n" for h in hashes))
    # Each twiddled 128x32 pair is two consecutive 64x32 faces. The
    # unused second half of the last pair is not an addressable row.
    rows = (bytes.fromhex(digest(payload[i*4096:(i+1)*4096])) for i in range(699))
    (args.out.parent / "duel_portrait_rows.inc").write_text(
        "".join("{" + ",".join(map(str, h)) + "},\n" for h in rows))
    print(f"DECKFACE.PVR {len(hashes)} pairs {len(payload)} bytes {digest(payload)}")


if __name__ == "__main__":
    main()
