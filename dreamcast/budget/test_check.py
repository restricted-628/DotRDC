"""Host controls for the resident and fixed-slot admission checks."""
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

BASE = 0x8C010000
RAM_END = 0x8D000000
STACK = 65536
SLOT = BASE + 0x100    # Synthetic fixture addresses only.
IDENT = b"\x7fELF\x01\x01\x01" + bytes(9)
HEADER = struct.Struct("<16sHHIIIIIHHHHHH")
PROGRAM = struct.Struct("<8I")
SECTION = struct.Struct("<10I")
SYMBOL = struct.Struct("<IIIBBH")
CHECK = Path(__file__).with_name("check.py")


def member_elf(extent):
    return (HEADER.pack(IDENT, 2, 42, 1, SLOT, HEADER.size, 0, 9, HEADER.size,
                        PROGRAM.size, 1, 0, 0, 0)
            + PROGRAM.pack(1, 0x60, SLOT, SLOT, 4, extent, 5, 32)
            ).ljust(0x60, b"\0") + b"\x09\x00\x09\x00"


def resident_elf(*, heap=BASE + 0x200, slot_kind=8, slot_bytes=32,
                 slot_base=SLOT, alias=True, load_end=BASE + 0x50,
                 file_bytes=4, start=BASE):
    string_table = b"\0_end\0buffer\0buffer_alias\0"
    symbols = bytes(SYMBOL.size) + SYMBOL.pack(1, heap, 0, 0x10, 0, 0xFFF1)
    symbols += SYMBOL.pack(6, BASE + 4, 12, 0x11, 0, 2)
    if alias:
        symbols += SYMBOL.pack(13, BASE + 4, 12, 0x11, 0, 2)

    labels = b"\0.text\0.bss\0.data\0.dco_fx\0.symtab\0.strtab\0.shstrtab\0"
    image = bytearray(0x120)
    image[0x100:0x104] = b"\x09\x00\x09\x00"
    symbol_offset = len(image)
    image.extend(symbols)
    string_offset = len(image)
    image.extend(string_table)
    name_offset = len(image)
    image.extend(labels)
    section_offset = len(image)
    image.extend(bytes(SECTION.size))

    def section(label, kind, flags, address, offset, size, link=0, entsize=0):
        image.extend(SECTION.pack(labels.index(label), kind, flags, address,
                                  offset, size, link, 0, 1, entsize))

    section(b".text", 1, 6, BASE, 0x100, 4)
    section(b".bss", 8, 3, BASE + 4, 0x104, 12)
    section(b".data", 1, 3, BASE + 0x40, 0x110, 4)
    section(b".dco_fx", slot_kind, 3, slot_base, 0x110, slot_bytes)
    section(b".symtab", 2, 0, 0, symbol_offset, len(symbols), 6, SYMBOL.size)
    section(b".strtab", 3, 0, 0, string_offset, len(string_table))
    section(b".shstrtab", 3, 0, 0, name_offset, len(labels))

    HEADER.pack_into(image, 0, IDENT, 2, 42, 1, start, HEADER.size, section_offset,
                     9, HEADER.size, PROGRAM.size, 3, SECTION.size, 8, 7)
    PROGRAM.pack_into(image, HEADER.size, 1, 0x100, start, start, 4, 16, 5, 4)
    PROGRAM.pack_into(image, HEADER.size + PROGRAM.size, 1, 0x110, BASE + 0x40,
                      BASE + 0x40, file_bytes, load_end - (BASE + 0x40), 6, 4)
    # PT_TLS may describe bytes already in PT_LOAD.
    PROGRAM.pack_into(image, HEADER.size + 2 * PROGRAM.size, 7, 0x110,
                      BASE + 0x40, BASE + 0x40, 0, 1, 4, 1)
    return image


