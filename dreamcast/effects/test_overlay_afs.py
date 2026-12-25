#!/usr/bin/env python3
"""Check the full and sparse archive layouts with the SDK's independent reader."""
import argparse
import csv
import importlib
import json
from pathlib import Path
import subprocess
import sys

from overlay_afs import INVENTORY, build, digest, inventory


def run(*args):
    return subprocess.check_output(list(map(str, args)), text=True)


def rejected(action):
    try:
        action()
    except ValueError:
        return
    raise AssertionError("invalid input was admitted")


def check_archives(afs, root, receipt, expected):
    assert {a["path"] for a in receipt["archives"]} == {
        "/cd/DATA/BMODULE.AFS", "/cd/DATA/CMODULE.AFS", "/cd/DATA/MMODULE.AFS",
    }
    seen = set()
    for group in receipt["archives"]:
        path = root / group["path"].removeprefix("/cd/")
        archive = path.read_bytes()
        assert digest(archive) == group["sha256"]
        assert len(archive) == group["bytes"]
        rows = list(csv.DictReader(run(afs, "list", path).splitlines(), delimiter="\t"))
        assert len(rows) == group["ordinals"]
        entries = {m["ordinal"]: m for m in group["members"]}
        for index, row in enumerate(rows):
            assert int(row["id"]) == index
            if index not in entries:
                assert (int(row["offset"]), int(row["bytes"]), row["name"]) == (0, 0, "")
                continue
            m = entries[index]
            assert m["name"] not in seen and expected[m["name"]] == (group["group"], index)
            seen.add(m["name"])
            assert (int(row["offset"]), int(row["bytes"]), row["name"]) == (
                m["offset"], m["bytes"], m["package"]
            )
            assert m["offset"] % 2048 == 0
            member = archive[m["offset"]:m["offset"] + m["bytes"]]
            assert member[:4] == b"DCo@" and digest(member) == m["sha256"]
    assert seen == set(expected)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--cross", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    root = args.output.resolve()
    root.mkdir()
    sdk = args.sdk.resolve()
    tools = sdk / "utils/kos-overlay"
    afs_dir = sdk / "addons/libkosdec/libAFS"
    sys.path.insert(0, str(tools))
    dco = importlib.import_module("dco_pack")
    sdk_project = importlib.import_module("project")
    base, size = 0x8c100000, 8192
    run(args.cross + "gcc", "-ml", "-m4-single", "-Wa,--isa=sh4",
        "-O2", "-ffreestanding", "-fno-pic", "-fno-common", "-fno-unwind-tables",
        "-fno-asynchronous-unwind-tables", "-c", tools / "fixture.c", "-o", root / "fixture.o")
    run(args.cross + "ld", "-m", "shlelf", "--fatal-warnings", f"--defsym=SLOT_BASE={base}",
        "-T", tools / "fixture.ld", "-o", root / "fixture.elf", root / "fixture.o")
    run("cc", "-std=gnu17", "-Wall", "-Wextra", "-Werror", "-I" + str(afs_dir / "include"),
        afs_dir / "src/afs.c", afs_dir / "src/cli.c", "-o", root / "afs")
    all_members = inventory(INVENTORY.read_bytes())
    assert all_members["b001"] == (1, 35) and all_members["c400"] == (0, 400)
    assert all_members["c401"] == (0, 401) and all_members["m000"] == (2, 0)

    def package_project(name, selected, *, compact=False):
        path = root / name
        path.mkdir()
        config = sdk_project.project(dict(
            slots=[dict(name="control", profile="p1", base=base, bytes=size)],
            members=[dict(name=n, slot="control", elf="fixture.elf") for n in selected],
        ))
        for leaf, data in sdk_project.packages(config, root, compact=compact).items():
            (path / leaf).write_bytes(data)
        return path / "project.json"

    pair = {name: all_members[name] for name in ("c400", "c401")}
    project = package_project("pair", pair)
    rejected(lambda: build(project, root / "needs-full", False, dco.verify))
    assert not (root / "needs-full").exists()
    partial = build(project, root / "partial", True, dco.verify)
    assert partial["complete"] is False and len(partial["missing_members"]) == 760
    check_archives(root / "afs", root / "partial", partial, pair)
    # Both members still match their ELF and digest, but reordering the
    # catalogue would now make each compiled ID select the wrong member.
    swapped = json.loads(project.read_bytes())
    swapped["members"].reverse()
    wrong = project.with_name("swapped.json")
    wrong.write_text(json.dumps(swapped))
    rejected(lambda: build(wrong, root / "wrong-id", True, dco.verify))
    target = project.with_name("member_c400.dco")
    original = target.read_bytes()
    target.write_bytes(original[:-1] + bytes([original[-1] ^ 1]))
    rejected(lambda: build(project, root / "corrupt", True, dco.verify))
    assert not (root / "corrupt").exists()
    target.write_bytes(original)
    full_project = package_project("disposition-control", all_members)
    full = build(full_project, root / "full", False, dco.verify)
    assert full["complete"] is True and not full["missing_members"]
    check_archives(root / "afs", root / "full", full, all_members)
    compact = package_project("compact", pair, compact=True)
    fixed = root / "fixed"
    fixed.mkdir()
    fixture = (root / "fixture.elf").read_bytes()
    for name in pair:
        (fixed / f"{name}.elf").write_bytes(fixture)
    rejected(lambda: build(compact, root / "no-original", True, dco.verify))
    short = build(compact, root / "short", True, dco.verify, fixed_elfs=fixed)
    check_archives(root / "afs", root / "short", short, pair)
    # Even a non-loaded change must break the original ELF identity.
    (fixed / "c401.elf").write_bytes(fixture + bytes(1))
    rejected(lambda: build(compact, root / "wrong-elf", True, dco.verify, fixed_elfs=fixed))
    assert not (root / "wrong-elf").exists()
    (fixed / "c401.elf").write_bytes(fixture)
    body = compact.with_name("member_c400.dco")
    raw = body.read_bytes()
    body.write_bytes(raw[:-1] + bytes([raw[-1] ^ 1]))
    rejected(lambda: build(compact, root / "bad-compact", True, dco.verify, fixed_elfs=fixed))
    run(args.cross + "gcc", "-ml", "-m4-single", "-std=c11", "-Wall", "-Wextra", "-Werror",
        "-D_arch_dreamcast", "-I" + str(sdk / "include"),
        "-I" + str(sdk / "kernel/arch/dreamcast/include"),
        "-I" + str(sdk / "addons/include"), "-I" + str(full_project.parent),
        "-c", root / "full/dotr_overlay_afs.generated.c", "-o", root / "catalog.o")
    print(json.dumps(dict(fixture="SDK SH-4 control, not game members",
                          verified_full=762, verified_partial=2, verified_compact=2,
                          rejected=["incomplete", "wrong member ID", "bad digest", "no original",
                                    "wrong ELF", "bad compact"])))


if __name__ == "__main__":
    main()
