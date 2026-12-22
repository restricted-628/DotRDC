"""Compiles, refreshes and both linkers must agree on the platform boundary."""
from pathlib import Path
import sys
import unittest
from tempfile import TemporaryDirectory

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from core_sources import ps2_sources, pvr_archive, verify_core_providers


class Providers(unittest.TestCase):
    def test_split_pvr_requires_the_addon_archive(self):
        with TemporaryDirectory() as folder:
            sdk = Path(folder)
            self.assertIsNone(pvr_archive(sdk))
            (sdk / "addons/libPVR").mkdir(parents=True)
            with self.assertRaisesRegex(ValueError, "libPVR"):
                pvr_archive(sdk)
            lib = sdk / "addons/lib/dreamcast/libPVR.a"
            lib.parent.mkdir(parents=True)
            lib.touch()
            self.assertEqual(pvr_archive(sdk), lib.resolve())

    def test_resident_aliases(self):
        from resident_names import bindings
        table = bindings(Path(__file__).resolve().parents[2])
        self.assertEqual(table["func_001878E0"], "dotr_mat4_apply")
        self.assertEqual(table["func_00187B48"], "dotr_vec4_scale")
        for address in ("func_0017DA98", "func_0017BC80", "func_00187BC8"):
            self.assertNotIn(address, table)
        for address, name in (("00195070", "abs"), ("00198790", "memcpy"), ("00198948", "memset")):
            self.assertEqual(table["func_" + address], name)
        for name in table.values():
            self.assertNotRegex(name, r"^(?:i?_?sce|SCE)[A-Z_]")

    def test_renderer_release_checks_are_scoped(self):
        from native_components import renderer_flags
        for name in ("dreamcast/math/model_vertex.c",
                     "src/render/dotr_model_placement.c", "src/render/dotr_model_alpha.c",
                     "src/sdk/dreamcast/vu0_vectors.c"):
            self.assertEqual(renderer_flags(Path(name), True), ["-DNDEBUG"])
            self.assertEqual(renderer_flags(Path(name), False), [])
        for name in ("retained_model_draw", "battle_sprite", "picture_draw", "practice_c603"):
            path = Path(f"dreamcast/graphics/{name}.c")
            flags = ["-DNDEBUG", "-DDOTR_SHARED_PACKET_HELPERS"]
            if name != "retained_model_draw":
                flags.extend(("-O2", "-ffp-contract=off"))
            self.assertEqual(renderer_flags(path, True), flags)
            self.assertEqual(renderer_flags(path, False), [])
        for name in ("dreamcast/graphics/practice_opaque_stage.c", "dreamcast/storage/vram_read.c",
                     "dreamcast/tests/actor_work.c", "src/core/main.c", "src/mod/c400.c"):
            self.assertEqual(renderer_flags(Path(name), True), [])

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
        sources = ["src/core/main.c", "src/sdk/dreamcast/file_strings.c",
                   "src/sdk/dreamcast/vu0_vectors.c", "src/game/szgame.c"]
        verify_core_providers({"units": [{"source": src} for src in sources]})

    def test_reject_legacy_reports(self):
        for src in ("core/crt0.c", "sdk/newlib_2.c", "sdk/libdev.c", "sdk/libvu0_1.c",
                    "sdk/libmc.c", "sdk/libcdvd_2.c", "sdk/kernel_sif.c", "sdk/libgraph.c",
                    "movie/main.c", "movie/private/decoder.c", "sdk/libmpeg_2.c",
                    "render/rhvu1mac.c", "sdk/dreamcast/game_packets.c"):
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
