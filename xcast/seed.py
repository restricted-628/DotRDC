"""Link-only placeholders for sizing the shared window on a clean build."""
import json
import os
from pathlib import Path
import subprocess
import sys

sdk = Path(os.environ["KOS_BASE"]) / "utils/kos-overlay"
sys.path[:0] = [str(Path("dreamcast").resolve()), str(sdk)]
from effects.overlay_afs import build, inventory, INVENTORY
from effects.shared_window_layout import WINDOW, validate
from project import project, packages, write_new
from dco_pack import verify

out = Path(sys.argv[1]).resolve()
out.mkdir()
subprocess.run(["sh-elf-gcc", "-ml", "-m4-single", "-Wa,--isa=sh4", "-Os", "-c", sdk/"fixture.c",
                "-o", out/"fixture.o"], check=True)
subprocess.run(["sh-elf-ld", "-EL", "--defsym", "SLOT_BASE=0x8c100000", "-T", sdk/"fixture.ld",
                out/"fixture.o", "-o", out/"fixture.elf"], check=True)
cfg = project(dict(slots=[dict(name="effect_exec", profile="p1", base=0x8c100000, bytes=WINDOW)],
                   members=[dict(name=m, slot="effect_exec", elf="fixture.elf")
                            for m in sorted(inventory(INVENTORY.read_bytes()))]))
data = packages(cfg, out)
validate(json.loads(data["project.json"]))
write_new(out/"package", data)
build(out/"package/project.json", out/"afs", False, verify)
