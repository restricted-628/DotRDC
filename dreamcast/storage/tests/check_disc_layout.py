"""Author a small private data ISO and exercise the final-layout gate."""
import hashlib
from pathlib import Path
import shutil
import subprocess
import struct
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from verify_disc_layout import DataTrack, SECTOR, verify, cd_r_budget, verify_scene
sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from disc_map import scene_assets, TEXTURE_MERGES


def check_scene_assets():
    def row(name):
        return dict(path="/cd/"+name, bytes=2048, sha256="a"*64)
    selected = {"DATA/PICTURE.VQ": "b"*64}
    report = {"native_scene": {"disc_asset_sha256": selected}}
    table = "SOUND/BGM/PCMLIST.BIN"
    seed = dict(format=1, files=[row(name) for name in (
        *TEXTURE_MERGES, table, "DATA/PICTURE.VQ", "DATA/BMODULE.AFS",
        "DATA/CMODULE.AFS", "DATA/MMODULE.AFS", "1ST_READ.BIN")])
    assert set(scene_assets(report, seed)) == TEXTURE_MERGES | {table, "DATA/PICTURE.VQ"}
    report["native_scene"]["native_textures"] = True
    assert scene_assets(report, seed) == {**selected, table: "a"*64}
    final = dict(format=1, files=[row(table), dict(row("DATA/PICTURE.VQ"), sha256="b"*64)])
    verify_scene(final, report)
    for invalid in (seed, dict(format=1, files=[row(table)]),
                    dict(format=1, files=[row("DATA/PICTURE.VQ")])):
        try:
            verify_scene(invalid, report)
        except ValueError:
            continue
        raise AssertionError("accepted stale texture inputs")


def reject(iso, manifest, phrase, options=()):
    try:
        with iso.open("rb") as stream:
            verify(DataTrack(stream, *options), manifest)
    except ValueError as error:
        assert phrase in str(error), (phrase, str(error))
    else:
        raise AssertionError(f"accepted instead of rejecting {phrase}")


def main():
    check_scene_assets()
    assert cd_r_budget(11702, 348148, 359850)["free_sectors"] == 0
    for capacity in (359849, 0, -1):
        try:
            cd_r_budget(11702, 348148, capacity)
        except ValueError:
            continue
        raise AssertionError("accepted an invalid CD-R sector budget")
    assert shutil.which("hdiutil")
    files = {
        "1ST_READ.BIN": b"layout input only",
        "BGM/F0008.ACX": b"synthetic relative-file fixture" * 70,
        "DATA/PICTURE.MRG": bytes(range(256)) * 81,
        "MODEL/CARD001.PCM": bytes(2048) + b"padding boundary",
        "MOVIE/OPMV_US.AVI": b"mock movie asset geometry",
        "SOUND/SYSTEM0.SFB": b"mock sound asset geometry",
        "C400.DCO": b"mock named overlay",
    }
    manifest = {"format": 1, "files": [
        {"path": f"/cd/{name}", "bytes": len(payload),
         "sha256": hashlib.sha256(payload).hexdigest()} for name, payload in files.items()
    ]}
    with tempfile.TemporaryDirectory(prefix="dotr-disc-layout-") as tmp:
        root = Path(tmp)
        stage = root / "stage"
        for name, data in files.items():
            target = stage / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
        iso = root / "layout.iso"
        subprocess.run(["hdiutil", "makehybrid", "-iso", "-o", iso, stage],
                       check=True, stdout=subprocess.DEVNULL)
        with iso.open("rb") as stream:
            expected = verify(DataTrack(stream), manifest)
        assert len(expected) == len(files)
        # Preserve the user-data bytes while testing the explicitly supplied
        # geometry used for a packaged strided data track.
        raw = root / "track.dat"
        image = iso.read_bytes()
        prefix, stride = 73, 2336
        raw.write_bytes(bytes(prefix) + b"".join(image[i:i + SECTOR] + bytes(stride - SECTOR)
                                                for i in range(0, len(image), SECTOR)))
        sectors = len(image) // SECTOR
        with raw.open("rb") as stream:
            assert expected == verify(DataTrack(stream, prefix, stride, 0, sectors), manifest)
        reject(raw, manifest, "outside image", (prefix, stride, 0, sectors + 1))

        changed = {"format": 1, "files": [dict(row) for row in manifest["files"]]}
        changed["files"][2]["path"] = "/cd/data/PICTURE.MRG"
        reject(iso, changed, "paths/case differ")
        reject(iso, {"format": 1, "files": manifest["files"][:-1]}, "unexpected=")
        changed["files"][2]["path"] = "/cd/DATA/PICTURE.MRG"
        changed["files"][2]["bytes"] += 1
        reject(iso, changed, "length differs")
        bad = root / "bad.iso"
        damaged = bytearray(image)
        first_asset = next(row for row in expected if row["path"] == "/cd/DATA/PICTURE.MRG")
        damaged[first_asset["lba"] * SECTOR] ^= 1
        bad.write_bytes(damaged)
        reject(bad, manifest, "SHA-256 differs")
        # Replace only the C400 locator with the first boot file's LBA. The
        # two logical lengths differ, so this is not an exact shared extent.
        overlapping = root / "overlap.iso"
        damaged = bytearray(image)
        root_lba = struct.unpack_from("<I", image, 16 * SECTOR + 158)[0]
        ident = damaged.find(b"C400.DCO", root_lba * SECTOR, (root_lba + 1) * SECTOR)
        assert ident >= 33
        boot_lba = next(row["lba"] for row in expected if row["path"] == "/cd/1ST_READ.BIN")
        struct.pack_into("<I", damaged, ident - 31, boot_lba)
        struct.pack_into(">I", damaged, ident - 27, boot_lba)
        overlapping.write_bytes(damaged)
        reject(overlapping, manifest, "partially overlapping")
        reject(iso, {"format": 1, "files": [*manifest["files"], dict(manifest["files"][0])]},
               "ambiguous manifest path")
    print("PASS cooked ISO and bounded strided track with seven manifest paths")
    print("PASS case, unknown path, exact length, payload, duplicate, overlap and track-bound rejection")


if __name__ == "__main__":
    main()
