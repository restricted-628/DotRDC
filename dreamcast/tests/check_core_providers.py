"""Compiles, refreshes and both linkers must agree on the platform boundary."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from core_sources import ps2_sources, verify_core_providers


class Providers(unittest.TestCase):
    def test_shared_window_optimizes_resident_only(self):
        from compile_c import FLAGS, resident_flags
        before = FLAGS.copy()
        selected = resident_flags(FLAGS, True)
        self.assertEqual([f for f in selected if f.startswith("-O")], ["-Os"])
        self.assertIn("-ffp-contract=off", selected)
        self.assertIn("-fwrapv", selected)
        self.assertNotIn("-ffast-math", selected)
        self.assertEqual(resident_flags(FLAGS, False), before)
        self.assertEqual(FLAGS, before)

    def test_native(self):
        sources = ["src/core/main.c", "src/sdk/dreamcast/game_packets.c",
                   "src/sdk/dreamcast/vu0_vectors.c", "src/game/szgame.c"]
        verify_core_providers({"units": [{"source": src} for src in sources]})

    def test_reject_legacy_reports(self):
        for src in ("core/crt0.c", "sdk/newlib_2.c", "sdk/libdev.c", "sdk/libvu0_1.c",
                    "sdk/libmc.c", "sdk/libcdvd_2.c", "sdk/kernel_sif.c", "sdk/libgraph.c",
                    "movie/main.c", "movie/private/decoder.c", "sdk/libmpeg_2.c"):
            path = Path("src") / src
            with self.subTest(source=src):
                self.assertEqual(ps2_sources({path}), {path})
                for selected in (False, True):
                    with self.assertRaises(ValueError):
                        verify_core_providers({"tm2x_movie": selected, "units": [
                            {"source": str(path), "state": "object"}]})

    def test_no_disguised_paths(self):
        for src in ("src/game/../sdk/libdev.c", "/src/sdk/libdev.c"):
            with self.assertRaises(ValueError):
                verify_core_providers({"units": [{"source": src}]})


if __name__ == "__main__":
    unittest.main()