class BudgetTest(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.project = self.root / "overlays.json"
        self.project.write_text(json.dumps({
            "version": 1,
            "slots": [{"name": "fx", "profile": "p1", "base": SLOT, "bytes": 32}],
            "members": [{"name": "effect", "slot": "fx", "elf": "effect.elf"}],
        }))

    def run_check(self, image, *, heap=4096, reserve=32, stack=STACK,
                  use_project=True, members=False):
        elf = self.root / "game.elf"
        elf.write_bytes(image)
        args = [sys.executable, "-B", str(CHECK), str(elf), "--sdk",
                os.environ["DOTRDC_BUDGET_SDK"], "--heap-bytes", str(heap),
                "--reserve-bytes", str(reserve), "--stack-bytes", str(stack)]
        if use_project:
            args.extend(("--overlay-project", str(self.project)))
        if members:
            args.append("--check-members")
        result = subprocess.run(args, capture_output=True, text=True, check=False)
        return result, json.loads(result.stdout) if result.stdout else None

    def test_span_holes_aliases_and_noload_slot(self):
        for alias in (True, False):
            with self.subTest(alias=alias):
                run, report = self.run_check(resident_elf(alias=alias))
                self.assertEqual(run.returncode, 0, run.stderr or run.stdout)
                self.assertTrue(report["accepted"])
                self.assertEqual(report["load_span_bytes"], 0x50)
                self.assertEqual(report["loaded_bytes"], 32)
                self.assertEqual(report["initialized_bytes"], 8)
                self.assertEqual(report["zero_fill_bytes"], 24)
                self.assertEqual(report["load_gap_bytes"], 48)
                self.assertEqual(report["slot_reservation_bytes"], 32)
                self.assertEqual(report["after_load_before_heap_bytes"], 0x1B0)
                self.assertEqual(report["residual_bytes"], RAM_END - STACK - (BASE + 0x200)
                                 - 4096 - 32)

    def test_bounds_and_stack(self):
        run, report = self.run_check(resident_elf(load_end=RAM_END + 16))
        self.assertEqual(run.returncode, 1)
        self.assertEqual(report["stock_overage_bytes"], 16)
        self.assertIn("exceeds stock RAM", report["errors"][0])
        run, report = self.run_check(resident_elf(heap=RAM_END - STACK + 4))
        self.assertEqual(run.returncode, 1)
        self.assertIn("stack", report["errors"][0])
        run, report = self.run_check(resident_elf(heap=BASE + 0x40, slot_bytes=0),
                                     use_project=False)
        self.assertEqual(run.returncode, 1)
        self.assertIn("boundary", report["errors"][0])

    def test_heap_budget_alignment_and_strict_limit(self):
        capacity = RAM_END - STACK - (BASE + 0x204)
        run, report = self.run_check(resident_elf(heap=BASE + 0x201),
                                     heap=capacity - 1, reserve=0)
        self.assertEqual(run.returncode, 1)
        self.assertEqual(report["heap_start"], BASE + 0x204)
        self.assertEqual(report["aligned_heap_budget_bytes"], capacity)
        self.assertEqual(report["residual_bytes"], 0)

    def test_heap_symbol_above_sections_but_inside_load(self):
        run, report = self.run_check(resident_elf(load_end=BASE + 0x300))
        self.assertEqual(run.returncode, 1)
        self.assertIn("precedes the end of PT_LOAD", report["errors"][0])

    def test_slot_reservation_cannot_overlap_live_owners(self):
        for image in (resident_elf(slot_kind=1), resident_elf(slot_bytes=64),
                      resident_elf(slot_base=SLOT + 32), resident_elf(slot_base=BASE),
                      resident_elf(heap=SLOT + 16)):
            run, report = self.run_check(image)
            self.assertEqual(run.returncode, 1)
            self.assertFalse(report["accepted"])
        run, report = self.run_check(resident_elf(), use_project=False)
        self.assertEqual(run.returncode, 1)
        self.assertIn("declared P1 slots", report["errors"][0])
        run, report = self.run_check(resident_elf(load_end=BASE + 0x120,
                                                  file_bytes=0xE0))
        self.assertEqual(run.returncode, 1)
        self.assertIn("overlaps initialized PT_LOAD", report["errors"][0])

    def test_resident_without_any_slot(self):
        run, report = self.run_check(resident_elf(slot_bytes=0), use_project=False)
        self.assertEqual(run.returncode, 0, run.stderr or run.stdout)
        self.assertEqual(report["slot_reservation_bytes"], 0)

    def test_slot_cannot_use_platform_reservation(self):
        layout = json.loads(self.project.read_text())
        layout["slots"][0]["base"] = BASE - 32
        self.project.write_text(json.dumps(layout))
        run, report = self.run_check(resident_elf(slot_base=BASE - 32))
        self.assertEqual(run.returncode, 1)
        self.assertIn("below the stock load address", report["errors"][0])

    def test_member_extent_checks_bss_and_exact_capacity(self):
        for extent, expected_status in ((32, 0), (33, 1)):
            with self.subTest(extent=extent):
                (self.root / "effect.elf").write_bytes(member_elf(extent))
                run, report = self.run_check(resident_elf(), members=True)
                self.assertEqual(run.returncode, expected_status, run.stderr)
                if expected_status == 0:
                    self.assertEqual(report["members"][0]["extent_bytes"], 32)
                    self.assertEqual(report["members"][0]["slot_headroom_bytes"], 0)
                else:
                    self.assertIn("member effect: segment outside execution slot", run.stderr)

    def test_malformed_header_and_nonstock_base(self):
        run, _ = self.run_check(b"\x7fELF")
        self.assertEqual(run.returncode, 1)
        self.assertIn("truncated ELF header", run.stderr)
        run, report = self.run_check(resident_elf(start=BASE - 16))
        self.assertEqual(run.returncode, 1)
        self.assertIn("must start", report["errors"][0])


if __name__ == "__main__":
    unittest.main()
