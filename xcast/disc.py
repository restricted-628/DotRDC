"""Stage only game files. Keep the three fixed archives tied to their resident."""
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from link import SDK, digest, read, require

DISC = Path("Disc")
STATE = Path(".xcast-local/disc.json")


def write(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(".new")
    tmp.write_text(json.dumps(value, indent=2) + "\n")
    tmp.replace(path)


def inventory():
    require(not DISC.is_symlink(), "Disc must be a local directory")
    result = {}
    for p in DISC.rglob("*"):
        require(not p.is_symlink(), f"unexpected link in Disc: {p}")
        if p.is_file() and p.name != ".DS_Store":
            stat = p.stat()
            result[p.relative_to(DISC).as_posix()] = [stat.st_size, stat.st_mtime_ns]
    return result


def stage(product):
    old = read(STATE) if STATE.exists() else {}
    current = inventory()
    for name, stamp in current.items():
        if old.get("inventory", {}).get(name) != stamp:
            require(old.get("assets", {}).get(name) == digest(DISC/name),
                    f"move local changes outside generated Disc first: {name}")
    if old.get("elf") == product["elf"] and current == old.get("inventory"):
        return old["assets"]
    a = {k: Path(v) for k, v in read(Path("xcast/local.json")).items()}
    b = Path(product["build"])
    afs = Path(product["overlays"])/"afs"
    assets = read(a["stage"]/"extra.json") | read(b/"report.json")["native_scene"]["disc_asset_sha256"]
    fixed = {r["path"].removeprefix("/cd/"): r["sha256"]
             for r in read(afs/"overlays-afs.json")["archives"]}
    require(set(fixed) == {"DATA/"+c+"MODULE.AFS" for c in "BCM"}, "bad module archive list")
    assets.update(fixed)
    require(len(assets) == 138 and sum(n.endswith(".ACX") for n in assets) == 41,
            "incomplete data manifest")
    roots = [b/"files", b, a["movies"]/"files", a["audio"], a["assets"], a["scene"]/"files",
             a["scene"]/"first_practice/files", a["scene"]/"campaign_opening/files", a["effects"], a["stage"]]
    require(set(current) <= assets.keys(), "unexpected file under Disc")
    DISC.mkdir(exist_ok=True)
    # Validate every input before committing any staged changes.
    changed = {}
    for name, sha in assets.items():
        require(not Path(name).is_absolute() and ".." not in Path(name).parts, name)
        if name in current and old.get("assets", {}).get(name) == sha:
            continue
        candidates = [afs] if name in fixed else roots
        src = next((p/name for p in candidates if (p/name).is_file() and digest(p/name) == sha), None)
        require(src, "missing matching input for " + name)
        changed[name] = src
    with tempfile.TemporaryDirectory(dir="build") as temp:
        for name, src in changed.items():
            tmp = Path(temp)/name
            tmp.parent.mkdir(parents=True, exist_ok=True)
            if subprocess.run(["cp", "-c", src, tmp], stderr=subprocess.DEVNULL).returncode:
                shutil.copyfile(src, tmp)
            require(digest(tmp) == assets[name], f"copy mismatch {name}")
        for name in changed:
            (DISC/name).parent.mkdir(parents=True, exist_ok=True)
            (Path(temp)/name).replace(DISC/name)
    write(STATE, dict(elf=product["elf"], assets=assets, inventory=inventory()))
    print(f"Disc ready with {len(assets)} files ({len(changed)} refreshed)")
    return assets


def verify(cdi, product):
    sys.path[:0] = [str(Path("dreamcast/storage/tools").resolve()), str(SDK/"utils/kos-overlay")]
    import verify_disc_layout as layout
    from dco_pack import verify as check_member
    from mkdcdisc_track import audio_data_geometry
    elf = Path(product["resident"])/"game.elf"
    require(digest(elf) == product["elf"], "wrong resident")
    image = elf.read_bytes()
    h = struct.unpack_from("<16sHHIIIIIHHHHHH", image)
    require(h[1:5] == (2, 42, 1, 0x8c010000) and h[9] == 32, "wrong boot ABI")
    pieces = []
    for i in range(h[10]):
        typ, off, _, pa, size, mem, _, _ = struct.unpack_from("<8I", image, h[5]+32*i)
        if typ == 1 and pa >= h[4]:
            require(pa+mem <= 0x8d000000 and mem >= size and off+size <= len(image), "invalid load segment")
            pieces.append((pa-h[4], mem, image[off:off+size]))
    boot = bytearray(max(offset+size for offset, size, _ in pieces))
    for offset, _, data in pieces:
        boot[offset:offset+len(data)] = data
    files = product["files"].copy()
    with tempfile.TemporaryDirectory() as folder:
        raw, binary = Path(folder)/"boot.raw", Path(folder)/"expected.bin"
        raw.write_bytes(boot)
        subprocess.run([SDK/"utils/scramble/scramble", raw, binary], check=True)
        files.append(dict(path="/cd/1ST_READ.BIN", bytes=len(boot), sha256=digest(binary)))
    root = Path(product["overlays"])
    pending = {m["name"]: m["identity"] for m in read(root/"package/project.json")["members"]}
    require(len(pending) == 762, "missing fixed members")
    with cdi.open("rb") as stream:
        track = layout.mkdcdisc_data_track(stream, None)
        verified = layout.verify(track, dict(format=1, files=files))
        geometry = audio_data_geometry(stream)
        for arc in read(root/"afs/overlays-afs.json")["archives"]:
            lba = next(f["lba"] for f in verified if f["path"] == arc["path"])
            blob = b"".join(track.chunks(lba, arc["bytes"]))
            require(struct.unpack_from("<4sI", blob) == (b"AFS\0", arc["ordinals"]), arc["path"])
            for m in arc["members"]:
                offset, length = struct.unpack_from("<II", blob, 8+8*m["ordinal"])
                require((offset, length) == (m["offset"], m["bytes"]), m["name"])
                fixed = root/"fixed"/(m["name"]+".elf")
                require(digest(fixed) == m["elf_sha256"], m["name"])
                check_member(blob[offset:offset+length], pending.pop(m["name"]), fixed.read_bytes())
        ip = next(track.chunks(track.first_lba, 2048))
        require(not pending and b"1ST_READ.BIN" in ip[:256], "incomplete disc")
    write(cdi.with_suffix(".readback.json"), dict(geometry=geometry, image=digest(cdi),
          elf=product["elf"], files=verified, fixed_members=762))
    print(f"Verified {len(verified)} files including boot, 762 fixed members, end sector {sum(geometry[2:])}")


if __name__ == "__main__":
    path = Path(sys.argv[1])
    verify(path, read(path.parent/"dotrdc.json"))
