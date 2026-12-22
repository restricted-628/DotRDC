"""Cross-link the actual DotRDC boot TU under both KOS profiles. No disc needed."""
import hashlib
import os
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from startup_link import ROOT, boot_link_flags, check_disc_services, defined_names


def expect_rejection(check, *args):
    try:
        check(*args)
    except ValueError:
        return
    raise AssertionError(f"{check.__name__} accepted invalid input")


def test(folder):
    sdk = Path(os.environ["KOS_BASE"])
    cc = "sh-elf-gcc"
    nm = "sh-elf-nm"
    main = folder/"main.o"
    subprocess.run([cc, "-ml", "-m4-single", "-x", "c", "-c", "-", "-o", main],
                   input=b"int main(void) { return 0; }", check=True)
    obj = folder/"kos_boot_services.o"
    for profile in ("disc", "development"):
        extra = ["-fdata-sections"] if profile == "disc" else ["-DDOTR_DC_DEVELOPMENT_SERVICES"]
        subprocess.run([cc, "-ml", "-m4-single", "-std=gnu17", "-O2", "-ffunction-sections",
                        *extra, "-Iinclude", "-D_arch_dreamcast", "-I"+str(sdk/"include"),
                        "-I"+str(sdk/"addons/include"), "-I"+str(sdk/"kernel/arch/dreamcast/include"),
                        "-c", "dreamcast/platform/kos_boot_services.c", "-o", obj],
                       check=True, cwd=ROOT)
        report = dict(kos_boot_services=obj.name, kos_boot_profile=profile,
                      kos_boot_sha256=hashlib.sha256(obj.read_bytes()).hexdigest())
        expect_rejection(boot_link_flags, folder, dict(report, kos_boot_sha256="stale"))
        flags = boot_link_flags(folder, report)
        image = folder/(profile+".elf")
        subprocess.run(["kos-cc", "-Wl,--gc-sections", *flags, main, obj, "-o", image], check=True)
        if subprocess.check_output([nm, "-u", image]):
            raise AssertionError("unexpected unresolved reference")
        symbols = defined_names(subprocess.check_output([nm, "--defined-only", image], text=True))
        if profile == "disc":
            check_disc_services(symbols)
            for symbol in ("_net_tcp_input", "_dreameye_init", "_kernel_symtab", "_fs_ramdisk_init",
                           "_dcload_open", "_g1_ata_init", "_modem_init", "_la_if", "___wrap_net_shutdown"):
                expect_rejection(check_disc_services, symbols | {symbol})
            expect_rejection(check_disc_services, symbols - {"_vmufs_init"})
            # A real game call must never silently turn into a null weak probe.
            strong = folder/"strong.o"
            subprocess.run([cc, "-ml", "-m4-single", "-x", "c", "-c", "-", "-o", strong],
                           input=b"extern void net_shutdown(void); int main(void) { net_shutdown(); return 0; }",
                           check=True)
            link = subprocess.run(["kos-cc", "-Wl,--gc-sections", *flags, strong, obj,
                                   "-o", folder/"strong.elf"], capture_output=True, text=True)
            if not link.returncode or "wrap_net_shutdown" not in link.stderr:
                raise AssertionError(f"expected unresolved strong network call: {link.stderr}")
        else:
            if flags or not {"_fs_dcload_init_console", "_kbd_init"} <= symbols:
                raise AssertionError("development service missing")
            expect_rejection(check_disc_services, symbols)
        subprocess.run(["sh-elf-size", image], check=True)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as folder:
        test(Path(folder).resolve())
