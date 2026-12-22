"""Join SH-4 field and actor check.logs. This is not a camera or a retail peak."""
import argparse
import csv
from itertools import combinations_with_replacement
from pathlib import Path
import re
import sys


def read_fields(path):
    log = path.read_text()
    if "in field_result" not in log or " errors=0 first=0 stage=10 rc=0 draws=84 " not in log:
        raise ValueError("incomplete battle field run")
    rows = re.findall(r"^stage (\d+): draws=(\d+) opaque=(\d+) cutout=(\d+) ordered=(\d+) textures=(\d+)$",
                      log, re.M)
    fields = [tuple(map(int, row)) for row in rows]
    if [row[0] for row in fields] != list(range(10)):
        raise ValueError("expected ten ordered stage captures")
    return fields


def read_actors(path):
    log = path.read_text()
    if "in mesh_result" not in log or " errors=0 line=0" not in log:
        raise ValueError("incomplete mesh run")
    words = [int(word) for line in log.splitlines() if "<results" in line
             for word in line.split(":", 1)[1].split()]
    if not words or len(words) % 5:
        raise ValueError("expected physical ID, strip count and three packet sizes")
    rows = [tuple(words[i:i+5]) for i in range(0, len(words), 5)]
    if len({row[0] for row in rows}) != len(rows):
        raise ValueError("duplicate physical actor")
    return rows


def combine(fields, actors, ordered_kib):
    # practice_entry.c reserves UI separately. A positive balance does not
    # prove fit in each list, reflection scratch or a particular TA layout.
    capacity = (768 + 32 + 112 + ordered_kib) * 1024
    for stage, draws, opaque, punch, ordered, textures in fields:
        for a, b in combinations_with_replacement(actors, 2):
            op = opaque + a[2] + b[2]
            pt = punch + a[3] + b[3]
            alpha = a[4] + b[4]
            if not draws or not textures or (op | pt | alpha | ordered) & 31:
                raise ValueError("bad stage or unaligned packet size")
            yield (stage, draws, textures, a[0], b[0], op, pt, ordered, alpha,
                   capacity - op - pt - ordered - alpha)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fields", type=Path)
    parser.add_argument("actors", type=Path)
    parser.add_argument("--ordered-kib", type=int, choices=(64, 80), required=True)
    args = parser.parse_args()
    rows = list(combine(read_fields(args.fields), read_actors(args.actors), args.ordered_kib))
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow(("stage", "placements", "field_texture_bytes", "actor_a", "actor_b",
                     "opaque", "cutout", "stage_ordered", "actor_alpha", "geometry_balance"))
    writer.writerows(rows)
