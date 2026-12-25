"""Check every original cue ordinal against the production libAFS reader."""
from pathlib import Path
import argparse
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "dreamcast"))
from effects.overlay_sdk import addon as overlay_dir
from effects.sectl_afs import emit

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--cc", default="cc")
    args = parser.parse_args()
    afs = args.sdk.resolve() / "addons/libkosdec/libAFS"
    sha = overlay_dir(args.sdk.resolve())
    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        emit(args.archive, out / "sectl_afs.generated.h")
        for flags in ([], ["-DDOTR_TEST_ASSET_HASHES", "-Idreamcast/tests/asset_checks",
                           "dreamcast/tests/asset_checks/sha256.c", afs / "src/afs.c"]):
            subprocess.run([args.cc, "-std=c17", "-Wall", "-Wextra", "-Werror",
                            "-fsanitize=address,undefined", "-I" + str(out), "-Iinclude",
                            "-I" + str(afs / "include"), "-I" + str(sha),
                            "dreamcast/storage/tests/sectl_archive_test.c",
                            "dreamcast/storage/sectl_archive.c", *flags, "-o", out / "check"],
                           cwd=ROOT, check=True)
            subprocess.run([out / "check", args.archive.resolve()], check=True)
