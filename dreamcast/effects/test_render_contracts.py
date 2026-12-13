import unittest

from . import practice_profile

from .shared_resident import C400_FTRV, OPENING_DRAW_IMPORTS, render_contracts, validate_opening_imports


def row(member, *names):
    return {"member": member, "imports": [{"name": n} for n in names]}


class RenderBoundary(unittest.TestCase):
    def test_flare_capture_does_not_hide_remaining_shots_or_packets(self):
        report = render_contracts([row("b010", "_dotr_battle_flare_draw", "_ExSortPrim"),
                                   row("b011", "_SzEffect_ModelShotTexture2")])
        self.assertEqual(set(report["members"]["b010"]), {"native_model_flare", "submit"})
        self.assertEqual(set(report["members"]["b011"]), {"model_shot"})

    def test_projection_work_cannot_be_used_as_general_ee_memory(self):
        good = "func_00205630(quad, (void *)SCRATCHPAD_ADDR, m, p, z)"
        practice_profile.validate_projection_workspace("draw", good)
        for bad in (good + "; next(SCRATCHPAD_ADDR)", good.replace("ADDR,", "ADDR + 8,"),
                    good.replace("00205630", "002075F0")):
            with self.assertRaises(ValueError):
                practice_profile.validate_projection_workspace("draw", bad)
        summary = render_contracts([row("b016", "_dotr_overlay_projection_work")])["member_counts"]
        self.assertEqual((summary["scratch_abi"], summary["native_projection_work"]), (0, 1))

    def test_native_terrain_has_no_packet_uv_or_order_table_dependency(self):
        rows = []
        for member, leaves in practice_profile.DRAW_IMPORTS.items():
            writer = practice_profile.draw_writer(member)
            names = [f"_dotr_practice_{writer}_{leaf}" for leaf in leaves]
            if member == "c540":
                names.append("_dotr_practice_flame_emit")
            if member in {"c538", "c540", "c601", "c603", "c604", "c605", "c615"}:
                names.append("_dotr_duel_effect_card_session")
            rows.append(row(member, *names))
        practice_profile.validate_imports(rows)
        for r in rows:
            for sym in ("_LkInitTex2", "_SzText_LoadRequest", "_SzText_GetItem",
                        "_SzText_GetReadyItem", "_SzText_LoadMerge", "_SzText_LoadFileEx"):
                r["imports"].append({"name": sym})
                with self.subTest(member=r["member"], symbol=sym), self.assertRaisesRegex(
                        ValueError, "legacy textures"):
                    practice_profile.validate_imports(rows)
                r["imports"].pop()
        # Unselected overlays can still require the ordinary duel assets.
        practice_profile.validate_imports(rows + [row("c620", "_LkInitTex2")])
        for r in (r for r in rows if practice_profile.draw_writer(r["member"]) in {"homing","seal"}):
            for sym in ("_ExSortPrim","_ExSetAnchor","_ExAssignTexture","_LkAssignUV"):
                r["imports"].append({"name":sym})
                with self.subTest(member=r["member"],symbol=sym), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows)
                r["imports"].pop()
        for r in (r for r in rows if practice_profile.draw_writer(r["member"]) == "field_glow"):
            for sym in ("_ExSortPrim", "_ExGetMyOT", "_ExAssignAlpha", "_Ex3d_RotTransPers"):
                r["imports"].append({"name": sym})
                with self.subTest(member=r["member"], symbol=sym), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows)
                r["imports"].pop()
        for r in (r for r in rows if practice_profile.draw_writer(r["member"]) == "flame"):
            for sym in ("_LkAssignUVST3", "_ExAssignTexture", "_ExSortPrim"):
                r["imports"].append({"name": sym})
                with self.subTest(member=r["member"], symbol=sym), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows)
                r["imports"].pop()
        motes = next(r for r in rows if r["member"] == "c523")
        for sym in ("_LkAssignFrameST",):
            motes["imports"].append({"name": sym})
            with self.subTest(symbol=sym), self.assertRaises(ValueError):
                practice_profile.validate_imports(rows)
            motes["imports"].pop()
        for r in (r for r in rows if practice_profile.draw_writer(r["member"]) == "afterimage"):
            for sym in ("_SzDuel_SetupCard", "_SzDuel_DrawCard", "_ExGetMyOT"):
                r["imports"].append({"name": sym})
                with self.subTest(member=r["member"], symbol=sym), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows)
                r["imports"].pop()
        for marker in (r for r in rows if practice_profile.draw_writer(r["member"]) == "marker"):
            saved = marker["imports"]
            for imports in ([], saved + [{"name": "_ExSortPrim"}], saved + [{"name": "_ExGetMyOT"}]):
                marker["imports"] = imports
                with self.subTest(member=marker["member"], imports=imports), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows)
            marker["imports"] = saved
        for effect in (r for r in rows if r["member"] in {"c514", "c531", "c532", "c611"}):
            forbidden = ["_ExSortPrim", "_ExAssignTexture", "_ExGetMyOT", "_LkAssignUVST", "_Ex3d_RotTransPers"]
            for sym in forbidden:
                effect["imports"].append({"name": sym})
                with self.subTest(member=effect["member"], symbol=sym), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows)
                effect["imports"].pop()
        card = next(r for r in rows if r["member"] == "c603")
        for symbol in ("_ExSortPrim", "_Ex3d_RotTransPersAuto", "_dotr_effect_scratchpad"):
            card["imports"].append({"name": symbol})
            with self.subTest(symbol=symbol), self.assertRaises(ValueError):
                practice_profile.validate_imports(rows)
            card["imports"].pop()
        for r in rows:
            if r["member"] not in {"c513", "c613"}:
                continue
            for forbidden in ("_LkAssignUVST", "_ExGetMyOT", "_ExSortPrim", "_ExSortPrim_Pipe"):
                r["imports"].append({"name": forbidden})
                with self.subTest(member=r["member"], symbol=forbidden), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows)
                r["imports"].pop()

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
