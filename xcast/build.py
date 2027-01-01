"""Build both Xcast schemes from one SDK, media port and data cook."""
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from disc import stage, write
from link import CC, SDK, PY, digest, link, read, require

ROOT = Path.cwd()
CACHE = ROOT/"build"
sys.path.insert(0, str(ROOT/"dreamcast"))
import resident_names
from core_sources import check_native_sources

def fingerprint(*items):
    return hashlib.sha256(json.dumps(items, sort_keys=True).encode()).hexdigest()


def inputs(*roots, content=False):
    result = {}
    for root in map(Path, roots):
        for path in sorted(root.rglob("*")) if root.is_dir() else [root]:
            if not path.is_file() or "__pycache__" in path.parts or path.name == ".DS_Store":
                continue
            stat = path.stat()
            result[str(path)] = digest(path) if content else (stat.st_size, stat.st_mtime_ns)
    return result


def keys():
    a = read(Path("xcast/local.json"))
    for path in a.values():
        require(Path(path).exists(), f"missing private input {path}")
    rev = subprocess.check_output(["git", "-C", SDK, "rev-parse", "HEAD"], text=True).strip()
    require(rev in ("90e55b6fac2d0d034140a7f9051684e5518c7166",
                    "c1cfe58632b74534e5edd5796114dfe83567788e"),
            "select SDK-90e55b6fac2d or SDK-c1cfe58632b7 in Xcast")
    tools = [str(SDK), rev, str(CC), subprocess.check_output([CC, "--version"], text=True).splitlines()[0]]
    media = fingerprint(tools, inputs("xcast/adx", "xcast/media.sh", content=True),
                        inputs(SDK/"addons/libKOSdec/libADX", SDK.parent/"TargetLibraries/KOSdec"))
    sources = inputs("src", content=True)
    plain = {k:v for k,v in sources.items() if k.endswith(".c") and not k.startswith("src/mod/")}
    deps = {k:v for k,v in sources.items() if k not in plain}
    common = inputs("include", "config", "dreamcast", "xcast/compile.py", "xcast/local.json", content=True)
    base = fingerprint(media, common, sorted(plain), deps, inputs(*a.values()),
                       inputs(SDK/"addons/lib/dreamcast", SDK/"lib/dreamcast/libkallisti.a"))
    return media, base, fingerprint(base, plain, inputs("xcast/build.py", "xcast/link.py", "xcast/check_native.py",
                                   "xcast/disc.py", "xcast/seed.py", content=True))


def prepare_media(key):
    port = CACHE/"media"
    stamp = port/"key"
    if stamp.is_file() and stamp.read_text() == key and (port/"stage/lib/dreamcast/libADX.a").is_file():
        return
    with tempfile.TemporaryDirectory(dir=CACHE) as tmp:
        new = Path(tmp)/"media"
        subprocess.run(["/bin/bash", "xcast/media.sh", new], check=True)
        if port.exists():
            port.rename(Path(tmp)/"old")
        new.rename(port)
        stamp.write_text(key)


def fresh(key):
    pointer = CACHE/"base.path"
    subprocess.run([*PY, "xcast/compile.py", "Release", pointer], check=True)
    b = Path(pointer.read_text().strip())
    write(CACHE/"base.json", dict(key=key, build=str(b)))
    return b


