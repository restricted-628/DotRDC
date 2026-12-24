#!/usr/bin/env python3
"""Emit the opt-in P1 reservation; reject fixed packages from the wrong link."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

WINDOW = 20 * 1024


def validate(project):
    slots = project["slots"]
    if len(slots) != 1:
        raise ValueError("the shared overlay route must reserve exactly one slot")
    slot = slots[0]
    base = slot["base"]
    if (WINDOW <= 0 or WINDOW % 32 or
            slot != dict(name="effect_exec", profile="p1", base=base, bytes=WINDOW)
            or type(base) is not int or base & 0xfff
            or not 0x8c010000 <= base <= 0x8cff0000 - WINDOW):
        raise ValueError(f"expected one aligned {WINDOW}-byte effect_exec P1 slot")
    members = project["members"]
    names = {m["name"] for m in members}
    if (len(names) != len(members) or not all(re.fullmatch(r"[cbm]\d{3}", n) for n in names)
            or Counter(n[0] for n in names) != {"b": 683, "c": 78, "m": 1}):
        raise ValueError("expected the complete B/C/M package catalogue")
    for m in members:
        mi = m["identity"]
        extent = m["used_extent_bytes"]
        if type(extent) is not int or not 0 < extent <= WINDOW:
            raise ValueError(f"{m['name']}: loaded extent {extent} outside {WINDOW}-byte window")
        if (mi.get("layout") not in ("PK", "EL") or
                m["slot"] != slot["name"] or mi["abi_profile"] != 1
                or mi["execution_base"] != base or mi["slot_bytes"] != WINDOW
                or not 64 <= mi["package_bytes"] <= 64 * 1024
                or not 0 <= mi["entry_offset"] < WINDOW or mi["entry_offset"] & 1):
            raise ValueError(f"wrong package window: {m['name']}")
    return base


def resident_config(project, base):
    """Recover libOVL declarations from the generated package identities.

    DotRDC's fixed --defsym bindings are checked separately. The SDK's
    generated project.json stores named imports on each member, not the root.
    """
    imports = dict(project.get("imports", {}))
    for member in project["members"]:
        for name, address in member["identity"].get("imports", {}).items():
            if imports.setdefault(name, address) != address:
                raise ValueError(f"conflicting resident import: {name}")
    return dict(slots=[dict(project["slots"][0], base=base)], imports=imports)


def emit(base):
    return (f".dco_effect_exec 0x{base:08x} (NOLOAD) :\n"
            "{\n"
            "    _dotr_shared_exec_start = .;\n"
            f"    . += 0x{WINDOW:x};\n"
            "    _dotr_shared_exec_end = .;\n"
            "}\n")


def check(project, base, args):
    sys.path.insert(0, str(args.sdk / "utils/kos-overlay"))
    from project import resident_check

    resident = args.resident.read_bytes()
    bindings = json.loads(args.bindings.read_bytes())
    if (bindings["window"], bindings["window_bytes"]) != (base, WINDOW):
        raise ValueError("binding receipt refers to a different execution slot")
    if not project["resident_link_checked"] or (
            project["resident_link"]["resident_sha256"] != bindings["resident_sha256"]):
        raise ValueError("package project and fixed-link binding receipt disagree")
    resident_check(resident_config(project, base), resident, 0x8d000000, args.stack_bytes, "_end")
    if subprocess.check_output([args.nm, "-u", args.resident], text=True).strip():
        raise ValueError("resident contains undefined symbols")
    values = {}
    for line in subprocess.check_output([args.nm, "-g", "-P", "--defined-only",
                                         args.resident], text=True).splitlines():
        symbol, kind, address, *_ = line.split()
        values.setdefault(symbol, []).append((kind, int(address, 16)))
    if any(re.fullmatch(r"_dotr_play_[bcm]\d{3}", name) for name in values):
        raise ValueError("resident contains an overlay body")
    for name, address in (("_dotr_shared_exec_start", base), ("_dotr_shared_exec_end", base + WINDOW)):
        if values.get(name) != [("B", address)]:
            raise ValueError("resident lacks the exact shared window boundary: " + name)
    if values.get("_dotr_shared_effect_call", [("", 0)])[0][0] != "T":
        raise ValueError("resident does not use the shared window backend")
    wanted = bindings["symbol_bindings"]
    if not wanted or bindings["retained_roots"] != len(wanted):
        raise ValueError("incomplete binding receipt")
    mismatch = sorted(n for n, b in wanted.items() if values.get(n) != [(b["kind"], b["address"])])
    if mismatch:
        raise ValueError(f"{len(mismatch)} changed resident bindings; relink members: {mismatch[:8]}")
    print(f"{len(wanted)} resident bindings and shared P1 window confirmed; "
          f"resident SHA-256 {hashlib.sha256(resident).hexdigest()}")


def main():
    command = argparse.ArgumentParser(description=__doc__)
    command.add_argument("project", type=Path, help="canonical project.json for all 762 fixed members")
    modes = command.add_subparsers(dest="mode", required=True)
    modes.add_parser("emit", help="print the reservation before the heap in the resident link")
    verify = modes.add_parser("check", help="validate final resident before any overlay disc is authored")
    verify.add_argument("resident", type=Path)
    verify.add_argument("bindings", type=Path, help="same-link bindings.json used by the member linker")
    verify.add_argument("--sdk", type=Path, required=True)
    verify.add_argument("--nm", type=Path, required=True)
    verify.add_argument("--stack-bytes", type=lambda v: int(v, 0), required=True)
    args = command.parse_args()
    try:
        config = json.loads(args.project.read_bytes())
        base = validate(config)
        if args.mode == "emit":
            print(emit(base), end="")
        else:
            check(config, base, args)
    except (KeyError, TypeError, OSError, ValueError, subprocess.SubprocessError) as error:
        command.exit(1, f"shared-window: {error}\n")


if __name__ == "__main__":
    main()
