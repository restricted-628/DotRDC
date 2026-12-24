from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from . import practice_profile
from .build_practice_members import COMPACT_HELPERS, selected_member_flags
from .render_sites import check_progress, families

from .shared_resident import C400_FTRV, OPENING_DRAW_IMPORTS, render_contracts, validate_opening_imports


def row(member, *names):
    return {"member": member, "imports": [{"name": n} for n in names]}


class RenderBoundary(unittest.TestCase):
    def test_packet_writers_cannot_return_through_shared_helpers(self):
        from .shared_resident import check_native_symbols
        native = ["_dotr_mat4_apply", "_dotr_battle_particle_record"]
        for resident in (False, True):
            check_native_symbols(native, resident=resident)
            for name in ("_ExSortPrim", "_ExSortPrim_Pipe", "_PAINT_PIRM_G4",
                         "_PAINT_PIRM_GT4", "_PAINT_PIRM_LG2", "_Ex3d_RotTransPersAuto",
                         "_Ex3d_RotTransPersAutoCalcQ", "_dotr_overlay_projection_work",
                         "_RhBase_GetVifPacketArea", "_RhBase_SetVifPacketArea",
                         "_dotr_effect_scratchpad", "_dotr_mesh_project", "_dotr_b_mesh_corners",
                         "_dotr_b_mesh_emit", "_dotr_c_scene_emit",
                         "_dotr_b_mesh_point", "_dotr_b_mesh_points"):
                with self.subTest(resident=resident, name=name), self.assertRaisesRegex(
                        ValueError, name):
                    check_native_symbols(native + [name], resident=resident)

    def test_reject_stale_native_abi(self):
        from .shared_resident import check_native_symbols
        check_native_symbols(["_dotr_vec4_scale", "_dotr_f2i_sat", "_abs", "_scene"])
        check_native_symbols(["_dotr_sinf", "_dotr_cosf"], resident=True)
        with self.assertRaisesRegex(ValueError, "non-native"):
            check_native_symbols(["_func_001A6C60"], resident=True)
        for name in ("_scePrintf", "_sceVu0ApplyMatrix", "_isceSifDmaStat",
                     "__sceVu0ecossin", "_func_001A22C0", "_func_001A23B0",
                     "_func_001A6970", "_func_001A6C60", "_func_001A6A88", "_func_001A6898",
                     "__f_ulltof", "_func_001A2918", "_func_001A6C48", "_dotr_sinf", "_dotr_cosf"):
            with self.subTest(name=name), self.assertRaisesRegex(ValueError, "non-native"):
                check_native_symbols(["_dotr_mat4_apply", name])

    def test_sh4der_archive_is_bound_to_sdk_revision(self):
        with TemporaryDirectory() as tmp, patch.object(practice_profile, "ASSETS", {}):
            sdk = Path(tmp).resolve()
            archive = sdk / "addons/lib/dreamcast/libsh4der.a"
            archive.parent.mkdir(parents=True)
            archive.touch()
            with patch.object(practice_profile.subprocess, "check_output") as git, \
                    patch.object(practice_profile, "digest") as digest:
                for revision, expected in practice_profile.SH4DER_BY_SDK.items():
                    git.return_value = revision + "\n"
                    digest.return_value = expected
                    self.assertEqual(practice_profile.select(sdk, sdk), (archive, expected))
                    for other in (*practice_profile.SH4DER_BY_SDK, "unknown"):
                        git.return_value = other
                        # Different SDK commits can pin the same SH4DER bytes.
                        if practice_profile.SH4DER_BY_SDK.get(other) == expected:
                            self.assertEqual(practice_profile.select(sdk, sdk), (archive, expected))
                        else:
                            with self.assertRaisesRegex(ValueError, "SH4DER"):
                                practice_profile.select(sdk, sdk)

    def test_fixed_member_size_selection(self):
        selected = selected_member_flags(True)
        self.assertEqual(len(selected), 762)
        self.assertIn("c059", COMPACT_HELPERS)
        self.assertTrue(COMPACT_HELPERS.isdisjoint({"b131", "b238", "b351", "c015"}))
        self.assertEqual({m for m, flags in selected.items() if "-fno-partial-inlining" in flags},
                         COMPACT_HELPERS)
        for m in practice_profile.MEMBER_FLAGS:
            self.assertEqual([f for f in selected[m] if f != "-fno-partial-inlining"],
                             practice_profile.member_flags(m))
        probe = selected_member_flags(False, True)
        self.assertTrue(set(probe).isdisjoint(practice_profile.MAP_EFFECTS))
        self.assertIn("-DDOTR_C400_DIRECT_XY", probe["c400"])
        self.assertNotIn("-DDOTR_C400_DIRECT_XY", selected_member_flags(True)["c400"])

    def test_battle_size_profile_preserves_typed_variants(self):
        for m in practice_profile.MEMBER_FLAGS:
            if m.startswith("b"):
                flags = practice_profile.member_flags(m)
                self.assertEqual([f for f in flags if f.startswith("-O")], ["-Os"], m)
                self.assertNotIn("-ffast-math", flags)
                if m in practice_profile.B_MESH:
                    self.assertIn("-DDOTR_BATTLE_NATIVE_MESH", flags)

    def test_controller_size_profile_preserves_typed_variants(self):
        controllers = [m for m in practice_profile.MEMBER_FLAGS if m.startswith("c")]
        self.assertEqual(len(controllers), 73)  # opening and map selected separately
        for member in [*controllers, "m000"]:
            flags = practice_profile.member_flags(member)
            self.assertEqual([f for f in flags if f.startswith("-O")], ["-Os"], member)
            self.assertNotIn("-ffast-math", flags)
            for suffix in practice_profile.MEMBER_FLAGS[member]:
                define = f"-DDOTR_{member.upper()}_NATIVE" + (f"_{suffix}" if suffix else "")
                self.assertIn(define, flags)

    def test_map_members_hold_only_their_own_gate(self):
        rows = [row("c402", "_dotr_map_c402_mote"), row("c403", "_dotr_map_c403_wake"),
                row("c404", "_dotr_map_c404_glow")]
        practice_profile.validate_map_imports(rows)
        for bad in (rows[:2], rows + [row("b001", "_dotr_map_c402_mote")],
                    rows[:2] + [row("c404", "_dotr_map_c404_glow", "_ExSortPrim")]):
            with self.assertRaises(ValueError):
                practice_profile.validate_map_imports(bad)

    def test_family_review_keeps_whole_members_and_media(self):
        def draw(shape):
            return {"shape": shape, "relocations": {"_ExSortPrim": 1}}
        sites = {"b001": {"a": draw("first"), "b": draw("second")},
                 "b002": {"a": draw("first"), "setup": {"shape": "load", "relocations":
                          {"_SzEffect_ModelShotTexture2": 1, "_ExAssignFrameBuffer": 1}}},
                 "b003": {"b": draw("second")},
                 "b004": {"a": draw("first"), "d": draw("different")},
                 "b005": {"a": draw("first"), "copy": draw("first")},
                 "b006": {"u": draw(None)}, "b007": {"u": draw(None)},
                 "c000": {}}
        plans = families(sites)
        self.assertEqual(plans[0]["members"], ["b001", "b002", "b003"])
        self.assertEqual(plans[0]["media_and_capture"]["b002"],
                         ["_ExAssignFrameBuffer", "_SzEffect_ModelShotTexture2"])
        self.assertEqual(sorted(m for p in plans for m in p["members"]), sorted(sites)[:-1])
        self.assertTrue(all(len(p["members"]) == 1 for p in plans[1:]))
        self.assertEqual(plans, families(dict(reversed(sites.items()))))

    def test_progress_checks_identities_not_just_the_total(self):
        sites = {"b350": {"row": {"shape": None, "relocations": {"_dotr_battle_jitter_emit": 1}}},
                 "b197": {"emit": {"shape": None, "relocations": {"_ExSortPrim": 1}}},
                 "b737": {}, "b999": {}}
        states = {"b350": "complete", "b197": "open", "b737": "no-draw", "b999": "open-indirect"}
        check_progress(sites, states)
        for bad in (dict(states, b350="open", b197="complete"), dict(states, b737="open"),
                    dict(states, b197="no-draw"), dict(states, b888="complete")):
            with self.subTest(states=bad), self.assertRaises(ValueError):
                check_progress(sites, bad)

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

    def test_no_draw_entries_are_explicit_and_cannot_acquire_render_imports(self):
        names = {"b737": set(), "c000": set(), "c572": self.gravity_imports()}
        practice_profile.validate_no_draw(names)
        for member in names:
            with self.subTest(member=member):
                with self.assertRaises(ValueError):
                    practice_profile.validate_no_draw({k:v for k,v in names.items() if k != member})
                with self.assertRaises(ValueError):
                    practice_profile.validate_no_draw(dict(names, **{member:names[member] | {"_ExGetMyOT"}}))
        with self.assertRaises(ValueError):
            practice_profile.validate_no_draw(dict(names, c572=set()))

    @staticmethod
    def gravity_imports():
        return {"_SzEffect_GetTarget", "_SzEffect_SetBusyFlag2", "_SzDuel_CalcUnitPos",
                "_SzEffect_IsCardStandby2", "_SzEffect_GetCardPos2", "_SzEffect_SetCardPos2",
                "_SzEffect_IsModelStandby2", "_SzEffect_GetModelPos2", "_SzEffect_SetModelPos2",
                "_LkOBJ_TransitVector"}

    def test_native_terrain_has_no_packet_uv_or_order_table_dependency(self):
        rows = [row("b096", "_dotr_battle_particle_record")]
        rows.extend(row(m, "_dotr_battle_emitter") for m in practice_profile.EMITTERS)
        for m, leaves in practice_profile.ARC.items():
            extra = ["_dotr_battle_flare_draw"] if m in practice_profile.ARC_SHOTS else []
            rows.append(row(m, *("_dotr_arc_" + name for name in leaves), *extra))
        for m in practice_profile.SHOWERS:
            rows.append(row(m, "_dotr_fountain_lines", "_dotr_fountain_history", "_dotr_fountain_spot",
                            "_dotr_fountain_band", "_dotr_fountain_flash", "_dotr_fountain_trail"))
        for m in practice_profile.BEAMS:
            rows.append(row(m, "_dotr_fountain_lines", "_dotr_fountain_beam", "_dotr_fountain_history"))
        for m in practice_profile.FOUNTAINS:
            extra = () if m == "b489" else ("_dotr_fountain_sparks", "_dotr_fountain_spot")
            if m == "b545":
                extra = ("_dotr_fountain_history", "_dotr_fountain_spot")
            rows.append(row(m, "_dotr_fountain_lines", *extra))
        rows.extend(row(m, "_dotr_battle_orbit_quad", "_dotr_battle_orbit_cloud")
                    for m in practice_profile.ORBITS)
        rows.extend(row(m, "_dotr_battle_burst") for m in practice_profile.BURSTS)
        rows.append(row("b272", "_dotr_battle_sprite_record"))
        rows.extend(row(m, "_dotr_ripple_grid", "_dotr_ripple_sprite") for m in practice_profile.RIPPLES)
        rows.extend(row(m, "_dotr_battle_jitter_emit") for m in practice_profile.JITTER)
        for member, leaves in practice_profile.DRAW_IMPORTS.items():
            writer = practice_profile.draw_writer(member)
            names = [f"_dotr_practice_{writer}_{leaf}" for leaf in leaves]
            if member in practice_profile.CELL_CLOCKS:
                names.append(practice_profile.CELL_CLOCKS[member])
            if member == "c540":
                names.append("_dotr_practice_flame_emit")
            if member in {"c538", "c540", "c601", "c603", "c604", "c605", "c615"}:
                names.append("_dotr_duel_effect_card_session")
            rows.append(row(member, *names))
        for m in practice_profile.B_MESH | practice_profile.B_CONTROLLERS:
            names = ["_dotr_b_mesh_submit", "_dotr_mesh_prepare"]
            if m in practice_profile.B_SPRITES:
                names = ["_dotr_b_mesh_submit", "_dotr_b_mesh_samples", "_dotr_b_mesh_frame", "_dotr_b_mesh_tile"]
            if m in practice_profile.B_TRACKS:
                names = ["_dotr_b_mesh_submit", "_dotr_b_mesh_samples"]
                names.extend(n for n, group in practice_profile.B_TRACK_WRITERS.items() if m in group)
            if m in practice_profile.B_MODEL_SHOTS:
                names.append("_dotr_b_mesh_shot")
            if m in practice_profile.B_SHOT_POST:
                names.append("_dotr_b_mesh_post")
            if m in practice_profile.B_SHOT_FRAMES:
                names.append("_dotr_b_mesh_frame")
            if m in practice_profile.B_SHOT_TILES:
                names.append("_dotr_b_mesh_tile")
            if m in practice_profile.B_SCREEN_POINT:
                names.append("_dotr_b_mesh_samples")
            if m in practice_profile.B_SCREEN_CORNERS:
                names.append("_dotr_b_mesh_prepare_corners")
            if m in practice_profile.B_SCREEN_BACK:
                names.extend(("_dotr_b_mesh_group_begin", "_dotr_b_mesh_group_back"))
            if m in practice_profile.B_SCREEN_AT:
                names.extend(("_dotr_b_mesh_group_begin", "_dotr_b_mesh_group_at"))
            if m in practice_profile.B_SCREEN_BOTH or (m not in practice_profile.B_SCREEN_AT and
                    m in practice_profile.B_ORDERED_TRAILS | practice_profile.B_SCREEN_ORDERED):
                names.extend(("_dotr_b_mesh_group_begin", "_dotr_b_mesh_group_end"))
            if m=="b630":
                names.extend(("_dotr_b_mesh_samples","_dotr_b_mesh_prepare_corners"))
            if m in practice_profile.B_WAVES:
                names.append("_dotr_b_mesh_wave")
            if m in practice_profile.B_DEPTH:
                names.append("_dotr_b_mesh_depth")
            if m in practice_profile.B_FLARES:
                names.append("_dotr_battle_flare_draw")
            if m in practice_profile.B_CORNERS:
                names.append("_dotr_b_mesh_prepare_corners")
            rows.append(row(m, *names))
        for m in practice_profile.C_SCENES:
            r = next((entry for entry in rows if entry["member"] == m), None)
            if r is None:
                r = row(m)
                rows.append(r)
            for name, members in practice_profile.C_SCENE_WRITERS.items():
                if m in members:
                    r["imports"].append({"name": name})
            if m in practice_profile.C_TRAILS | {"c602", "c610"}:
                r["imports"].append({"name": "_dotr_duel_effect_card_session"})
        rows.extend((row("b737"), row("c000"), row("c572", *self.gravity_imports(), "_memcpy")))
        rows.extend((row("b057", "_dotr_fountain_lines", "_dotr_fountain_drift"),
                     row("b416", "_dotr_fountain_drift")))
        practice_profile.validate_imports(rows)
        for member, call, project, emit in (
            ("b003", "_dotr_b_mesh_draw", "_dotr_mesh_prepare", "_dotr_b_mesh_submit"),
            ("b006", "_dotr_b_mesh_draw_corners", "_dotr_b_mesh_prepare_corners", "_dotr_b_mesh_submit"),
            ("c017", "_dotr_c_scene_draw", "_dotr_mesh_prepare", "_dotr_c_scene_submit"),
        ):
            original = next(r for r in rows if r["member"] == member)
            names = {item["name"] for item in original["imports"]}
            self.assertTrue({project, emit} <= names)
            other = names - {project, emit}
            practice_profile.validate_imports(rows + [row(member, *other, call)])
            submit = "_dotr_b_mesh_submit" if member.startswith("b") else "_dotr_c_scene_submit"
            foreign = "_dotr_c_scene_submit" if member.startswith("b") else "_dotr_b_mesh_submit"
            practice_profile.validate_imports(rows + [row(member, *other, project, submit)])
            for invalid in (foreign, "_dotr_mesh_project", "_dotr_b_mesh_point", "_dotr_b_mesh_corners"):
                with self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows + [row(member, *names, invalid)])
            with self.assertRaises(ValueError):
                practice_profile.validate_imports(rows + [row(member, *other, call, "_ExSortPrim")])
        with self.assertRaises(ValueError):
            practice_profile.validate_imports(rows + [row("c017", "_dotr_b_mesh_draw")])
        # Retain all valid native imports: a single extra legacy helper
        # used to pass this check even with both kinds of draw in B117.
        for helper in ("_PAINT_PIRM_G4", "_PAINT_PIRM_GT4", "_PAINT_PIRM_LG2"):
            stale = [row("b117", *(i["name"] for i in r["imports"]), helper)
                     if r["member"] == "b117" else r for r in rows]
            with self.subTest(helper=helper), self.assertRaisesRegex(ValueError, "b117"):
                practice_profile.validate_imports(stale)
        for m in practice_profile.C_SCENES | practice_profile.B_MESH | practice_profile.B_CONTROLLERS:
            with self.subTest(member=m, missing=True), self.assertRaises(ValueError):
                practice_profile.validate_imports([r for r in rows if r["member"] != m])
            with self.subTest(member=m, legacy=True), self.assertRaises(ValueError):
                practice_profile.validate_imports(rows + [row(m, "_ExSortPrim")])
        for m in ("c006", "c015", "c020", "c022", "c026", "c027", "c030", "c031", "c034", "c051"):
            writers = ["_dotr_practice_" + m + "_" + leaf for leaf in practice_profile.DRAW_IMPORTS[m]]
            for legacy in ("_ExSortPrim", "_Ex3d_RotTransPersAuto", "_dotr_overlay_projection_work"):
                with self.assertRaises(ValueError):
                    practice_profile.validate_imports([r for r in rows if r["member"] != m] +
                                                      [row(m, *writers, legacy)])
        for m, leaves in practice_profile.ARC.items():
            writers = ["_dotr_arc_" + name for name in leaves]
            with self.subTest(member=m, wrong_shot=True), self.assertRaises(ValueError):
                wrong = [] if m in practice_profile.ARC_SHOTS else ["_dotr_battle_flare_draw"]
                practice_profile.validate_imports(rows + [row(m, *writers, *wrong)])
            if m in practice_profile.ARC_SHOTS:
                writers.append("_dotr_battle_flare_draw")
            for bad in (writers[1:], writers + ["_ExSortPrim"], writers + ["_SzText_LoadRequest"]):
                with self.subTest(member=m, bad=bad), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows + [row(m, *bad)])
        for m in practice_profile.DRIFTS:
            lines = ["_dotr_fountain_lines"] if m == "b057" else []
            for extra in ([], ["_dotr_fountain_drift", "_LkAssignUVST3"]):
                with self.subTest(member=m, extra=extra), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows + [row(m, *lines, *extra)])
        for m in practice_profile.FOUNTAINS + practice_profile.BEAMS + practice_profile.SHOWERS:
            writers = ["_dotr_fountain_lines"]
            if m in practice_profile.BEAMS:
                writers.extend(("_dotr_fountain_history", "_dotr_fountain_beam"))
            elif m in practice_profile.SHOWERS:
                writers.extend(("_dotr_fountain_history", "_dotr_fountain_spot", "_dotr_fountain_band",
                                "_dotr_fountain_flash", "_dotr_fountain_trail"))
            elif m == "b545":
                writers.extend(("_dotr_fountain_history", "_dotr_fountain_spot"))
            elif m != "b489":
                writers.extend(("_dotr_fountain_sparks", "_dotr_fountain_spot"))
            for sym in ("_ExGetMyOT", "_LkInitTexBtl", "_Ex3d_RotTransPers", "_ExSortPrim",
                        "_ExAssignFrameBuffer", "_dotr_overlay_projection_work", "_Ex3d_RotTransPersAutoCalcQ"):
                with self.subTest(member=m, symbol=sym), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows + [row(m, *writers, sym)])
            for missing in writers:
                with self.subTest(member=m, missing=missing), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows + [row(m, *(w for w in writers if w != missing))])
        with self.assertRaises(ValueError):
            practice_profile.validate_imports(rows + [row("b489", "_dotr_fountain_lines", "_dotr_fountain_spot")])
        for m in practice_profile.ORBITS:
            writers = ("_dotr_battle_orbit_quad", "_dotr_battle_orbit_cloud")
            for sym in ("_ExSortPrim", "_SzText_LoadRequest", "_RH2_DATA_IN2",
                        "_dotr_overlay_projection_work", "_Ex3d_RotTransPersAuto", "_G4_IN_RGBA",
                        "_G4_BOX_IN__", "_GT4_IN_RGBA", "_POLPAN_UVIN_", "_PAINT__GT4_SET_IN",
                        "_PAINT__G4_SET_IN"):
                with self.subTest(member=m, symbol=sym), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows + [row(m, *writers, sym)])
            for writer in writers:
                with self.subTest(member=m, only=writer), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows + [row(m, writer)])
        for m in practice_profile.BURSTS:
            for sym in ("_Ex3d_RotTransPersAuto", "_ExSortPrim", "_dotr_overlay_projection_work"):
                with self.subTest(member=m, symbol=sym), self.assertRaises(ValueError):
                    practice_profile.validate_imports(rows + [row(m, "_dotr_battle_burst", sym)])
            with self.assertRaises(ValueError):
                practice_profile.validate_imports(rows + [row(m)])
        with self.assertRaises(ValueError):
            practice_profile.validate_imports(rows + [row("b483", "_dotr_battle_burst")])
        for r in rows:
            if r["member"] == "b272":
                for sym in ("_ExSortPrim", "_RH2_DATA_IN2", "_dotr_overlay_projection_work"):
                    with self.assertRaises(ValueError):
                        practice_profile.validate_imports(rows + [row("b272", "_dotr_battle_sprite_record", sym)])
                continue
            if r["member"] in practice_profile.EMITTERS:
                for sym in ("_ExSortPrim", "_Ex3d_RotTransPers", "_LkInitTexBtl",
                            "_ShFx_isClip", "_dotr_overlay_projection_work"):
                    with self.subTest(member=r["member"], symbol=sym), self.assertRaises(ValueError):
                        practice_profile.validate_imports(rows + [row(r["member"], "_dotr_battle_emitter", sym)])
                continue
            if r["member"] in practice_profile.RIPPLES:
                for sym in ("_ExSortPrim", "_GRotTransPers_4", "_SzText_LoadRequest",
                            "_dotr_overlay_projection_work", "_Ex3d_RotTransPersAuto"):
                    with self.subTest(member=r["member"], symbol=sym), self.assertRaises(ValueError):
                        practice_profile.validate_imports(rows + [row(r["member"], *practice_profile.RIPPLE_IMPORTS, sym)])
                for sym in practice_profile.RIPPLE_IMPORTS:
                    with self.assertRaises(ValueError):
                        practice_profile.validate_imports(rows + [row(r["member"], sym)])
                continue
            if r["member"] in practice_profile.JITTER:
                for sym in ("_ExGetMyOT", "_ExAssignAlpha", "_SzText_LoadRequest",
                            "_Ex3d_RotTransPersAuto", "_dotr_overlay_projection_work"):
                    with self.subTest(member=r["member"], symbol=sym), self.assertRaises(ValueError):
                        practice_profile.validate_imports(rows + [row(r["member"], "_dotr_battle_jitter_emit", sym)])
                continue
            if r["member"] == "b096" or r["member"] in practice_profile.NO_DRAW:
                continue
            for sym in ("_LkInitTex2", "_SzText_LoadRequest", "_SzText_GetItem",
                        "_SzText_GetReadyItem", "_SzText_LoadMerge", "_SzText_LoadFileEx"):
                r["imports"].append({"name": sym})
                with self.subTest(member=r["member"], symbol=sym), self.assertRaisesRegex(
                        ValueError, "legacy textures"):
                    practice_profile.validate_imports(rows)
                r["imports"].pop()
        # A legacy replacement of a selected shot must not bypass the gate.
        with self.assertRaisesRegex(ValueError, "legacy textures"):
            practice_profile.validate_imports(rows + [row("b001", "_LkInitTex2")])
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
                                   row("c401", "_dotr_mat4_translate_copy")])
        self.assertEqual(report["member_counts"]["submit"], 1)
        self.assertEqual(report["members"]["c603"]["submit"], ["_ExSortPrim", "_ExSortPrim_Pipe"])
        self.assertEqual(report["members"]["c401"], {"native_vector_math": ["_dotr_mat4_translate_copy"]})

    def test_opening_refuses_packet_submission_or_framebuffer_alias(self):
        for member, required in OPENING_DRAW_IMPORTS.items():
            good = required | ({C400_FTRV} if member == "c400" else set())
            validate_opening_imports([row(member, *good)])
            for forbidden in ("_ExSortPrim_Pipe", "_ExFrameBuffer2Texture_Pipe", "_RhBase_GetUserGsAddress"):
                with self.subTest(member=member, imported=forbidden), self.assertRaises(ValueError):
                    validate_opening_imports([row(member, *good, forbidden)])
