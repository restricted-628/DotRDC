"""Build the game's cue admission list from the ACX volumes actually staged."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess


def emit(source, volumes, dest):
    build = dest.resolve() / "acx-index"
    subprocess.run(["make", "-C", source, "host", f"BUILD={build}"], check=True)
    rows, digests = [], {}
    for path in sorted(volumes.glob("*.ACX")):
        match = re.fullmatch(r"F0([0-9]{3})\.ACX", path.name)
        if not match:
            raise ValueError(f"unexpected BGM volume name: {path.name}")
        lines = subprocess.check_output([build/"host/acx", "list", path], text=True).splitlines()
        if not lines or lines.pop(0).split() != ["id", "offset", "bytes"]:
            raise ValueError(f"unexpected libACX listing for {path.name}")
        for i, line in enumerate(lines):
            ordinal, offset, size = map(int, line.split())
            if ordinal != i or size <= 0 or offset <= 0:
                raise ValueError(f"invalid member {i} in {path.name}")
        if not 0 < len(lines) <= 65535:
            raise ValueError(f"invalid cue count in {path.name}")
        rows.append(f"    {{{int(match[1])}, {len(lines)}}},")
        digests["BGM/" + path.name] = hashlib.sha256(path.read_bytes()).hexdigest()
    if not rows:
        raise ValueError("no staged F0nnn.ACX music volumes")
    (dest/"bgm_volumes.generated.h").write_text("\n".join(rows) + "\n")
    return digests


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("acx_source", "volumes", "build_dir"):
        p.add_argument(name, type=Path)
    args = p.parse_args()
    emit(args.acx_source, args.volumes, args.build_dir)
