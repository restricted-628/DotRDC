"""Exercise the production AFS router against the selected files and sealed cooker headers."""
import argparse
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "dreamcast"))
from effects.overlay_sdk import addon as overlay_dir
from storage.tools.bind_afs_recipes import EXTENT, PLANS, generate


def check(sdk, files, headers, cc):
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        for names in PLANS.values():
            for h in names:
                if h != "monster_viewer_ranges.inc":
                    shutil.copyfile(headers/h, out/h)
        generate(ROOT, out, {name: files/name for name in PLANS})
        lines = ["static const struct vector { const char *name; unsigned bytes, ref, logical, stored, offset; } vectors[] = {"]
        for name, names in PLANS.items():
            size = (files/name).stat().st_size
            for h in names:
                base = ROOT/"dreamcast/storage" if h == "monster_viewer_ranges.inc" else out
                old = list(EXTENT.finditer((base/h).read_text()))
                refs = re.findall(r"\{\s*(0x[89a-f][0-9a-f]{7})u\s*,", (out/"afs-recipes"/h).read_text())
                assert old and len(refs) == len(old), h
                for j, (ref, row) in enumerate(zip(refs, old)):
                    path = ("/cd/" if j % 2 else "") + name
                    lines.append(f'{{"{path}",{size},{ref}u,{row[2]},{row[3]},{row[1]}}},')
        lines.append("};")
        desc = []
        for i, name in enumerate(("CMODULE", "BMODULE", "MMODULE")):
            path = Path("DATA")/(name + ".AFS")
            with (files/path).open("rb") as f:
                magic, count = struct.unpack("<4sI", f.read(8))
                assert magic == b"AFS\0" and count == (1000 if i == 0 else 683)
                rows = list(struct.iter_unpack("<II", f.read(8*count)))
            lines.append(f"static const struct kosdec_afs_range rows{i}[] = {{" +
                         ",".join(f"{{{o},{n}}}" for o, n in rows) + "};")
            desc.append(f'{{"{path}",{(files/path).stat().st_size},{count},rows{i}}}')
        lines.append("static const struct overlay { const char *path; unsigned bytes, count; "
                     "const struct kosdec_afs_range *rows; } overlays[] = {" + ",".join(desc) + "};")
        (out/"afs_vectors.inc").write_text("\n".join(lines))
        afs, sha = sdk/"addons/libkosdec/libAFS", overlay_dir(sdk)
        diagnostic = ["-DDOTR_TEST_ASSET_HASHES", "-Idreamcast/tests/asset_checks",
                      "dreamcast/tests/asset_checks/sha256.c"]
        for test, flags in (("data_afs_runtime_test", diagnostic),
                            ("data_afs_index_test", diagnostic),
                            ("data_afs_index_test", [])):
            subprocess.run([cc, "-std=c17", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined",
                            "-Iinclude", "-I"+str(out), "-I"+str(out/"afs-recipes"),
                            "-I"+str(afs/"include"), "-I"+str(sha),
                            f"dreamcast/storage/tests/{test}.c", "dreamcast/storage/data_afs.c",
                            "dreamcast/storage/archive_directory.c", afs/"src/afs.c", *flags,
                            "-o", out/test], check=True, cwd=ROOT)
            subprocess.run([out/test], check=True, cwd=files)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for key in ("sdk", "files", "headers"):
        p.add_argument(key, type=Path)
    p.add_argument("--cc", default="cc")
    a = p.parse_args()
    check(a.sdk.resolve(), a.files.resolve(), a.headers.resolve(), a.cc)
