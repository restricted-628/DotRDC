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
