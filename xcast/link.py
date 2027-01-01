"""Probe, bind and verify the fixed overlay window before publishing Game.elf."""
from check_native import audit, check_elf
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

PY = [sys.executable, "-Bu"]
SDK = Path(os.environ["KOS_BASE"]).resolve()
CC = os.environ.get("WORKSPACE_REAL_CC", os.environ["KOS_CC"])


def read(path):
    return json.loads(path.read_bytes())


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def link(build, members, seed):
    report = read(build/"report.json")
    require(report["totals"] == {"object": 108} and report["shared_media_executor"]
            and report["native_scene"]["board_lod_members"] == 626, "incomplete game profile")
    sources = {str(p) for p in Path("src").rglob("*.c") if p.parts[1] != "mod"}
    require(sources == {r["source"] for r in report["units"]}, "resident source set differs")
    for unit in report["units"]:
        check_elf(build/Path(unit["source"]).with_suffix(".o"), 1)
        require(digest(Path(unit["source"])) == unit["source_sha256"], unit["source"])
    rows = members/"members.json"
    records = read(rows)
    for member in records:
        name = member["member"]
        check_elf(members/"audited"/(name+".o"), 1)
        require(digest(Path("src/mod")/(name+".c")) == member["source_sha256"]
                and digest(members/"audited"/(name+".o")) == member["object_sha256"],
                "stale overlay object " + name)
    work = Path(tempfile.mkdtemp(prefix="binding-", dir=build))

    def resident(label, package, *extra):
        print("Resident link", label, flush=True)
        log = work/(label+".log")
        with log.open("w") as f:
            result = subprocess.run([*PY, "dreamcast/startup_link.py", build,
                    "--cc", CC, "--entry", "main", "--flycast-restart",
                    "--kos-cc", SDK/"utils/build_wrappers/kos-cc", "--overlay-sdk", SDK,
                    "--shared-imports", rows, "--shared-overlay", package, *extra],
                    stdout=f)
        lines = log.read_text().splitlines()
        if result.returncode:
            print(*lines[-10:], sep="\n")
            if lines and Path(lines[0]).is_dir():
                detail = Path(lines[0])/"game-link.log"
                if detail.exists():
                    print(*detail.read_text().splitlines()[-18:], sep="\n")
            result.check_returncode()
        return Path(lines[0])

    probe = resident("probe", seed)
    overlays = work/"overlays"
    subprocess.run([*PY, "dreamcast/effects/link_shared_members.py", probe, rows,
                    members/"audited", overlays, "--sdk", SDK, "--jobs", "3"], check=True)
    bindings = probe/"bindings.json"
    final = resident("final", overlays, "--shared-bindings", bindings)
    elf = final/"game.elf"
    receipt = read(final/"shared-overlay-link.json")
    ledger = read(overlays/"afs/overlays-afs.json")
    project = overlays/"package/project.json"
    require(receipt["matched_packages"] and receipt["symbol_bindings"] == read(bindings)["symbol_bindings"]
            and receipt["resident_sha256"] == digest(elf)
            and receipt["build_report_sha256"] == digest(build/"report.json")
            and receipt["project_sha256"] == ledger["project_sha256"] == digest(project),
            "resident and fixed overlay bindings disagree")
    require(not subprocess.check_output(["sh-elf-nm", "-u", elf]).strip(), "unresolved resident imports")
    packages = read(project)["members"]
    require(len(packages) == 762 and ledger["complete"] and not ledger["missing_members"]
            and sum(len(a["members"]) for a in ledger["archives"]) == 762, "incomplete overlay set")
    minimum = min(packages, key=lambda m: m["tail_headroom_bytes"])
    print(f'762 overlays, {len(receipt["symbol_bindings"])} bindings, '
          f'{receipt["window_bytes"]} byte window, tightest {minimum["name"]} '
          f'with {minimum["tail_headroom_bytes"]} bytes free')
    native = audit(final, overlays, records)
    return dict(imports=str(rows), native=native, resident=str(final), overlays=str(overlays), elf=digest(elf), build=str(build))
