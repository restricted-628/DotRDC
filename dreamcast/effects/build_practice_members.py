"""Root the selected Practice and opening bodies against an audited catalogue."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import shutil
import subprocess

if __package__:
    from . import practice_profile as profile
else:
    import practice_profile as profile


ROOT = Path(__file__).resolve().parents[2]
OPENING_FLAGS = {
    card: [f"-DDOTR_{card.upper()}_NATIVE_DRAW", f"-DDOTR_{card.upper()}_FTRV", "-Os"]
    for card in ("c400", "c401")
}


# GCC 16.2 duplicates part of a function in these fixed members at -Os.
# Keep the helper intact only where the linked extent shrinks. Applying this
# to every member also enlarges B131, B238, B351 and C015.
COMPACT_HELPERS = frozenset({
    "b117", "b355", "b378", "b498", "b499", "b774",
    "c020", "c022", "c034", "c059", "c500",
})


def selected_member_flags(campaign_map_models, compare_c400_direct_xy=False):
    flags = OPENING_FLAGS | {card: profile.member_flags(card) for card in profile.MEMBER_FLAGS}
    if campaign_map_models:
        flags.update({m: [f"-DDOTR_{m.upper()}_NATIVE", "-Os"] for m in profile.MAP_EFFECTS})
    if compare_c400_direct_xy:
        flags["c400"] = [*flags["c400"], "-DDOTR_C400_DIRECT_XY"]
    for card in COMPACT_HELPERS & flags.keys():
        flags[card] = [*flags[card], "-fno-partial-inlining"]
    return flags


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
    selected_flags = selected_member_flags(report["native_scene"].get("campaign_map_models"),
                                           args.compare_c400_direct_xy)
    if args.from_source:
        if args.audit or args.objects or args.audit_sha256:
            raise ValueError("a fresh build cannot reuse an archived overlay audit or objects")
        inventory = json.loads((build_dir / "entries/inventory.json").read_bytes())
        if inventory["pending"] or set(inventory["generated"]) != set(selected_flags):
            raise ValueError("a fresh build requires all native member profiles and generated entries")
        rows = [dict(member=m, entry="dotr_play_" + m) for m in inventory["generated"]]
    else:
        if not (args.audit and args.objects and args.audit_sha256):
            raise ValueError("provide a pinned baseline or request --from-source")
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
    def compile_member(row):
        card, entry = row["member"], row["entry"]
        source = ROOT / "src/mod" / f"{card}.c"
        profile.validate_projection_workspace(card, source.read_text())
        source_sha256 = profile.digest(source)
        if not args.from_source and source_sha256 != row["source_sha256"]:
            raise ValueError(f"member source changed since the baseline audit: {card}")
        target = objects / f"{card}.o"
        # A source hash alone does not capture the module header that used
        # to bind the two projectors to the resident's EE model arena.
        refresh_work = not args.from_source and "_dotr_effect_scratchpad" in row["imports"]
        if refresh_work:
            prior = (args.objects / target.name).resolve(strict=True)
            if profile.digest(prior) != row["rooted_sha256"] or imports(prefix + "nm", prior) != sorted(row["imports"]):
                raise ValueError(f"stale workspace audit does not match its object: {card}")
        if card in selected_flags or refresh_work:
            wrapper = build_dir / "entries" / f"{card}.c"
            raw = out / f"{card}.unrooted.o"
            flags = [*report["flags"], "-DDOTR_DREAMCAST_GAME", "-DDOTR_DREAMCAST_MODULE",
                     "-ffp-contract=off", "-I" + str(build_dir), *selected_flags.get(card, ())]
            if card.startswith("b") and card not in selected_flags:
                # Workspace refreshes must match compile_c's rooted B profile.
                flags.append("-Os")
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
        return dict(member=card, entry=entry, source_sha256=source_sha256,
                            object_sha256=profile.digest(target),
                            unreviewed_metadata=markers,
                            imports=[dict(name=symbol) for symbol in names])

    with ThreadPoolExecutor(max_workers=3) as pool:
        results = list(pool.map(compile_member, rows))
    profile.validate_imports(results)
    if report["native_scene"].get("campaign_map_models"):
        profile.validate_map_imports(results)
    (out / "members.json").write_text(json.dumps(results, indent=2) + "\n")
    print(f"{len(results)} rooted Practice build members ({len(selected_flags)} selected variants)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build", type=Path)
    parser.add_argument("audit", type=Path, nargs="?", help="current source and rooted-object audit")
    parser.add_argument("objects", type=Path, nargs="?", help="baseline rooted object directory")
    parser.add_argument("output", type=Path)
    parser.add_argument("--audit-sha256")
    parser.add_argument("--from-source", action="store_true",
                        help="rebuild every native member using this build's generated entries")
    parser.add_argument("--cc", default="sh-elf-gcc")
    parser.add_argument("--compare-c400-direct-xy", action="store_true",
                        help="root the opening C400 direct-XY comparison member")
    build(parser.parse_args())
