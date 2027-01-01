"""Decode every staged ADX and verify cue trims, loop points and movie durations."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path("dreamcast").resolve()))
from prepare_movies import NAMES, inspect


def require(value, name):
    if not value:
        raise ValueError(f"ADX validation failed for {name}")


def extract(path, dest):
    data = path.read_bytes()
    pos = 0
    with dest.open("wb") as out:
        while data[pos:pos+3] == b"\0\0\1":
            k = data[pos+3]
            if k == 0xb9:
                return
            if k == 0xba:
                pos += 12
                continue
            end = pos+6+int.from_bytes(data[pos+4:pos+6], "big")
            if k == 0xc0:
                skip = {0: 1, 2: 5, 3: 10}[data[pos+6] >> 4]
                out.write(data[pos+6+skip:end])
            pos = end
    raise ValueError(path)


def check(args, tmp):
    settings = json.loads(Path("xcast/local.json").read_text())
    catalog = {str(r["id"]): r for r in json.loads((Path(settings["audio"])/"BGM/manifest.json").read_text())}
    product = json.loads(Path(f"build/{args.scheme}/dotrdc.json").read_text())
    header = (Path(product["build"])/"bgm_volumes.generated.h").read_text()
    expected = {}
    trimmed = loops = 0
    for cue, offset, length, size in re.findall(r"\{(\d+), (\d+), (\d+), (\d+)\}", header):
        row = catalog.pop(cue)
        src = Path("Disc/BGM") / f"F{row['base']:04d}.ACX"
        require(src.stat().st_size == int(size), src)
        with src.open("rb") as f:
            f.seek(int(offset))
            data = f.read(int(length))
        require(hashlib.sha256(data).hexdigest() == row["adx_sha256"], cue)
        (tmp/(cue+".adx")).write_bytes(data)
        prefix = row["prefix"]
        start, end = row["loop"]
        loop = (start+prefix, end+prefix) if end else None
        trimmed += bool(prefix)
        loops += bool(end)
        expected[cue] = 24000, row["frames"]+prefix, loop
    require(not catalog and len(expected) == 62, "cue count")
    for name, n in NAMES.items():
        src = Path("Disc/MOVIE")/(name+".SFD")
        inspect(src, n)
        extract(src, tmp/(name+".adx"))
        expected[name] = 32000, n*32000//30, None
    result = subprocess.check_output([args.adxcheck, *sorted(tmp.glob("*.adx"))], text=True)
    for line in result.splitlines():
        r = json.loads(line)
        name = Path(r["path_bytes"]).stem
        hz, frames, loop = expected.pop(name)
        info = r["validated_header"]
        actual = info.get("loop")
        if actual:
            actual = actual["start_frame"], actual["end_frame"]
        require(r["compatible"] and info["sample_rate"] == hz and info["channels"] == 2
                and r["decoded_frames"] == frames and actual == loop, name)
    require(not expected, "missing decoder results")
    print(f"62 cues including {loops} loops and {trimmed} startup trims, 3 movie audio tracks passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("adxcheck", type=Path)
    parser.add_argument("scheme", choices=["Debug", "Release"])
    with tempfile.TemporaryDirectory() as directory:
        check(parser.parse_args(), Path(directory))
