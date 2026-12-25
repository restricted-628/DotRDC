"""Build the game's cue admission list from the ACX volumes actually staged."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess

from audio_inputs import FAMILIES, music_catalogue, verify_member


def emit(source, volumes, dest, *, full=False, profiles=None):
    build = dest.resolve() / "acx-index"
    subprocess.run(["make", "-C", source, "host", f"BUILD={build}"], check=True)
    rows, members, digests = [], [], {}
    paths = sorted(volumes.glob("*.ACX"))
    if full:
        expected = {f"F{base:04d}.ACX" for base in FAMILIES}
        actual = {p.name for p in paths}
        if expected != actual:
            raise ValueError(f"BGM: missing {sorted(expected-actual)}, unexpected {sorted(actual-expected)}")
    catalog = music_catalogue(volumes) if full else None
    for path in paths:
        match = re.fullmatch(r"F0([0-9]{3})\.ACX", path.name)
        if not match:
            raise ValueError(f"unexpected BGM volume name: {path.name}")
        lines = subprocess.check_output([build/"host/acx", "list", path], text=True).splitlines()
        if not lines or lines.pop(0).split() != ["id", "offset", "bytes"]:
            raise ValueError(f"unexpected libACX listing for {path.name}")
        base = int(match[1])
        if full and len(lines) != FAMILIES[base]:
            raise ValueError(f"missing or extra BGM variants in {path.name}")
        data = path.read_bytes()
        for i, line in enumerate(lines):
            ordinal, offset, size = map(int, line.split())
            if ordinal != i or size <= 0 or offset <= 0 or offset + size > len(data):
                raise ValueError(f"invalid member {i} in {path.name}")
            members.append(f"    {{{base + 1000*i}, {offset}, {size}, {len(data)}}},")
            if full:
                member = memoryview(data)[offset:offset+size]
                verify_member(catalog, base, i, member)
                if profiles is not None:
                    if len(member) < 20 or member[:2] != b"\x80\x00":
                        raise ValueError(f"missing ADX header in {path.name} member {i}")
                    profiles.add((int.from_bytes(member[8:12], "big"),
                                  int.from_bytes(member[16:18], "big")))
        if not 0 < len(lines) <= 65535:
            raise ValueError(f"invalid cue count in {path.name}")
        rows.append(f"    {{{base}, {len(lines)}}},")
        digests["BGM/" + path.name] = hashlib.sha256(data).hexdigest()
    if not rows:
        raise ValueError("no staged F0nnn.ACX music volumes")
    (dest/"bgm_volumes.generated.h").write_text("\n".join([
        "#ifdef DOTR_BGM_MEMBER_INDEX", *members, "#else", *rows, "#endif", ""]))
    return digests


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("acx_source", "volumes", "build_dir"):
        p.add_argument(name, type=Path)
    args = p.parse_args()
    emit(args.acx_source, args.volumes, args.build_dir)
