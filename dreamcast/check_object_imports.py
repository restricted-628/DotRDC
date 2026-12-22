"""Inventory imports of compiled game modules; this does not link them."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path)
    parser.add_argument("--nm", default="sh-elf-nm")
    args = parser.parse_args()
    report = json.loads(args.report.read_text())
    inputs = dict(report["input_sha256"])
    inputs.update((u["source"], u["source_sha256"]) for u in report["units"])
    for name, expected in inputs.items():
        if digest(ROOT / name) != expected:
            parser.error(f"source changed since object sweep: {name}")
    providers = collections.defaultdict(list)
    modules = {}
    for u in report["units"]:
        if u["state"] != "object":
            continue
        source = Path(u["source"])
        obj = (args.report.parent / source).with_suffix(".o")
        symbols = subprocess.check_output([args.nm, str(obj)], text=True)
        entries = [line.split()[-2:] for line in symbols.splitlines() if line.split()]
        if source.parent == Path("src/mod"):
            modules[source.stem] = entries
        else:
            for kind, name in entries:
                if kind in {"T", "D", "B", "C", "R", "S", "G", "W", "V"}:
                    providers[name].append(str(source))
    rows = {}
    counts = collections.Counter()
    for mod, entries in sorted(modules.items()):
        local = {name for kind, name in entries if kind in {"t", "T"}}
        imports = {}
        for kind, name in entries:
            if kind != "U":
                continue
            m = re.fullmatch("_" + mod + r"_([0-9A-Fa-f]{8})", name)
            if m and f"_func_{m[1]}_{mod}" in local:
                state = "same_module_name_candidate"
            elif name in providers:
                state = "resident_object" if len(providers[name])==1 else "multiple_resident_definitions"
            else:
                state = "not_in_compiled_resident_objects"
            imports[name] = {"state": state, "providers": providers.get(name, [])}
            counts[state] += 1
        rows[mod] = imports
    out = args.report.parent / "module-imports.json"
    out.write_text(json.dumps({"report_sha256": digest(args.report), "modules": rows,
                               "counts": dict(counts)}, indent=2) + "\n")
    print(f"{len(rows)} object modules, {dict(counts)}; {out}")


if __name__ == "__main__":
    main()
