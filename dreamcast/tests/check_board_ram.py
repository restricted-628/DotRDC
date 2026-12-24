"""Retained SH-4 board allocations from DOTR_ACTOR_RAM=1 check_actor_work.sh."""
from pathlib import Path
import sys


def rounded(n):
    return (n + 31) & ~31


def read_plans(path):
    plans = []
    for line in path.read_text().splitlines():
        fields = line.split()
        if not fields or fields[0] not in ("body", "geometry", "tier", "motion"):
            continue
        kind = fields[0]
        physical, *values = map(int, fields[1:])
        if kind == "body":
            plan = dict(id=physical, body=values[0], motion={})
            plans.append(plan)
        elif kind == "motion":
            clip, raw, used = values
            assert used <= raw and clip not in plan["motion"]
            plan["motion"][clip] = rounded(used)
        else:
            strips, corners, varying = values
            assert kind not in plan
            # SH-4 header, strip descriptors, UV, source index and optional RGB.
            plan[kind] = rounded(24 + 8*strips + (10 + 4*varying)*corners)
        assert physical == plan["id"]
    assert len(plans) == 685 and {p["id"] for p in plans} == set(range(683))
    assert sum(len(p["motion"]) for p in plans) == 3482
    return plans


def costs(plan):
    base = plan["body"] + plan["geometry"] + plan.get("tier", 0)
    clips = sorted(plan["motion"].values(), reverse=True)
    return [base + n for n in (plan["motion"].get(0, 0), sum(clips[:1]), sum(clips[:2]), sum(clips))]


def report(plans):
    # full_board.c replaces slot-32 Exodia with the next most expensive texture.
    texture = [676,182,679,677,168,90,184,202,629,644,47,52]
    for i, name in enumerate(("idle", "one", "two", "all")):
        by_id = {}
        for p in plans:
            if p["id"] != 671:
                k = p["id"]
                by_id[k] = max(by_id.get(k, 0), costs(p)[i])
        largest = sorted(by_id, key=by_id.get, reverse=True)[:12]
        for label, group in (("texture", texture), ("distinct", largest)):
            actors = sum(by_id[k] for k in group)
            # Previous non-actor estimate, plus duel gallery metadata growth.
            mib = (8940116 + 192 + actors) / 1048576
            print(label, name, actors, f"{mib:.2f}-{mib+1:.2f}", group)
    for key in ("geometry", "tier", "body"):
        print(key, sum(max(p.get(key, 0) for p in plans if p["id"] == k) for k in texture))


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("enable assertions")
    report(read_plans(Path(sys.argv[1])))
