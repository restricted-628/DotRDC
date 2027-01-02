"""Fast host regression tests. No game assets or cross compiler required."""
from hashlib import sha256
from pathlib import Path
import struct
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from dreamcast.core_sources import check_native_sources
from dreamcast.graphics.tools import field_edges
from xcast.check_native import check_elf, check_names


class NativeTests(unittest.TestCase):
    def test_battle_matchup(self):
        from xcast.battle_matrix import pair, prepare, report
        cards = [0, 156, 7]
        self.assertEqual(pair(cards, 0), (0, 156))
        self.assertEqual(pair(cards, 1), (156, 0))
        self.assertEqual(pair(cards, 2, 0), (7, 0))
        with self.assertRaises(ValueError):
            pair(cards, 0, 99)
        with TemporaryDirectory() as tmp:
            dest = Path(tmp) / "crush"
            prepare(9, 0, dest, cards, 7)
            main = (dest / "src/core/main.c").read_text()
            self.assertIn("SzDuel_AddUnit(1,3,4,7,0)", main)
            self.assertIn("battleLoadedStage == 9", main)
            self.assertIn("field = 9;", (dest / "src/duel/szduel_act.c").read_text())
        sample = ("Arena board actors=0,7 option=1 tutorial=0\n"
                  "BattleGate stage=9 model=0 frames=3 us=140000 late=1 max=80000\n"
                  "Arena tick=1980 step=18 stage=0 phase=17")
        self.assertEqual(report(9, 0, sample, cards, 7)["defender"], 7)
        with self.assertRaises(ValueError):
            report(9, 0, sample, cards)

    def test_battle_phase_timing(self):
        from xcast.battle_matrix import report
        sample = ("Arena board actors=0,156 option=1 tutorial=0\n"
                  "BattleGate stage=4 model=0 frames=3 us=140000 late=1 max=80000\n"
                  "BattlePhase id=4 frames=2 us=60000 late=0 max=30000\n"
                  "BattlePhase id=15 frames=1 us=80000 late=1 max=80000\n"
                  "Arena tick=1978 step=18 stage=0 phase=17")
        result = report(4, 0, sample, [0])
        self.assertFalse(result["meets_30fps"])
        self.assertEqual(result["phases"][1]["average_fps"], 12.5)
        self.assertNotIn("frames_below_29fps", result)
        budget = "\nBattleBudget below29="
        self.assertEqual(report(4, 0, sample + budget + "1", [0])["frames_below_29fps"], 1)
        for invalid in (sample + budget + "0", sample + budget + "4",
                        sample + (budget + "1") * 2,
                        sample.replace("id=15", "id=4"),
                        sample.replace("us=60000", "us=59000"),
                        sample.replace("late=0", "late=1"),
                        sample.replace("id=15", "id=300"),
                        sample.replace("BattlePhase id=4", "missing")):
            with self.assertRaises(ValueError):
                report(4, 0, invalid, [0])

    def test_battle_coverage(self):
        import csv
        from io import StringIO
        from xcast.battle_matrix import coverage
        good = ("Arena board actors=0,156 option=1 tutorial=0\n"
                "BattleGate stage=0 model=0 frames=300 us=10000000 late=0 max=33336\n"
                "Arena tick=1980 step=18 stage=0 phase=17")
        with TemporaryDirectory() as tmp:
            path = Path(tmp)
            (path / "0-0.log").write_text(good + "\nBattleBudget below29=0\n")
            (path / "1-0.log").write_text(good.replace("stage=0 model", "stage=1 model")
                                             .replace("late=0", "late=1"))
            (path / "2-0.log").write_text(good)  # wrong stage
            (path / "3-0.log").write_text("kernel panic")
            (path / "4-0.log").write_text(good.replace("stage=0 model", "stage=4 model")
                                             .replace("10000000", "10000100"))
            result = StringIO()
            self.assertEqual(coverage(path, [0], result),
                             dict(untested=5, incomplete=2, slow=2, passed=1))
            rows = list(csv.DictReader(StringIO(result.getvalue())))
            self.assertEqual(len(rows), 10)
            self.assertEqual(rows[0]["frames_below_29fps"], "0")
            self.assertEqual(rows[1]["frames_below_29fps"], "")

    def test_attack_camera_blank_keys(self):
        tools = Path(__file__).resolve().parents[1]/"dreamcast/graphics/tools"
        sys.path.insert(0, str(tools))
        try:
            from prepare_monster_events import camera
        finally:
            sys.path.pop(0)
        # A valid zero-valued first key, an empty interior record and a
        # last key. The other three channels must retain their own keys.
        first = bytes(16)
        last = struct.pack("<I3f", 4, 1, 2, 3)
        scalar = struct.pack("<If", 0, 1)
        payload = first + bytes(16) + last + first + scalar + scalar
        header = struct.pack("<4s3I8H", b"CMOT", 0, 32+len(payload), 5, 0,3, 6,1, 8,1, 9,1)
        cooked = camera(header + payload)
        self.assertEqual(struct.unpack_from("<8H", cooked, 16), (0,2, 4,1, 6,1, 7,1))
        self.assertEqual(cooked[32:], first + last + first + scalar + scalar)
        with self.assertRaises(ValueError):
            camera(header + first + last + last + payload[48:])

    def test_rigid_seams(self):
        tools = Path(__file__).resolve().parents[1]/"dreamcast/graphics/tools"
        sys.path.insert(0, str(tools))
        try:
            from prepare_battle_fields import arena_surface_tables, clusters
        finally:
            sys.path.pop(0)
        def row(material, x, joint=1):
            return struct.pack("<4H6h", material, 1, joint, 4096, 0, 1, 0, x, 2, 3)
        # Equal position across a material seam, equal shade at distinct
        # positions, and an initial FIPR row excluded from FTRV matches.
        skin = row(1,0) + row(1,0) + row(2,0) + row(2,1)
        meshes = {(-1, 7): skin, (4, 16): skin, (3, 8): skin, (7, 14): skin}
        # A triangle straddling two clusters must expand both bounds.
        rows = [(i, i, -i) for i in range(128)]
        boxes, ids = clusters(rows, [(0, 1, 127)])
        self.assertNotEqual(ids[0], ids[127])
        for i in (0, 1, 127):
            self.assertEqual(boxes[ids[i]], (0, 0, -127, 127, 127, 0))
        table = arena_surface_tables(meshes, {})
        self.assertIn("arena_position_0_7[] = {\n    0, 0, 1, 0,", table)
        self.assertIn("arena_shade_0_7[] = {\n    0, 1, 0, 1,", table)
        for stage, slot in [(0, 7), (3, 7), (3, 8), (7, 14), (9, 7)]:
            self.assertIn(f"[{stage}][{slot}] = {{ 4,", table)
        self.assertIn("[4][7]", table)
        self.assertIn("[4][16]", table)
        self.assertNotIn("[7][8]", table)
        meshes[7, 14] += row(2,0,2)
        with self.assertRaises(ValueError):
            arena_surface_tables(meshes, {})

    def test_arena_skin_runs(self):
        tools = Path(__file__).resolve().parents[1]/"dreamcast/graphics/tools"
        sys.path.insert(0, str(tools))
        try:
            from prepare_battle_fields import arena_skin_runs
        finally:
            sys.path.pop(0)
        nodes = b"".join(struct.pack("<iHH36x", 0, 0, j) for j in (1, 2))
        def row(joint, weight=4096):
            return struct.pack("<4H12x", 0, 1, joint, weight)
        data = b"".join(map(row, [1, 1, 2, 1, 1, 1]))
        self.assertEqual(arena_skin_runs(data, nodes, 6),
                         [[0, 0, 2], [10, 2, 1], [15, 3, 3]])
        for bad in (row(0), row(3), row(1, 2048), row(1)[:-1]):
            with self.assertRaises(ValueError):
                arena_skin_runs(bad, nodes, 1)

    def test_headers(self):
        with TemporaryDirectory() as folder:
            path = Path(folder) / 'sample'
            h = bytearray(52)
            h[:7] = b'\x7fELF\x01\x01\x01'
            struct.pack_into('<HH', h, 16, 1, 42)
            h[36] = 9
            path.write_bytes(h)
            check_elf(path, 1)
            with self.assertRaises(ValueError):
                check_elf(path, 2)
            for index, value in [(5, 2), (18, 8), (36, 1)]:
                bad = h.copy()
                bad[index] = value
                path.write_bytes(bad)
                with self.assertRaises(ValueError):
                    check_elf(path, 1)

    def test_retired_helpers(self):
        check_names(['_pvr_scene_finish_tracked', '_dotr_mat4_apply'], 'control')
        for name in ['_dotr_duel_field_card_extend_vram', '_RhVu1Start.constprop.2',
                     '_snd_flycast_pcm16_restart', '_snd_flycast_pcm16_pause',
                     '_sceGsSyncPath', '_screenState', '_kosdec_tm2x_open']:
            with self.assertRaises(ValueError):
                check_names([name], 'control')
        with TemporaryDirectory() as folder:
            root = Path(folder)
            path = root/'src/mod/example.c'
            path.parent.mkdir(parents=True)
            path.write_text('void effect(void) { SifCallRpc(); }')
            with self.assertRaises(ValueError):
                check_native_sources(root)

    def test_field_edges(self):
        # Independent spread table for x and y within each twiddled tile.
        def spread(v):
            return sum((4**i) for i in range(6) if v & (1 << i))

        raw = bytearray(struct.pack('<8192H', *range(8192)))
        expected = bytearray(raw)
        for x in range(64):
            start = 8192 + 4 * spread(x)
            dst = start + 2 * spread(28)
            src = start + 2 * spread(27)
            expected[dst:dst+2] = raw[src:src+2]
        field_edges.extend(raw)
        self.assertEqual(raw, expected)
        field_edges.extend(raw)
        self.assertEqual(raw, expected)
        with self.assertRaises(ValueError):
            field_edges.extend(raw[:-1])

    def test_field_source_and_ranges(self):
        with TemporaryDirectory() as folder:
            base = Path(folder)
            source = base/'files'/field_edges.NAME
            source.parent.mkdir(parents=True)
            data = bytes(range(256)) * 64
            source.write_bytes(data)
            out = base/'cook'
            out.mkdir()
            table = out/'duel_field_card_ranges.inc'
            def record(start, digest):
                return '{%d, 16384, 16384, {%s}}' % (start, ','.join(map(hex, digest)))
            for line in ['', record(1, sha256(data).digest()), record(0, bytes(32))]:
                table.write_text(line)
                with self.assertRaises(ValueError):
                    field_edges.prepare(base, out)
                self.assertFalse((out/'files'/field_edges.NAME).exists())
                self.assertEqual(table.read_text(), line)
            table.write_text(record(0, sha256(data).digest()))
            result = field_edges.prepare(base, out).read_bytes()
            self.assertEqual(source.read_bytes(), data)
            self.assertNotEqual(result, data)
            self.assertIn(', '.join(f'0x{v:02x}' for v in sha256(result).digest()), table.read_text())


if __name__ == '__main__':
    unittest.main()
