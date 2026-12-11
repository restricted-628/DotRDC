"""Root the selected Practice and opening bodies against an audited catalogue."""

import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess

import practice_profile as profile


ROOT = Path(__file__).resolve().parents[2]
OPENING_FLAGS = {
    card: [f"-DDOTR_{card.upper()}_NATIVE_DRAW", f"-DDOTR_{card.upper()}_FTRV"]
    for card in ("c400", "c401")
}


def imports(nm, obj):
    result = subprocess.check_output([nm, "-u", obj], text=True).splitlines()
    names = sorted(line.split()[-1] for line in result)
    if names != sorted(set(names)) or not all(re.fullmatch(r"_[a-zA-Z0-9_]+", n) for n in names):
        raise ValueError(f"invalid import list: {obj.name}")
    return names


def build(args):
    build_dir = args.build.resolve(strict=True)
    report = json.loads((build_dir / "report.json").read_bytes())
    if (report.get("native_scene") or {}).get("practice_effects") != profile.NAME:
        raise ValueError("compile the selected Practice effect profile first")
    if not report.get("shared_overlay_window"):
        raise ValueError("Practice effects need the full shared overlay window")
    if args.compare_c400_direct_xy and not report["native_scene"].get("campaign_opening"):
        raise ValueError("C400 direct XY comparison requires the selected campaign opening")
    cc = shutil.which(args.cc)
    if not cc or not cc.endswith("gcc"):
        raise ValueError("use the selected SH-4 GCC")
    if subprocess.check_output([cc, "--version"], text=True).splitlines()[0] != report["compiler"]:
        raise ValueError("member compiler differs from resident compiler")
    prefix = cc.removesuffix("gcc")
    audit = args.audit.resolve(strict=True)
    if profile.digest(audit) != args.audit_sha256:
        raise ValueError("baseline overlay audit changed")
    rows = json.loads(audit.read_bytes())
    expected = {row["member"]: row["entry"] for row in rows}
    if (len(rows) != 762 or len(expected) != len(rows) or
            not all(re.fullmatch(r"[bcm][0-9]{3}", card) and entry == "dotr_play_" + card
                    for card, entry in expected.items())):
        raise ValueError("baseline must cover all 762 audited member entries")

    out = args.output.resolve()
    objects = out / "audited"
    objects.mkdir(parents=True)
    selected_flags = OPENING_FLAGS | {card: profile.member_flags(card) for card in profile.MEMBER_FLAGS}
    if args.compare_c400_direct_xy:
        selected_flags["c400"] = [*selected_flags["c400"], "-DDOTR_C400_DIRECT_XY"]
    results = []
    for row in rows:
        card, entry = row["member"], row["entry"]
        source = ROOT / "src/mod" / f"{card}.c"
        profile.validate_projection_workspace(card, source.read_text())
        source_sha256 = profile.digest(source)
        if source_sha256 != row["source_sha256"]:
            raise ValueError(f"member source changed since the baseline audit: {card}")
        target = objects / f"{card}.o"
        # A source hash alone does not capture the module header that used
        # to bind the two projectors to the resident's EE model arena.
        refresh_work = "_dotr_effect_scratchpad" in row["imports"]
        if refresh_work:
            prior = (args.objects / target.name).resolve(strict=True)
            if profile.digest(prior) != row["rooted_sha256"] or imports(prefix + "nm", prior) != sorted(row["imports"]):
                raise ValueError(f"stale workspace audit does not match its object: {card}")
        if card in selected_flags or refresh_work:
            wrapper = build_dir / "entries" / f"{card}.c"
            raw = out / f"{card}.unrooted.o"
            flags = [*report["flags"], "-DDOTR_DREAMCAST_GAME", "-DDOTR_DREAMCAST_MODULE",
                     "-ffp-contract=off", "-I" + str(build_dir), *selected_flags.get(card, ())]
            subprocess.run([cc, *flags, "-c", wrapper, "-o", raw], cwd=ROOT, check=True)
            subprocess.run([prefix + "ld", "-EL", "-r", "--gc-sections", "-u", "_" + entry,
                            raw, "-o", target], check=True)
            sections = subprocess.check_output([prefix + "objdump", "-h", target], text=True)
            if ".dotr.pending" in sections:
                raise ValueError(f"selected member retains deferred game code: {card}")
            names = imports(prefix + "nm", target)
            if card not in selected_flags:
                expected = sorted("_dotr_overlay_projection_work" if name == "_dotr_effect_scratchpad" else name
                                  for name in row["imports"])
                if names != expected:
                    raise ValueError(f"unexpected import change on projection workspace rebuild: {card}")
            markers = [] if card in selected_flags else row["pending_code"]
        else:
            baseline = (args.objects / target.name).resolve(strict=True)
            if profile.digest(baseline) != row["rooted_sha256"]:
                raise ValueError(f"baseline overlay object changed: {card}")
            target.symlink_to(baseline)
            names = row["imports"]
            markers = row["pending_code"]
        results.append(dict(member=card, entry=entry, source_sha256=source_sha256,
                            object_sha256=profile.digest(target),
                            unreviewed_metadata=markers,
                            imports=[dict(name=symbol) for symbol in names]))
    profile.validate_imports(results)
    (out / "members.json").write_text(json.dumps(results, indent=2) + "\n")
    print(f"{len(results)} rooted Practice build members ({len(selected_flags)} selected variants)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("audit", type=Path, help="current source and rooted-object audit")
    parser.add_argument("objects", type=Path, help="baseline rooted object directory")
    parser.add_argument("output", type=Path)
    parser.add_argument("--audit-sha256", required=True)
    parser.add_argument("--cc", default="sh-elf-gcc")
    parser.add_argument("--compare-c400-direct-xy", action="store_true",
                        help="root the opening C400 direct-XY comparison member")
    build(parser.parse_args())
