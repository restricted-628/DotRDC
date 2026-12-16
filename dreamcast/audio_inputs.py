"""Check native audio inputs before they enter the resident's disc manifest."""
import hashlib
import json
import struct

# NTSC-U PCMLIST: base family + 1000 * ACX member. 0x23a7 is silence.
FAMILIES = {base: 4 if base in (8, 9, 10, 11, 12, 40, 44) else 1
            for base in range(2, 45) if base not in (6, 39)}
BANKS = {"SYSTEM0", "CARD00", *(f"M{i:03}" for i in range(683))}


def catalogue(directory, key, expected):
    path = directory / "manifest.json"
    rows = json.loads(path.read_bytes())
    index = {row[key]: row for row in rows}
    if len(index) != len(rows) or index.keys() != expected:
        raise ValueError(f"incomplete or duplicate audio IDs in {path}")
    return index


def music_catalogue(directory):
    return catalogue(directory, "id", {base + 1000 * i
                                      for base, count in FAMILIES.items()
                                      for i in range(count)})


def verify_member(catalog, base, ordinal, payload):
    cue = base + 1000 * ordinal
    row = catalog[cue]
    if (row["base"] != base or row["member"] != ordinal or
            row["adx_sha256"] != hashlib.sha256(payload).hexdigest()):
        raise ValueError(f"wrong ADX payload for BGM cue {cue}")


def sound_banks(directory, *, partial=False):
    paths = {p.stem: p for p in directory.glob("*.SFB")}
    required = {"SYSTEM0", "CARD00"} if partial else BANKS
    missing, extra = required - paths.keys(), paths.keys() - BANKS
    if missing or extra:
        raise ValueError(f"{directory}: missing {len(missing)} sound banks "
                         f"{sorted(missing)[:5]}, unexpected {sorted(extra)[:5]}")
    manifest = None if partial else catalogue(directory, "bank", BANKS)
    digests = {}
    count = 0
    for bank, path in sorted(paths.items()):
        data = path.read_bytes()
        if len(data) < 32 or len(data) % 32:
            raise ValueError(f"truncated sound bank {path}")
        magic, size, cues, samples = struct.unpack_from("<4sIII", data)
        if magic != b"SFB2" or size % 2048:
            if not partial or magic != b"SFB1":
                raise ValueError(f"expected sector-ready SFB2 bank: {path}")
        if size != len(data) or not 0 < samples <= cues <= 255:
            raise ValueError(f"invalid sound bank: {path}")
        digest = hashlib.sha256(data).hexdigest()
        if manifest is not None and (size, digest) != (manifest[bank]["bytes"], manifest[bank]["sha256"]):
            raise ValueError(f"sound bank differs from cooker manifest: {path}")
        digests["SFX/" + path.name] = digest
        count += cues
    if not partial and count != 8106:
        raise ValueError(f"expected 8106 NTSC-U sound cues, found {count}")
    return digests
