import unittest

from .shared_resident import C400_FTRV, OPENING_DRAW_IMPORTS, render_contracts, validate_opening_imports


def row(member, *names):
    return {"member": member, "imports": [{"name": n} for n in names]}


class RenderBoundary(unittest.TestCase):
    def test_typed_draw_does_not_cancel_a_packet_dependency(self):
        report = render_contracts([row("c603", "_dotr_practice_c603_quad", "_ExSortPrim",
                                       "_dotr_effect_scratchpad", "_ExSortPrim_Pipe"),
                                   row("c401", "_sceVu0TransMatrix")])
        self.assertEqual(report["member_counts"]["submit"], 1)
        self.assertEqual(report["members"]["c603"]["submit"], ["_ExSortPrim", "_ExSortPrim_Pipe"])
        self.assertEqual(report["members"]["c401"], {"native_vu0_named_math": ["_sceVu0TransMatrix"]})

    def test_opening_refuses_packet_submission_or_framebuffer_alias(self):
        for member, required in OPENING_DRAW_IMPORTS.items():
            good = required | ({C400_FTRV} if member == "c400" else set())
            validate_opening_imports([row(member, *good)])
            for forbidden in ("_ExSortPrim_Pipe", "_ExFrameBuffer2Texture_Pipe", "_RhBase_GetUserGsAddress"):
                with self.subTest(member=member, imported=forbidden), self.assertRaises(ValueError):
                    validate_opening_imports([row(member, *good, forbidden)])