def resident(base, scheme):
    # Only the two entry points select the lesson. Recompile changed game C
    # units with the exact flags recorded by the original resident build.
    report = read(base/"report.json")
    lesson = 1 if scheme == "Debug" else None
    changed = []
    for row in report["units"]:
        path = Path(row["source"])
        sha = digest(path)
        if sha != row["source_sha256"] or lesson:
            row["source_sha256"] = sha
            if lesson:
                row["flags"].append("-g1")
                if str(path) in ("src/core/main.c", "src/game/szgame.c"):
                    row["flags"].append("-DDOTR_BOOT_LESSON=1")
            changed.append(row)
    if not changed:
        return base
    check_native_sources(ROOT)
    b = Path(tempfile.mkdtemp(prefix="resident-", dir=base.parent))
    for f in base.iterdir():
        if f.name in ("src", "report.json") or f.name.startswith(("startup-", "binding-")):
            continue
        (b/f.name).symlink_to(f)
    shutil.copytree(base/"src", b/"src")
    from concurrent.futures import ThreadPoolExecutor
    def rebuild(row):
        source = Path(row["source"])
        subprocess.run([os.environ["KOS_CC"], *row["flags"], "-c", source,
                        "-o", b/source.with_suffix(".o")], check=True)
    print(f"Recompiling {len(changed)} resident units for {scheme}")
    with ThreadPoolExecutor(3) as pool:
        list(pool.map(rebuild, changed))
    report["boot_lesson"] = lesson
    write(b/"report.json", report)
    return b


def compile_base(key):
    index = CACHE/"base.json"
    if index.exists():
        state = read(index)
        b = Path(state["build"])
        if state["key"] == key and (b/"report.json").is_file():
            with tempfile.TemporaryDirectory() as td:
                aliases = Path(td)/"aliases.h"
                resident_names.emit(ROOT, aliases)
                if digest(aliases) == digest(b/"dotr_resident_aliases.generated.h"):
                    return b
    return fresh(key)


def member_key(b):
    report = read(b/"report.json")
    return fingerprint(report["compiler"], report["flags"], digest(b/"dotr_resident_aliases.generated.h"),
                       inputs("src/mod", "include", "dreamcast/effects", content=True),
                       {p.name:digest(p) for p in (b/"entries").glob("*.c")},
                       {k:v for k,v in inputs("src", content=True).items() if not k.endswith(".c")})


def member_objects(b):
    key = member_key(b)
    index = CACHE/"members.json"
    if index.exists():
        state = read(index)
        path = Path(state["path"])
        if state["key"] == key and (path/"members.json").is_file():
            return path
    path = Path(tempfile.mkdtemp(prefix="members-", dir=CACHE))
    subprocess.run([*PY, "dreamcast/effects/build_practice_members.py", b, path,
                    "--from-source", "--cc", CC], check=True)
    write(index, dict(key=key, path=str(path)))
    return path


def build(scheme):
    media, base, key = keys()
    out = CACHE/scheme
    out.mkdir(exist_ok=True)
    state = out/"dotrdc.json"
    product = read(state) if state.exists() else {}
    if product.get("key") != key or not (out/"Game.elf").is_file() or \
            not (out/"Game.map").is_file() or digest(out/"Game.elf") != product["elf"]:
        prepare_media(media)
        b = resident(compile_base(base), scheme)
        members = member_objects(b)
        with tempfile.TemporaryDirectory(dir=CACHE) as temp:
            seed = Path(temp)/"probe"
            subprocess.run([*PY, "xcast/seed.py", seed], check=True)
            product = link(b, members, seed)
        require(keys()[2] == key, "inputs changed during build, run Build again")
        product.update(key=key, scheme=scheme, sdk=read(b/"report.json")["kos_head"])
    else:
        print("Reusing verified", scheme, "resident and overlay set")
    assets = stage(product)
    if not product.get("files"):
        for suffix in ("map", "elf"):
            tmp = out/("Game."+suffix+".new")
            shutil.copyfile(Path(product["resident"])/("game."+suffix), tmp)
            tmp.replace(out/("Game."+suffix))
        product["files"] = [dict(path="/cd/"+name, sha256=sha, bytes=(Path("Disc")/name).stat().st_size)
                            for name, sha in sorted(assets.items())]
        write(state, product)
    print(scheme, product["elf"], "Practice Lesson 1" if scheme == "Debug" else "Normal startup")


if __name__ == "__main__":
    require(sys.argv[1:] in (["Release"], ["Debug"]), "select Release or Debug")
    CACHE.mkdir(exist_ok=True)
    with (CACHE/"game.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        build(sys.argv[1])
