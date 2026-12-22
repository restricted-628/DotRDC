#!/usr/bin/env python3
"""Exercise the data packer with generated payloads, never retail assets."""

import hashlib
import json
from pathlib import Path
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import pack_data_afs as afs


class Packaging(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.spec = self.root / "cooked.json"
        self.output = self.root / "staged"
        self.payload = bytes(range(256)) * 270
        (self.root / "asset.pvr").write_bytes(self.payload)
        digest = hashlib.sha256(self.payload).hexdigest()
        self.member = dict(file="asset.pvr", kind="compact-vq", bytes=len(self.payload),
                           sha256=digest, source_offset=32, source_bytes=128,
                           source_sha256="a" * 64)
        self.sources = sorted(afs.inventory().keys() - afs.OVERLAYS)

    def manifest(self, names, members=None):
        self.spec.write_text(json.dumps(dict(schema="dotrdc-data-afs-input-v1",
            archives=[dict(source=name, members=members or [self.member]) for name in names])))

    def test_complete_and_physical_table(self):
        self.assertEqual(len(self.sources), 14)
        self.manifest(self.sources, [self.member, self.member])
        receipt = afs.build(self.spec, self.output)
        self.assertTrue(receipt["complete"])
        for row in receipt["archives"]:
            raw = (self.output / row["path"].removeprefix("/cd/")).read_bytes()
            self.assertEqual(raw[:8], struct.pack("<4sI", b"AFS\0", 2))
            self.assertEqual(len(raw), row["bytes"])
            self.assertEqual(hashlib.sha256(raw).hexdigest(), row["sha256"])
            for i, member in enumerate(row["members"]):
                start, size = struct.unpack_from("<II", raw, 8 + 8 * i)
                self.assertEqual((start, size), (member["offset"], member["bytes"]))
                self.assertEqual(start % 2048, 0)
                self.assertEqual(raw[start:start + size], self.payload)
                self.assertFalse(any(raw[start + size:start + afs.align(size)]))

    def test_partial_explicit_only(self):
        self.manifest(["DATA/TEXSYS.MRG"])
        with self.assertRaises(ValueError):
            afs.build(self.spec, self.output)
        self.assertFalse(self.output.exists())
        self.assertFalse(afs.build(self.spec, self.output, partial=True)["complete"])
        with self.assertRaises(FileExistsError):
            afs.build(self.spec, self.output, partial=True)

    def test_malformed_manifest_and_bad_payload_leave_nothing(self):
        for names, updates in [
            (["DATA/BMODULE.MRG"], {}),
            (["DATA/TEXSYS.MRG"] * 2, {}),
            (["DATA/UNKNOWN.MRG"], {}),
            (["DATA/TEXSYS.MRG"], {"source_offset": 1_173_504}),
            (["DATA/TEXSYS.MRG"], {"bytes": len(self.payload) + 1}),
            (["DATA/TEXSYS.MRG"], {"bytes": len(self.payload) - 1}),
            (["DATA/TEXSYS.MRG"], {"sha256": "b" * 64}),
            (["DATA/TEXSYS.MRG"], {"file": "../asset.pvr"}),
        ]:
            with self.subTest(names=names, updates=updates):
                self.manifest(names, [dict(self.member, **updates)])
                with self.assertRaises(ValueError):
                    afs.build(self.spec, self.output, partial=True)
                self.assertFalse(self.output.exists())


if __name__ == "__main__":
    unittest.main()
