"""Exercise staged overlay identities on an authored ISO9660 data track."""
import argparse
from copy import deepcopy
import hashlib
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory

from check_disc_layout import SECTOR

AUDITOR = Path(__file__).resolve().parents[1] / "tools" / "verify_disc_layout.py"


def fixture_catalog(root, sdk, cross):
    plans = sdk / "utils" / "kos-overlay"
    src = root / "entry.c"
    src.write_text(
        "int input = VALUE;\n"
        "static volatile int state;\n"
        "int overlay_entry(int value) { state = value + input; return state; }\n"
    )
    for member, value in (("alpha", "42"), ("beta", "84")):
        obj = root / f"{member}.o"
        elf = root / f"{member}.elf"
        subprocess.run([cross + "gcc", "-ml", "-m4-single", "-Wa,--isa=sh4", "-O2", "-ffreestanding",
                        "-fno-pic", "-fno-common", "-fno-unwind-tables", f"-DVALUE={value}",
                        "-c", src, "-o", obj], check=True)
        subprocess.run([cross + "ld", "-m", "shlelf", "--defsym=SLOT_BASE=0x8c100000",
                        "-T", plans / "fixture.ld", "-o", elf, obj], check=True)
    config = root / "project-input.json"
    config.write_text(json.dumps({
        "version": 1,
        "slots": [{"name": "effects", "profile": "p1", "base": 0x8c100000, "bytes": 32768}],
        "members": [{"name": key, "slot": "effects", "elf": f"{key}.elf"} for key in ("alpha", "beta")],
    }))
    packages = root / "packages"
    subprocess.run([sys.executable, "-B", plans / "project.py", "package", config, packages],
                   check=True, stdout=subprocess.DEVNULL)
    return packages


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("--cross", default="sh-elf-")
    args = parser.parse_args()

    with TemporaryDirectory(prefix="dotr-overlay-disc-") as tmp:
        root = Path(tmp)
        packages = fixture_catalog(root, args.sdk, args.cross)
        project = json.loads((packages / "project.json").read_text())
        stage = root / "stage"
        (stage / "OVERLAY").mkdir(parents=True)
        files = []
        for member, filename in zip(project["members"], ("A.DCO", "B.DCO"), strict=True):
            payload = (packages / member["package"]).read_bytes()
            member["package"] = filename  # These are the fixture's staged names.
            (stage / "OVERLAY" / filename).write_bytes(payload)
            files.append({"path": "/cd/OVERLAY/" + filename, "overlay_member": member["name"],
                          "bytes": len(payload), "sha256": hashlib.sha256(payload).hexdigest()})
        boot = b"layout fixture"
        (stage / "1ST_READ.BIN").write_bytes(boot)
        files.append({"path": "/cd/1ST_READ.BIN", "bytes": len(boot),
                      "sha256": hashlib.sha256(boot).hexdigest()})
        manifest = {"format": 1, "files": files}

        def author(name):
            path = root / name
            subprocess.run(["hdiutil", "makehybrid", "-iso", "-o", path, stage],
                           check=True, stdout=subprocess.DEVNULL)
            return path

        def audit(image, identity, receipt, *extra, reason=None):
            input_file = root / "staged.json"
            input_file.write_text(json.dumps(identity))
            command = [sys.executable, "-B", str(AUDITOR), str(image), str(input_file), *extra]
            if receipt is not None:
                sidecar = root / "project.json"
                sidecar.write_text(json.dumps(receipt))
                command += ["--overlay-project", str(sidecar), "--sdk", str(args.sdk)]
            result = subprocess.run(command, text=True, capture_output=True)
            if reason:
                assert result.returncode == 1 and reason in result.stderr, result.stderr
                return None
            assert result.returncode == 0, result.stderr
            return json.loads(result.stdout)

        iso = author("with-overlays.iso")
        verified = audit(iso, manifest, project)
        assert [row["member"] for row in verified["overlays"]] == ["alpha", "beta"]
        assert len({row["slot"] for row in verified["overlays"]}) == 1
        assert len(verified["files"]) == 3

        image = iso.read_bytes()
        raw = root / "raw-track.bin"
        prefix, stride = 37, 2352
        raw.write_bytes(bytes(prefix) + b"".join(image[i:i + SECTOR] + bytes(stride - SECTOR)
                                                for i in range(0, len(image), SECTOR)))
        assert audit(raw, manifest, project, "--track-offset", str(prefix),
                     "--sector-stride", str(stride), "--track-sectors",
                     str(len(image) // SECTOR)) == verified

        audit(iso, manifest, None, reason="provide --overlay-project")
        bad = deepcopy(manifest)
        bad["files"][0]["overlay_member"] = "beta"
        audit(iso, bad, project, reason="expected a unique overlay member")
        bad["files"][0]["overlay_member"] = "unlisted"
        audit(iso, bad, project, reason="overlay selection differs")
        bad["files"][0]["path"] = "/cd/OVERLAY/a.dco"
        audit(iso, bad, project, reason="paths/case differ")
        bad_project = deepcopy(project)
        bad_project["members"][0]["package"] = "A.OLD"
        audit(iso, manifest, bad_project, reason="staged overlay name/identity differs")
        bad_project = deepcopy(project)
        bad_project["slots"][0]["base"] += 4096
        audit(iso, manifest, bad_project, reason="overlay slot/profile differs")
        swapped = deepcopy(manifest)
        swapped["files"][0]["overlay_member"], swapped["files"][1]["overlay_member"] = "beta", "alpha"
        audit(iso, swapped, project, reason="staged overlay name/identity differs")

        # Corrupt the package header and reissue both digests. This input still
        # fails the accepted packer's verification of actual on-disc bytes.
        bad = deepcopy(manifest)
        bad_project = deepcopy(project)
        a = stage / "OVERLAY/A.DCO"
        damaged = b"X" + a.read_bytes()[1:]
        a.write_bytes(damaged)
        digest = hashlib.sha256(damaged).hexdigest()
        bad["files"][0]["sha256"] = digest
        bad_project["members"][0]["identity"]["package_sha256"] = digest
        audit(author("damaged-overlay.iso"), bad, bad_project, reason="overlay package rejected")

    print("PASS two SDK-packaged SH-4 overlays on cooked and strided ISO9660 data tracks")
    print("PASS case, selection, swapped identity, slot mismatch and packaged-header rejection")


if __name__ == "__main__":
    main()
