#!/usr/bin/env python3
"""Test a C035-shaped saved step against the pinned KOS overlay runtime."""

import argparse
import shlex
import subprocess
import sys
import tempfile
from pathlib import Path


SDK_REV = "1e0f31c63aa8c7549eb3570a3b55f9b509443464"


def run(command):
    print("$", shlex.join(map(str, command)), flush=True)
    subprocess.run(command, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--cc", default="cc")
    parser.add_argument("--resident-owner", action="store_true",
                        help="test the typed runner's application-owned retirement helper")
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    sdk_tools = sdk / "utils/kos-overlay"
    addon = sdk / "addons/libOVL"
    if subprocess.check_output(["git", "-C", sdk, "rev-parse", "HEAD"],
                               text=True).strip() != SDK_REV:
        parser.error(f"expected accepted SDK at {SDK_REV}")
    run(["git", "-C", sdk, "diff", "--quiet", "HEAD", "--",
         "utils/kos-overlay", "addons/libOVL", "addons/include/kos/overlay.h",
         "include/kos/vm_exec.h"])

    sys.dont_write_bytecode = True
    sys.path.insert(0, str(sdk_tools))
    from check_runtime import STUB
    from dco_pack import pack
    from test_package import member
    from test_plan import BASE

    test_name = "retirement_test.c" if args.resident_owner else "ownership_test.c"
    test_source = Path(__file__).with_name(test_name).resolve()
    owner_sources = [test_source.parents[2] / "effects/resident_effect_owner.c"] if args.resident_owner else []
    with tempfile.TemporaryDirectory(prefix="dotr-ovl-lifetime-") as directory:
        tmp = Path(directory)
        (tmp / "test_os.h").write_text(STUB)
        for name in ("kos/cache.h", "kos/fs.h", "kos/irq.h", "kos/mutex.h",
                     "arch/arch.h", "arch/stack.h", "dc/fs_iso9660.h"):
            path = tmp / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('#include "test_os.h"\n')
        (tmp / "kos/cdefs.h").write_text("#include <sys/cdefs.h>\n")
        (tmp / "kos/vm.h").write_text('#include "test_os.h"\ntypedef struct vm_space vm_space_t;\n')
        (tmp / "kos/vm_exec.h").symlink_to(sdk / "include/kos/vm_exec.h")
        (tmp / "kos/overlay.h").symlink_to(sdk / "addons/include/kos/overlay.h")

        source = (addon / "overlay.c").read_text()
        instruction = '__asm__ volatile("stc sr, %0" : "=r"(sr));'
        if source.count(instruction) != 1:
            raise RuntimeError("SDK SH-4 SR read has changed")
        (tmp / "overlay-under-test.c").write_text(source.replace(instruction, "sr = test_sr;"))

        inputs = []
        for label, payload in (("A", b"STEP"), ("B", b"NEXT")):
            elf = bytearray(member())
            elf[0x100:0x104] = payload
            package, identity = pack(bytes(elf), BASE, 8192, member_id=len(inputs) // 2)
            path = tmp / (label + ".dco")
            path.write_bytes(package)
            inputs.extend((path, str(identity["member_id"])))

        for optimization in ("-O0", "-O2"):
            executable = tmp / ("test" + optimization)
            cmd = [args.cc, "-std=gnu17", optimization, "-g", "-Wall", "-Wextra", "-Werror",
                   "-fsanitize=address,undefined", "-fno-omit-frame-pointer", "-pthread",
                   "-I", tmp, "-I", addon, "-I", sdk_tools, "-I", sdk / "addons/include",
                   test_source, *owner_sources,
                   addon / "package.c", "-o", executable]
            if sys.platform == "darwin":
                cmd.append("-Wl,-pagezero_size,0x10000")
            run(cmd)
            run([executable, *inputs])


if __name__ == "__main__":
    main()
