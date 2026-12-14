"""Source sign-off for overlay drawing, independent of builds or test runs."""
import argparse
from collections import Counter
from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[2]
# This is a reviewed list, not "found a native flag/import". Add a member
# only after checking alternate draws, indirect draws and source selection.
COMPLETE = frozenset("""
b096 m000
c400 c401 c500 c501 c502 c503 c509 c513 c514 c518 c523 c531 c532 c533 c538 c540 c545 c547 c557 c601 c603 c604 c605 c606 c607 c608 c611 c612 c613 c615
""".split())
NO_DRAW = {"b737": "returns 8", "c000": "returns 8", "c572": "camera movement"}
INDIRECT = set()  # Known outstanding indirect-only submissions.


def inventory():
    members = sorted(p.stem for p in (ROOT/"src/mod").glob("*.c")
                     if re.fullmatch(r"[bcm][0-9]{3}", p.stem))
    if Counter(k[0] for k in members) != {"b":683, "c":78, "m":1}:
        raise ValueError("overlay catalog changed; review denominator")
    if ((COMPLETE & NO_DRAW.keys()) or (INDIRECT & (COMPLETE | NO_DRAW.keys())) or
            (COMPLETE | NO_DRAW.keys() | INDIRECT) - set(members)):
        raise ValueError("invalid renderer source disposition")
    return {m: ("complete" if m in COMPLETE else "no-draw" if m in NO_DRAW
                else "open-indirect" if m in INDIRECT else "open") for m in members}


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--members", action="store_true", help="list every member, including partial ports")
    args = p.parse_args()
    rows = inventory()
    if args.members:
        for member, state in rows.items():
            print(member, state)
    for group in ("b","c","m",""):
        counts = Counter(state for m,state in rows.items() if m.startswith(group))
        total = sum(counts.values())
        needed = total-counts["no-draw"]
        done = counts["complete"]
        print(f"{group.upper() or 'ALL'}: {done}/{needed} draw conversions complete "
              f"({100*done/needed:.2f}%); {needed-done} open; {counts['no-draw']} no-draw")
