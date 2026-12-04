"""Exercise the new map and startup checks independently of the ELF checker."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

from preflight import KOS_INIT_MMU, mmu_off_startup, startup_layout, worker_charge
from test_check import BASE, SLOT as FIXTURE_SLOT, member_elf, resident_elf

LOAD = 0x8C010000
BSS = 0x8C016000
SLOT = 0x8C018000
END = SLOT + 0x200
MAP = f"""
                {BSS:#x}    __bss_start = .
.dco_test
                {SLOT:#x}    0x200
                {END:#x}    _end = .
"""
SYMBOLS = f"{BSS:08x} B __bss_start\n{END:08x} B _end\n"
BOOT_SYMBOLS = (f"{LOAD + 4:08x} R ___kos_init_flags\n"
                f"{BSS:08x} B _arch_init_mmu_weak\n"
                f"{BSS + 4:08x} B _arch_shutdown_mmu_weak\n")


class PreflightTest(unittest.TestCase):
    def setUp(self):
        self.report = {
            "load_start": LOAD,
            "linker_end": END,
            "loads": [
                {"start": LOAD, "file_bytes": BSS - LOAD},
                {"start": SLOT, "file_bytes": 0},
            ],
            "slots": [{"name": "test", "base": SLOT, "bytes": 0x200}],
        }

    def test_map_link_and_startup_zeroing(self):
        self.assertEqual(startup_layout(self.report, MAP, SYMBOLS), {
            "bss_start": BSS, "linker_end": END, "startup_zero_bytes": END - BSS,
        })

    def test_refuses_a_stale_map_or_missing_reservation(self):
        for candidate, error in (
            (MAP.replace(f"{END:#x}", f"{END + 4:#x}"), "disagree on _end"),
            (MAP.replace("0x200", "0x100"), "disagree on .dco_test"),
            (MAP.replace(".dco_test", ".dco_wrong"), "map reservation .dco_test"),
        ):
            with self.subTest(error=error):
                with self.assertRaisesRegex(ValueError, error):
                    startup_layout(self.report, candidate, SYMBOLS)

    def test_refuses_clear_range_over_initialized_data(self):
        self.report["loads"][0]["file_bytes"] += 1
        with self.assertRaisesRegex(ValueError, "zeroing overlaps initialized"):
            startup_layout(self.report, MAP, SYMBOLS)

    def test_refuses_a_slot_outside_the_startup_clear(self):
        bss = SLOT + 16
        with self.assertRaisesRegex(ValueError, "outside the startup zeroing"):
            startup_layout(self.report, MAP.replace(f"{BSS:#x}", f"{bss:#x}"),
                           SYMBOLS.replace(f"{BSS:08x}", f"{bss:08x}"))

    def test_requires_an_explicit_aligned_heap_worker_payload(self):
        self.assertEqual(worker_charge("worker:0x8000"), ("worker", 32768))
        for value in ("worker", "worker:default", "worker:0", "worker:9", ":8"):
            with self.subTest(value=value):
                with self.assertRaises(argparse.ArgumentTypeError):
                    worker_charge(value)


class MmuOffStartupTest(unittest.TestCase):
    def check_startup(self, flags=0x013fc3e1, symbols=BOOT_SYMBOLS):
        image = b"\0" * 20 + flags.to_bytes(4, "little")
        loads = [{"start": LOAD, "file_offset": 16, "file_bytes": 8}]
        return mmu_off_startup(image, loads, {"bss_start": BSS, "linker_end": END},
                               symbols)

    def test_explicit_off_and_zero_initialized_hooks(self):
        self.assertEqual(self.check_startup(), {
            "kos_init_flags": 0x013fc3e1, "mmu_off_at_startup": True,
        })

    def test_rejects_enabled_or_inherited_flags(self):
        with self.assertRaisesRegex(ValueError, "enable the MMU"):
            self.check_startup(0x013fc3e1 | KOS_INIT_MMU)
        with self.assertRaisesRegex(ValueError, "strong ___kos_init_flags"):
            self.check_startup(symbols=BOOT_SYMBOLS.replace(" R ", " V "))

    def test_rejects_wrong_flag_location_or_initialized_hook(self):
        with self.assertRaisesRegex(ValueError, "outside initialized PT_LOAD"):
            self.check_startup(symbols=BOOT_SYMBOLS.replace(f"{LOAD + 4:08x}",
                                                            f"{LOAD + 8:08x}"))
        with self.assertRaisesRegex(ValueError, "strong _arch_init_mmu_weak"):
            self.check_startup(symbols=BOOT_SYMBOLS.replace(" B _arch_init", " D _arch_init"))
        with self.assertRaisesRegex(ValueError, "outside the KOS startup clear"):
            self.check_startup(symbols=BOOT_SYMBOLS.replace(f"{BSS + 4:08x}", f"{END:08x}"))


class ReceiptInputTest(unittest.TestCase):
    def run_preflight(self, replace=None):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        root = Path(temp.name)
        elf = root / "game.elf"
        project = root / "overlays.json"
        link_map = root / "game.map"
        elf.write_bytes(resident_elf())
        project.write_text(json.dumps({
            "version": 1,
            "slots": [{"name": "fx", "profile": "p1", "base": FIXTURE_SLOT, "bytes": 32}],
            "members": [{"name": "effect", "slot": "fx", "elf": "effect.elf"}],
        }))
        (root / "effect.elf").write_bytes(member_elf(32))
        (root / "replacement.elf").write_bytes(member_elf(64))
        bss, end = BASE + 0x60, BASE + 0x200
        link_map.write_text(f"{bss:#x} __bss_start = .\n"
                            f".dco_fx {FIXTURE_SLOT:#x} 0x20\n"
                            f"{end:#x} _end = .\n")
        original_digest = hashlib.sha256(project.read_bytes()).hexdigest()

        # The checker subprocess has already completed when preflight calls nm.
        nm = root / "nm"
        replacements = {
            "project": (project, project.read_bytes().replace(b"effect.elf", b"replacement.elf")),
            "elf": (elf, elf.read_bytes() + b"\0"),
        }
        script = f"#!{sys.executable}\nfrom pathlib import Path\n"
        if replace:
            path, payload = replacements[replace]
            script += (f"new = Path({str(root / 'next')!r})\n"
                       f"new.write_bytes({payload!r})\nnew.replace({str(path)!r})\n")
        symbols = f"{bss:08x} B __bss_start\n{end:08x} B _end"
        script += f"print({symbols!r})\n"
        nm.write_text(script)
        nm.chmod(0o700)
        result = subprocess.run([
            sys.executable, "-B", str(Path(__file__).with_name("preflight.py")), str(elf),
            "--map", str(link_map), "--sdk", os.environ["DOTRDC_BUDGET_SDK"],
            "--nm", str(nm), "--overlay-project", str(project),
            "--heap-other-bytes", "4096", "--reserve-bytes", "32",
        ], capture_output=True, text=True, check=False)
        return result, original_digest

    def test_receipt_hashes_the_checked_project(self):
        result, digest = self.run_preflight()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)["stock_preflight"]["overlay_project_sha256"],
                         digest)

    def test_rejects_replaced_project_or_elf(self):
        for input_name, error in (("project", "overlay project changed"),
                                  ("elf", "resident ELF changed")):
            with self.subTest(input_name=input_name):
                result, _ = self.run_preflight(input_name)
                self.assertEqual(result.returncode, 1, result.stdout)
                self.assertIn(error, result.stderr)
                self.assertEqual(result.stdout, "")


if __name__ == "__main__":
    unittest.main()
