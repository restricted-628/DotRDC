"""Build the admitted native components without putting private packs in Git."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from effects import overlay_sdk, practice_profile


def renderer_flags(path, release):
    """SH4ZAM checks are compiled into callers, not just its archive."""
    if not release:
        return []
    # Keep the replay bank's borrower/lifetime assertions in every profile.
    if path.as_posix() == "dreamcast/graphics/practice_opaque_stage.c":
        return []
    if path.parts[:2] == ("dreamcast", "graphics"):
        flags = ["-DNDEBUG", "-DDOTR_SHARED_PACKET_HELPERS"]
        if path.stem in ("battle_sprite", "practice_c603", "picture_draw"):
            flags.extend(("-O2", "-ffp-contract=off"))
        return flags
    if path.parts[:2] == ("dreamcast", "math") or path.as_posix() in (
            "src/render/dotr_model_placement.c", "src/render/dotr_model_alpha.c",
            "src/sdk/dreamcast/sh4_vectors.c"):
        return ["-DNDEBUG"]
    return []


GRAPHICS = ("shared_packets", "boot_card_room", "card_text", "card_frame", "card_commands",
            "gallery_texture", "title_assets", "picture_draw", "model_texture_motion",
            "title_draw", "title_rose_mesh", "title_rose_light", "title_rose_layers",
            "title_media", "title_room", "loading_draw", "loading_room",
            "duel_window_assets", "duel_window_media", "duel_window_icon",
            "duel_player_panel_draw", "duel_leader_base_draw",
            # The shared window roots card sessions and model flares even
            # outside Practice. Only a live draw scope can accept their work.
            "practice_afterimage", "battle_flare")
STORAGE = ("card_frame_io", "card_text_io", "model_range", "vram_read",
           "gallery_queue", "gallery_window", "title_io", "starter_portraits",
           "gallery_details", "gallery_reincarnation", "gallery_texture_source",
           "monster_viewer", "duel_hud_io")
MATH = ("model_draw_bounds", "model_palette", "model_point", "model_strip",
        "model_vertex", "practice_field_math", "practice_projection")


OPENING_GRAPHICS = (
    "campaign_choice_media", "campaign_cinema_bars", "campaign_cloud",
    "campaign_dialogue_media", "campaign_face_draw", "campaign_name_font",
    "campaign_name_media", "campaign_name_tiles", "campaign_narration", "campaign_opening",
    "campaign_opening_bounds", "campaign_opening_effects", "campaign_opening_world",
    "campaign_ribbon", "campaign_sparks", "campaign_stone_entry",
    "campaign_stone_scene", "campaign_stone_textures", "campaign_window_draw",
    "practice_actor_binding", "practice_assets", "practice_model_draw", "scene_models",
    "retained_field", "retained_model_draw",
)

OPENING_INPUTS_SHA256 = "1d6e30122a597fec8f12f4c64a7eef44c134b02c4735ee4a5139fda939ebe9dd"
STARTER_INPUTS_SHA256 = "e5f6a9d22f867b2c51892d5724ce1c45d2eaa74c9744ec9724f91409371936ce"
STARTER_GRAPHICS = ("campaign_starter_draw", "campaign_starter_media")


MAP_GRAPHICS = ("campaign_map_world", "campaign_map_hud", "campaign_map_fade", "campaign_map_present",
                "campaign_map_route", "campaign_map_effects")

PRACTICE_GRAPHICS = (
    "battle_flare_pvr", "battle_fields", "battle_room",
    "duel_card_cache", "duel_card_canvas", "duel_card_draw_pvr", "duel_field_card_media",
    "duel_hand_media", "duel_large_card_canvas", "duel_large_card_io", "duel_large_card_upload",
    "field_model_bounds", "practice_actor_frame", "practice_actor_game", "practice_actor_mesh",
    "practice_actor_slot", "practice_card_frame", "practice_entry", "practice_field_marks",
    "practice_field_preview", "practice_hud_frame", "practice_lesson", "practice_opaque_stage", "practice_scene_owner",
    "practice_model_shot", "practice_selection_tint", "practice_slot_inputs", "practice_stage_frame", "practice_stage_walls",
    "practice_world", "practice_world_frame", "viewer_slot", "viewer_room", "viewer_draw",
    "viewer_world", "deck_draw", "gallery_bank", "deck_world", "editor_board", "slot_room",
)
PRACTICE_INPUTS_SHA256 = "250f541a8ddc6f607555a47c6f2dde333c43ae1dd2878077f3cb3a82df122b29"


def deck_inputs(root, dest, disc_image, digest, disc):
    generated = []
    for suffix, name, expected in (
        ("font", "DECKFONT.PVR", "81f5fe77de56b4503d5ba89f7e86e9c6c80e6704786042618f0ae4499dc9310e"),
        ("portraits", "DECKFACE.PVR", "44f7998a9ff42e5ca576f54dd318058b634c68deb91bc39ae86a449025e04cfe"),
        ("slot", "SLOT.PVR", "943e2f616f74af104973528f619e5190bfa4a3c21f727f0ce7c562c40b51e22d"),
    ):
        tool = Path(f"dreamcast/graphics/tools/cook_deck_{suffix}.py")
        subprocess.run([sys.executable, "-B", tool, disc_image.resolve(strict=True),
                        dest / "UI"], cwd=root, check=True)
        path = "UI/" + name
        if digest(dest / path) != expected or disc.get(path, expected) != expected:
            raise ValueError(f"unexpected Deck Edit asset: {path}")
        disc[path] = expected
        generated.extend((tool, dest / path))
    generated.append(dest / "deck_faces.inc")
    generated.append(dest / "duel_portrait_rows.inc")
    return generated


def hand_inputs(bundle, dest, digest, disc):
    from graphics.tools import cook_hand_bases
    pack, header = cook_hand_bases.cook(bundle / "files/UI", dest)
    expected = "2f579d0c3cb34e1497432b2004cc101c520e06af9cafc10f30038de467296c18"
    if digest(pack) != expected or disc.get(cook_hand_bases.PATH, expected) != expected:
        raise ValueError("unexpected hand-card base textures")
    disc[cook_hand_bases.PATH] = expected
    crops = cook_hand_bases.cook_crops(bundle / "files/UI", dest)
    if [digest(p) for p in crops] != [
        "1b44fab62b24930b9cd609784866774b7c06caa8bd00d223dcb95d34b15b5b22",
        "9ce69deb452360ff145c879117bfdf5a12ff293e10717aa0d637c9c7438520fd",
        "0cd74c393da7aa6c52815f3edc7387f4751dd1f7cb65caffdaa6b8e14f44fa0f",
    ]:
        raise ValueError("unexpected hand frame crops")
    del disc["UI/CARDSKIN.PVR"]
    disc["UI/HANDSKIN.BIN"] = digest(crops[0])
    return [Path("dreamcast/graphics/tools/cook_hand_bases.py"), pack, header, *crops]


def field_inputs(bundle, dest, digest, disc):
    from graphics.tools import cook_field_faces as faces
    files = faces.cook(bundle, dest)
    if [digest(p) for p in files] != [
        "953fde2c1c0d58d9e4f5a7cd97b0edf7442e5fe2193a47c36227f1fc7ea36096",
        "f111cc268ca57138c4220351f03e9f475987f129cd78720def8848bdb6f496bc",
        "97cc23b6141dfa44a2fd1ec006f25d824f6b7c3a0f04dc17f33943d64defdd0e",
    ]:
        raise ValueError("unexpected field face records")
    del disc[faces.OLD]
    disc[faces.PATH] = digest(files[0])
    return [Path("dreamcast/graphics/tools/cook_field_faces.py"), *files]


def campaign_label_inputs(root, bundle, dest, digest, disc, executable, *, iso=False, guide=None):
    cooker = Path("dreamcast/graphics/tools/cook_campaign_speaker_names.py")
    start, name = "UI/CAMSTART.PVR", "UI/CAMLABEL.PVR"
    header = dest / "campaign_labels.inc"
    pack = dest / name
    expected = "4ab916f7115c352601203b71641ef9af1ac241dae84563a48df66337f666386a"
    guide = guide or bundle / "files/UI/DUELGUID.PVR"
    if not guide.is_file():
        raise ValueError("Opening needs UI/DUELGUID.PVR for Maple glyphs; supply --first-practice-assets or stage it in the opening bundle")
    if disc.get(start) != "1aedd7dd7eb454886b48a2a33a786297211687d0fe127bc69ca3f88704a9d87d" or name in disc:
        raise ValueError("unexpected campaign label selection")
    subprocess.run([sys.executable, "-B", cooker, executable.resolve(strict=True), header,
                    "--start", bundle / "files" / start, "--guide", guide.resolve(strict=True),
                    *(["--iso"] if iso else [])],
                   cwd=root, check=True)
    if (digest(pack) != expected or
            digest(header) != "672cdba9195f37bdc062f3a86da00b0a283743c9ea49153dbd95ffe06192c254"):
        raise ValueError("campaign labels differ from the verified textures")
    del disc[start]
    disc[name] = expected
    return [cooker, Path("dreamcast/graphics/tools/cook_campaign_dialogue_pages.py"), header, pack]


def selected_inputs(bundle, dest, digest, expected_hash, profile):
    manifest = bundle / "inputs.json"
    if digest(manifest) != expected_hash:
        raise ValueError(f"{profile} inputs do not match the selected manifest")
    expected = json.loads(manifest.read_text())
    admitted_manifest = dest / f"{profile}_inputs.json"
    shutil.copyfile(manifest, admitted_manifest)
    generated = [admitted_manifest]
    for name, sha256 in expected["headers"].items():
        source = bundle / "headers" / name
        if digest(source) != sha256:
            raise ValueError(f"{profile} header changed: {name}")
        shutil.copyfile(source, dest / name)
        generated.append(dest / name)
    for name, sha256 in expected["files"].items():
        if digest(bundle / "files" / name) != sha256:
            raise ValueError(f"{profile} disc file changed: {name}")
    return expected["files"], generated


def narration_catalog(sdk, bundle, dest, expected):
    """Re-index the pinned CAMNARR file without changing its disc layout."""
    pixels = (bundle / "files/UI/CAMNARR.PVR").read_bytes()
    if hashlib.sha256(pixels).hexdigest() != expected:
        raise ValueError("narration texture changed")
    with tempfile.TemporaryDirectory(dir=dest) as tmp:
        stage = Path(tmp)
        rows, start = [], 0
        # Plate zero spans two textures. Keep the existing ARGB1555 layout.
        for index, width in enumerate((256, 128, 256, 256, 512, 256), 1):
            end = start + width * 256 * 2
            leaf = f"surface{index}"
            (stage / leaf).write_bytes(pixels[start:end])
            rows.append(dict(id=index, kind="texture", layout=width, file=leaf))
            start = end
        recipe = stage / "narration_bank.json"
        recipe.write_text(json.dumps(rows))
        subprocess.run([sys.executable, "-B", sdk / "utils/kos-overlay/bank.py",
                        recipe, stage / "out"], check=True)
        if start != len(pixels) or (stage / "out/narration_bank.bin").read_bytes() != pixels:
            raise ValueError("narration bank must reproduce CAMNARR byte for byte")
        return shutil.copyfile(stage / "out/narration_bank.h", dest / "narration_bank.h")


def prepare_title_layout(root, tool, inputs, output, manifest_sha, header_sha):
    """Accept the original layout or its exact cooked header, never arbitrary C."""
    raw = inputs[0].read_bytes()
    identity = hashlib.sha256(raw).hexdigest()
    if identity == header_sha:
        output.write_bytes(raw)
        return "header"
    if identity != manifest_sha:
        raise ValueError(f"unapproved title layout: {inputs[0].name}")
    subprocess.run([sys.executable, "-B", tool, *inputs, output], cwd=root, check=True)
    if hashlib.sha256(output.read_bytes()).hexdigest() != header_sha:
        raise ValueError(f"unexpected cooked title layout: {output.name}")
    return "manifest"


def build(root, sdk, cc, dest, assets, direct, rose_assets, title_scene, sh4zam_headers,
          original_disc, *, vmu_picker=False, campaign_opening=None, first_practice=None,
          practice_effect_assets=None, retail_elf=None, campaign_map=False, compact_monsters=False,
          shared_media_executor=False, release_renderer=False, replay_trace=False, board_shadows=False,
          narration_bank=False, scene_banks=False):
    narration_bank = narration_bank or scene_banks
    if narration_bank and campaign_opening is None:
        raise ValueError("narration bank needs campaign opening assets")
    if compact_monsters and (first_practice is None or campaign_opening is None):
        raise ValueError("compact monsters require field actor pages")
    if campaign_map and (first_practice is None or campaign_opening is None):
        raise ValueError("campaign map needs the campaign and duel model archives")
    card_dir, atlas, title_chunks = (Path(part).resolve(strict=True) for part in assets)
    sdk = Path(sdk).resolve(strict=True)
    cooker = Path("dreamcast/graphics/tools/prepare_card_text.py")

    def digest(path):
        return hashlib.sha256(path.read_bytes()).hexdigest()

    chunk_hash = "e448c8473210de53c72c5f12b91c469c95dc3d38d75dab8f53c3eb28331004d4"
    if digest(title_chunks) != chunk_hash:
        raise ValueError("title descriptors do not match the approved chunk manifest")
    shutil.copyfile(title_chunks, dest / "title_chunks.h")
    card_text = dest / "files/UI/CARDTEXT.PVR" if vmu_picker else card_dir / "CARDTEXT.PVR"
    subprocess.run([sys.executable, "-B", cooker, card_dir, dest / "card_assets.generated.h",
                    "--frame-atlas", atlas, *(["--native-vmu", retail_elf, card_text] if vmu_picker else [])],
                   cwd=root, check=True)

    sources = [Path(f"dreamcast/{folder}/{stem}.c") for folder, names in
               (("graphics", GRAPHICS), ("storage", STORAGE), ("math", MATH))
               for stem in names]
    generated = [cooker]
    if vmu_picker:
        generated.extend((cooker.with_name("cook_vmu_card_text.py"), card_text))
    # Owner-authored art is a source input, not a file from the game disc.
    spiral_source = Path("dreamcast/graphics/assets/save-spiral.pvr")
    spiral_cooker = Path("dreamcast/graphics/tools/cook_save_spiral.py")
    spiral_header = dest / "save_spiral.generated.h"
    subprocess.run([sys.executable, "-B", spiral_cooker, spiral_source, spiral_header],
                   cwd=root, check=True)
    generated.extend((spiral_cooker, spiral_source, spiral_header))
    disc = {"UI/CARDTEXT.PVR": digest(card_text), "UI/CARDFRME.PVR": digest(atlas)}
    manifest, package = (Path(part).resolve(strict=True) for part in rose_assets)
    title, ranges, loading_layout, loading = (Path(part).resolve(strict=True) for part in title_scene)
    expected = (
        (package, "c3d71bc749c007dfd819a49228a3ea4b125211476e4df551ae6cec247a9ac788"),
        (title, "b26c3f03a87a8af445e13bd373137478087fd2997b38d6bcf2c946050ed92aad"),
        (ranges, "fe0bb629f8aab8e421967940a09321695654be02914446888fa158c28dd39c29"),
        (loading, "45f2c1253869130a3d4a89243b38159f3085473b63c7e4014db4c86a1b6be77f"),
    )
    for path, sha in expected:
        if digest(path) != sha:
            raise ValueError(f"unapproved title scene input: {path.name}")
    layouts = {}
    for name, inputs, output, manifest_sha, header_sha in (
        ("prepare_title_roses.py", [manifest], "title_roses.generated.h",
         "af77456652dc0884724fa0900a601c213e26637c2885f49eede8efeb99581752",
         "46344e6ea772688ee652dd87b6ccd3658ed3c11709892cb0b29cca4f382119fa"),
        ("prepare_loading.py", [loading_layout, loading], "loading.generated.h",
         "a701d87a3d3bbd487d5740b687a8602424cc889d8f2394f323735156b0f3b221",
         "e94faa2f063a76ca87b80fe9417612e594e9cf49d5c3c5d974eb4f3e67aedf1f"),
    ):
        prepare = Path("dreamcast/graphics/tools") / name
        layouts[output] = prepare_title_layout(root, prepare, inputs, dest / output, manifest_sha, header_sha)
        generated.append(prepare)
    draw = Path("dreamcast/graphics/tools/prepare_title_draw.py")
    subprocess.run([sys.executable, "-B", draw, title, dest / "title_draw.generated.h"], cwd=root, check=True)
    generated.append(draw)
    shutil.copyfile(ranges, dest / "title_rose_ranges.generated.h")
    panel_cooker = Path("dreamcast/graphics/tools/prepare_duel_panel_layout.py")
    panel_layout = dest / "duel_panel_layout.inc"
    subprocess.run([sys.executable, "-B", panel_cooker, original_disc.resolve(strict=True),
                    panel_layout], cwd=root, check=True)
    generated.append(panel_cooker)
    panel_layout_hash = digest(panel_layout)
    if panel_layout_hash != "142acd6917e7b509903caf8a37290b5b52c6d51c40225860b20dfef29c104f65":
        raise ValueError("duel panel layout does not match the authored NTSC-U table")
    guide_cooker = Path("dreamcast/graphics/tools/cook_duel_guide.py")
    guide_layouts = dest / "duel_guide"
    subprocess.run([sys.executable, "-B", guide_cooker, original_disc.resolve(strict=True),
                    guide_layouts], cwd=root, check=True)
    generated.extend((guide_cooker, Path("dreamcast/graphics/tools/cook_duel_panels.py")))
    for name, sha in (
        ("duel_guide_assets.inc", "a9607e8ca6c03ccd58de95454a7910b7b464a645a3f2e8e25decc12c90f86a99"),
        ("duel_guide_extent.inc", "08e0ab6488cc057c2cff4a923c660f2c4be635aff402fc4dfa6335f31e87c23f"),
        ("duel_guide_layout.inc", "514fd4e977b0dbfa16812d376909e97d30258fe1845ac4dd53562504541c0171"),
    ):
        source = guide_layouts / name
        if digest(source) != sha:
            raise ValueError(f"unapproved duel guide generated input: {name}")
        shutil.copyfile(source, dest / name)
    banner_cooker = Path("dreamcast/graphics/tools/cook_duel_banner_font.py")
    banner_inputs = dest / "duel_banner"
    subprocess.run([sys.executable, "-B", banner_cooker, original_disc.resolve(strict=True),
                    banner_inputs], cwd=root, check=True)
    maple_cooker = Path("dreamcast/graphics/tools/cook_maple_textures.py")
    subprocess.run([sys.executable, "-B", maple_cooker, dest], cwd=root, check=True)
    generated.extend((banner_cooker, maple_cooker, Path("dreamcast/graphics/tools/maple_art.py"),
                      Path("dreamcast/graphics/assets/vmu.png"),
                      Path("dreamcast/graphics/assets/maple-controller.png"),
                      dest / "save_vmu.generated.h"))
    if vmu_picker:
        picker_cooker = Path("dreamcast/graphics/tools/cook_vmu_picker_font.py")
        subprocess.run([sys.executable, "-B", picker_cooker, original_disc.resolve(strict=True),
                        dest], cwd=root, check=True)
        generated.extend((picker_cooker, dest / "vmu_picker_font.inc",
                          dest / "vmu_picker_pixels.generated.h"))
        sources.extend(Path("dreamcast/graphics") / (name + ".c")
                       for name in ("vmu_picker_draw", "vmu_picker_layout"))
    for name, sha in (
        ("duel_banner_font.inc", "6efa78a3c5a2e8d7ef23172c13f9f68c12515d5e9d53417523a1ad38ccbe428a"),
        ("duel_banner_layout.inc", "15bae794035d4551dbfa7fe2bd9b4e683139a149bce45c22ed144e6cf9b45e0f"),
    ):
        source = banner_inputs / name
        if digest(source) != sha:
            raise ValueError(f"unapproved duel banner generated input: {name}")
        shutil.copyfile(source, dest / name)
    # The selected first_practice bundle supplies DUELFONT.PVR.
    base_cooker = Path("dreamcast/graphics/tools/cook_duel_leader_base.py")
    base_inputs = dest / "duel_base"
    subprocess.run([sys.executable, "-B", base_cooker, original_disc.resolve(strict=True),
                    base_inputs], cwd=root, check=True)
    base_ranges = base_inputs / "duel_base_ranges.inc"
    base_ranges_hash = digest(base_ranges)
    if base_ranges_hash != "a301daa49d59c204042ef97554655a0ea108f0b7a8a2b720816a6671783aad83":
        raise ValueError("unapproved duel leader base ranges")
    shutil.copyfile(base_ranges, dest / base_ranges.name)
    generated.extend((base_cooker, Path("dreamcast/graphics/tools/cook_duel_card_skins.py"),
                      Path("dreamcast/graphics/tools/rh2_surface.py")))
    disc.update({
        "MODEL/TROSES.BIN": digest(package),
        "MODEL/TITLESTA.BIN": "4dc0c0bfbc76c502161500d4f75a6f38172e9d7d176e5b796b4660a2fa8f86a3",
        "UI/TITLE.PVR": digest(title),
        "UI/LOADING.PVR": digest(loading),
    })
    campaign_starter = campaign_opening is not None and practice_effect_assets is not None
    opening_sha = STARTER_INPUTS_SHA256 if campaign_starter else OPENING_INPUTS_SHA256
    if campaign_opening is not None:
        opening_disc, opening_headers = selected_inputs(campaign_opening.resolve(strict=True), dest,
            digest, opening_sha, "campaign_opening")
        generated.extend(campaign_label_inputs(root, campaign_opening.resolve(strict=True), dest, digest,
                                               opening_disc, retail_elf or original_disc, iso=retail_elf is None,
                                               guide=first_practice / "files/UI/DUELGUID.PVR" if first_practice else None))
        for name, sha256 in opening_disc.items():
            if name in disc and disc[name] != sha256:
                raise ValueError(f"campaign opening conflicts with selected disc file: {name}")
            disc[name] = sha256
        generated.extend(opening_headers)
        sources.extend(Path(f"dreamcast/graphics/{stem}.c") for stem in OPENING_GRAPHICS)
        sources.extend(Path(f"dreamcast/math/{stem}.c") for stem in ("c400_ftrv", "c401_ribbon_ftrv"))
        if campaign_starter:
            sources.extend(Path(f"dreamcast/graphics/{stem}.c") for stem in STARTER_GRAPHICS)
    if first_practice is not None:
        practice_disc, practice_headers = selected_inputs(first_practice.resolve(strict=True), dest,
            digest, PRACTICE_INPUTS_SHA256, "first_practice")
        for name, sha256 in practice_disc.items():
            if name in disc and disc[name] != sha256:
                raise ValueError(f"first practice conflicts with selected disc file: {name}")
            disc[name] = sha256
        generated.extend(practice_headers)
        from graphics.tools import field_edges
        field_pack = field_edges.prepare(first_practice, dest)
        disc[field_edges.NAME] = digest(field_pack)
        generated.extend([Path("dreamcast/graphics/tools/field_edges.py"), field_pack])
        generated.extend(deck_inputs(root, dest, original_disc, digest, disc))
        generated.extend(hand_inputs(first_practice, dest, digest, disc))
        generated.extend(field_inputs(first_practice, dest, digest, disc))
        # The archived preview header predates inline Maple prompts. Rebuild
        # it for both Practice selections, even without the overlay profile.
        generated.extend(practice_profile.lesson_header(root, dest, retail_elf or original_disc,
                                                        iso=retail_elf is None))
        generated.extend(practice_profile.hud_inputs(dest, disc))
        generated.append(Path("dreamcast/effects/practice_profile.py"))
        sources.extend(Path(f"dreamcast/graphics/{stem}.c") for stem in PRACTICE_GRAPHICS)
        if campaign_map:
            font_tool = Path("dreamcast/graphics/tools/cook_campaign_map_font.py")
            subprocess.run([sys.executable, "-B", font_tool, (retail_elf or original_disc).resolve(strict=True),
                            dest], cwd=root, check=True)
            font_sha = "87eeaffc1dbc07d3836f798bb4145308363d2ad62c2d2416a379ea1d6170a272"
            if digest(dest / "UI/MAPFONT.PVR") != font_sha or disc.get("UI/MAPFONT.PVR", font_sha) != font_sha:
                raise ValueError("unexpected campaign map font")
            disc["UI/MAPFONT.PVR"] = font_sha
            generated.extend((font_tool, dest / "campaign_map_font.inc", dest / "UI/MAPFONT.PVR"))
            face_tool = Path("dreamcast/graphics/tools/cook_map_faces.py")
            subprocess.run([sys.executable, "-B", face_tool, original_disc.resolve(strict=True),
                            dest], cwd=root, check=True)
            face_sha = "fb79c828489b5a42e34418d072016aa3f894dcdfb9c6873034165f7f9fb09d69"
            if digest(dest / "UI/MAPFACE.PVR") != face_sha or disc.get("UI/MAPFACE.PVR", face_sha) != face_sha:
                raise ValueError("unexpected campaign map portraits")
            disc["UI/MAPFACE.PVR"] = face_sha
            generated.extend((face_tool, dest / "campaign_map_faces.inc", dest / "UI/MAPFACE.PVR"))
            event_tool = Path("dreamcast/graphics/tools/cook_map_events.py")
            subprocess.run([sys.executable, "-B", event_tool, original_disc.resolve(strict=True),
                            dest], cwd=root, check=True)
            event_sha = "dbd30ce3bcf5964f0b2c2362c959d24af2b3bfee2eab634c5350ca380f4e3d97"
            if digest(dest / "UI/MAPEVENT.PVR") != event_sha or disc.get("UI/MAPEVENT.PVR", event_sha) != event_sha:
                raise ValueError("unexpected campaign map pictures")
            disc["UI/MAPEVENT.PVR"] = event_sha
            generated.extend((event_tool, dest / "campaign_map_events.inc", dest / "UI/MAPEVENT.PVR"))
            fx_tool = Path("dreamcast/graphics/tools/cook_map_effects.py")
            subprocess.run([sys.executable, "-B", fx_tool, original_disc.resolve(strict=True), dest],
                           cwd=root, check=True)
            fx_sha = "c11af2c9af9189b67ae709bbcbceb6df2ed0ee1832288aa34572e52379eb04ca"
            if digest(dest / "UI/MAPFX.PVR") != fx_sha or disc.get("UI/MAPFX.PVR", fx_sha) != fx_sha:
                raise ValueError("unexpected map effect textures")
            disc["UI/MAPFX.PVR"] = fx_sha
            generated.extend((fx_tool, dest / "campaign_map_fx.inc", dest / "UI/MAPFX.PVR"))
            sources.extend(Path(f"dreamcast/graphics/{stem}.c") for stem in MAP_GRAPHICS)
    # VMU save/load uses the SDK block codec even without compact actors.
    lz4 = sdk / "addons/lib/dreamcast/libLZ4.a"
    native_archives = {str(lz4): digest(lz4)}
    if narration_bank:
        generated.append(narration_catalog(sdk, campaign_opening, dest, disc["UI/CAMNARR.PVR"]))
        ovl = sdk / "addons/lib/dreamcast/libOVL.a"
        native_archives[str(ovl)] = digest(ovl)
    data_catalog = {}
    if campaign_opening is not None:
        from storage.tools.bind_afs_recipes import generate
        from storage.tools import cook_stage_camera
        files = {name: campaign_opening / "files" / name for name in opening_disc
                 if name.endswith(".AFS")}
        actor_plan = None
        field_actors = None
        if first_practice is not None:
            files.update({name: first_practice / "files" / name for name in practice_disc
                          if name.endswith(".AFS")})
            for scene in ("viewer_room", "duel_leaders", "battle_fields"):
                cooker = Path(f"dreamcast/graphics/tools/prepare_{scene}.py")
                table = dest / f"{scene}.inc"
                options = ["--campaign-map"] if campaign_map and scene == "battle_fields" else []
                if scene == "battle_fields" and compact_monsters:
                    converter = sdk / "utils/pvr-model-convert/pvr-model-convert"
                    options.extend(["--strip-converter", converter])
                    generated.extend(cooker.with_name(f) for f in (
                        "arena_strips.py", "rh0_compact.py", "cook_practice.py"))
                subprocess.run([sys.executable, "-B", cooker, original_disc.resolve(strict=True),
                                files["DATA/MODEL.AFS"], table, *options], cwd=root, check=True)
                generated.extend((cooker, table))
                if scene == "battle_fields":
                    generated.append(dest / "battle_surfaces.inc")
            battle_pack = dest / "files/UI/BATPAL.PVR"
            disc["UI/BATPAL.PVR"] = digest(battle_pack)
            generated.extend((dest / "battle_palette.inc", battle_pack))
            cooker = Path("dreamcast/graphics/tools/prepare_duel_actors.py")
            actor_plan = dest / "duel_actor_plan.inc"
            subprocess.run([sys.executable, "-B", cooker, original_disc.resolve(strict=True),
                            files["DATA/MONSTER.AFS"], dest / "practice_actor_plan.inc",
                            actor_plan, "--hud", campaign_opening / "files/UI/DUELHUD.PVR"],
                           cwd=root, check=True)
            from graphics.tools import cook_practice_palette
            pack = dest / "files" / cook_practice_palette.PATH
            disc[cook_practice_palette.PATH] = digest(pack)
            generated.extend((Path("dreamcast/graphics/tools/cook_practice_palette.py"),
                              Path("dreamcast/graphics/tools/cook_actor_atlas.py"),
                              dest / "practice_palette.inc", pack))
            generated.extend((cooker, actor_plan, Path("dreamcast/graphics/tools/cook_practice_actor_plan.py")))
            field_cooker = Path("dreamcast/graphics/tools/prepare_field_actors.py")
            field_actors = dest / "field_actors.json"
            subprocess.run([sys.executable, "-B", field_cooker, original_disc.resolve(strict=True),
                            files["DATA/MONSTER.AFS"], field_actors], cwd=root, check=True)
            generated.extend((field_cooker, field_actors, dest / "actor_cues.inc",
                              Path("dreamcast/storage/tools/field_actor_pages.py"),
                              Path("dreamcast/graphics/tools/prepare_monster_events.py")))
        camera = cook_stage_camera.cook(original_disc, dest, field_actors is not None)
        if disc.get(cook_stage_camera.PATH, cook_stage_camera.ARCHIVE) != cook_stage_camera.ARCHIVE:
            raise ValueError("conflicting battle camera input")
        files[cook_stage_camera.PATH] = camera
        disc[cook_stage_camera.PATH] = digest(camera)
        generated.extend((Path("dreamcast/storage/tools/cook_stage_camera.py"),
                          Path("dreamcast/storage/tools/pack_data_afs.py"), camera))
        bindings, data_catalog = generate(root, dest, files, actor_plan=actor_plan, field_actors=field_actors,
                                          compact_sdk=sdk if compact_monsters else None,
                                          arena_strips=compact_monsters, field_sdk=sdk)
        disc["DATA/MODEL.AFS"] = digest(dest / "files/DATA/MODEL.AFS")
        generated.extend(Path("dreamcast/graphics/tools") / name for name in (
            "cook_model_cache.c", "prepare_field_caches.py", "prepare_practice_assets.py"))
        if compact_monsters:
            from storage.tools import board_vq
            board = board_vq.cook(sdk, dest, dest, dest)
            disc[board_vq.PATH] = digest(board)
            generated.extend((board, dest/"board_vq.inc", dest/"board-vq.json"))
            disc["DATA/MONSTER.AFS"] = digest(dest / "files/DATA/MONSTER.AFS")
            generated.extend(Path("dreamcast") / p for p in (
                "storage/tools/board_vq.py", "storage/tools/board_vq.c", "storage/tools/board_surfaces.c",
                "storage/tools/compact_monsters.py", "storage/tools/actor_strips.py", "storage/tools/board_lod.py",
                "storage/tools/actor_vq.c", "graphics/actor_block.h"))
        if field_actors is not None:
            from storage.tools.field_actor_pages import PATH as actor_path
            disc[actor_path] = digest(dest / "files" / actor_path)
        generated.extend([*bindings, root/"dreamcast/storage/tools/bind_afs_recipes.py"])
        sources.append(Path("dreamcast/storage/data_afs.c"))
    if practice_effect_assets is not None:
        if first_practice is None or retail_elf is None:
            raise ValueError("Practice effect assets require the selected Practice bundle and ELF")
        sh4der, sh4der_hash = practice_profile.select(practice_effect_assets, sdk)
        pool = Path("dreamcast/graphics/tools/cook_battle_pool.py")
        subprocess.run([sys.executable, "-B", pool, original_disc.resolve(strict=True), dest],
                       cwd=root, check=True)
        for key, sha in {
            "UI/BATPOOL.PVR": "44d89d012174bfc54724c289b1d787fb74a6a821d2dbecd441bc24ceebc0271d",
            "UI/BATSMOKE.PVR": "c0e40a88363aa071438aa8bde923548e6bd33454626f3f66c48c882ea6757346",
            "UI/BATDARK.PVR": "34e20575ddcc2dc437184b3a6027aa62518ef947d37d424d2de9b9eee0acae42",
            "UI/BATRISE.PVR": "a462ba60c029cce9d0ca7b787c65a09689dc1784bb5840aacda8668cc45ea8fa",
            "UI/BATRING.PVR": "6540ee1a30273b309b3de76cc79ad507c37f5c7f8cfa3c53ac8c24af12d097a5",
            "UI/BATBLM0.PVR": "aabf0d570888e3f5f10dfa26872a937f22d892da13fab1586aa8009a28c6e66d",
            "UI/BATBLM1.PVR": "44d54a85d0dbb388bfdc00b974eab0a7016f82feaa0e272edecc929d4c16e14d",
            "UI/BATRIP.PVR": "02073034814170a648bd9f7a603cf13b899cec4e6d1160dc1f7c3e9dd8f5ab15",
            "UI/BATSWAY.PVR": "2382f846dfc8f738223ef0ed4d31c76befc2a73714f1616260b882ccd3940e38",
            "UI/BATORBIT.PVR": "bfa222fd0f716337bc8875231865a64290a3a3d7c0cf2ab0e18c5aee96d155c1",
            "UI/BATRAD.PVR": "f7ffa94c8dd9f0c0eb927b4cb32079645b23aa01db6ed2084df4d1bfbbc3d267",
            "UI/BATBOLT.PVR": "cf4c4f7df444802d916ebc78c1f8ea5915a63db3a250e26ba195479a571c539d",
            "UI/BATCOL.PVR": "70411066eb2d80aa6470ad5ffc867bc41b2ae2b71e9be09fff16f9c89a3723e7",
            "UI/BATMESH.PVR": "7cd6ed33b8f4fbc240a9d57bb3284d9005488b9424f77796902c45a557238bbc",
            "UI/CEFFECT.PVR": "28844c1e47770f709dbe353a4016087d20e2ac247771cb0be4a3fe92276af686",
            "UI/CRAIN.PVR": "53496fdcf1bf390aec4df9f9300dc1a0ea10e0bcbbbadf154cc0bdaed5d1b510",
            "UI/BATARC.PVR": "b97c05340cdd33980940d4c6135168d9af03d64ef01dd33a38687600a887b7f3",
            "UI/BATSHOW.PVR": "ecb72777aee83ff675dfe99748c7780c765a95a05bb21c3dcc942893b4eb62fc",
            "UI/BATBEAM.PVR": "5bbc807c9b08feb32fd6b8a4a0b7ffc0a6bb60cfd6f18dbf3f152561abe196c7",
            "UI/BATLINE.PVR": "be80d2b6f7a4f242d91ba7b976fca15cdd5f076a84d99c98b29c0316a8910748",
            "UI/BATDRIFT.PVR": "3a4463db74b99a197e79abb6584726613d8505d03b397dc91a92cd3d8e4553f7",
            "UI/BATBURST.PVR": "2763327dbd941cd336152d3134afbb8d5f4d2372a76a7479f4ff01a9a991c280",
        }.items():
            if digest(dest / key) != sha or disc.get(key, sha) != sha:
                raise ValueError(f"battle particle cells changed: {key}")
            disc[key] = sha
            generated.append(dest / key)
        generated.extend((pool, pool.with_name("cook_battle_textures.py"), root / "config/modules.tsv",
                          pool.with_name("cook_b540_trail.py"),
                          pool.with_name("cook_c_scene.py"), pool.with_name("cook_c_effect_sheets.py"),
                          root / "dreamcast/graphics/battle_c_scene.inc",
                          root / "dreamcast/graphics/c_scene_ranges.inc",
                          pool.with_name("cook_b_mesh.py"), root / "dreamcast/graphics/b_mesh_ranges.inc",
                          root / "include/dreamcast/c_scene_draw.h", root / "include/dreamcast/c_mesh.h",
                          root / "dreamcast/graphics/battle_emitter.inc", root / "include/dreamcast/battle_emitter.h",
                          root / "dreamcast/graphics/battle_orbit.inc", root / "include/dreamcast/battle_orbit.h",
                          root / "dreamcast/graphics/battle_arc.inc",
                          root / "include/dreamcast/battle_arc.h",
                          root / "dreamcast/graphics/battle_shower.inc",
                          root / "dreamcast/graphics/battle_fountain.inc", root / "include/dreamcast/battle_fountain.h",
                          root / "dreamcast/graphics/battle_burst.inc", root / "include/dreamcast/battle_burst.h",
                          root / "dreamcast/graphics/battle_billboard.inc", root / "include/dreamcast/battle_sprite.h",
                          root / "dreamcast/graphics/battle_jitter.inc", root / "include/dreamcast/battle_jitter.h",
                          root / "dreamcast/graphics/battle_ripple.inc", root / "include/dreamcast/battle_ripple.h"))
        native_archives[str(sh4der)] = sh4der_hash
        sources.append(Path("dreamcast/graphics/battle_sea.c"))
        sources.append(Path("dreamcast/graphics/battle_sea_pass.c"))
        sources.append(Path("dreamcast/graphics/battle_world.c"))
        sources.append(Path("dreamcast/graphics/battle_shadow.c"))
        for name, sha256 in practice_profile.ASSETS.items():
            if name in disc and disc[name] != sha256:
                raise ValueError(f"Practice effects conflict with selected disc file: {name}")
            disc[name] = sha256
        sources.extend(Path(f"dreamcast/graphics/{stem}.c") for stem in practice_profile.GRAPHICS)
    if scene_banks:
        from graphics.tools.scene_banks import generate as bank_catalogs
        generated.extend((Path("dreamcast/graphics/tools/scene_banks.py"),
                          bank_catalogs(sdk, campaign_opening, title, dest, disc, campaign_map,
                                        practice_effect_assets)))
        sources.append(Path("dreamcast/graphics/scene_bank.c"))
    overlay = overlay_sdk.addon(sdk)
    flags = ["-ml", "-m4-single", "-std=gnu17", "-Os", "-ffreestanding",
             "-ffunction-sections", "-fdata-sections", "-fno-strict-aliasing",
             "-D_arch_dreamcast", "-DDOTR_DREAMCAST", "-DDOTR_DREAMCAST_GAME"]
    if compact_monsters:
        from storage.tools import compact_index
        generated.extend(compact_index.emit(dest))
        generated.append(root/"dreamcast/storage/tools/compact_index.py")
        flags.extend(["-DDOTR_COMPACT_INDEX", "-I"+str(dest/"compact-index")])
    if data_catalog:
        flags.extend(["-DDOTR_DATA_AFS", "-I"+str(dest/"afs-recipes"),
                      "-I"+str(sdk/"addons/libKOSdec/libAFS/include")])
        if "DATA/MONSTER.AFS" in data_catalog:
            flags.append("-DDOTR_AFS_VIEWER_RECIPE")
        if first_practice is not None:
            flags.append("-DDOTR_AFS_DUEL_LEADERS")
    for d in (root / "include", root / "dreamcast/graphics", root / "dreamcast/storage", root / "dreamcast/math",
              sdk / "include", sdk / "addons/include", sdk / "kernel/arch/dreamcast/include",
              overlay, dest):
        flags.append("-I" + str(d))
    sdk_inputs = {}
    # Most SH4ZAM code is inline. Changing a submodule checkout need not
    # change KOS HEAD or the archive, so verify these inputs at link too.
    for folder in {(sdk / "addons/include/sh4zam").resolve(),
                   (sh4zam_headers / "sh4zam").resolve()}:
        for header in sorted(folder.rglob("*.h")):
            key = header.relative_to(sdk) if header.is_relative_to(sdk) else header
            sdk_inputs[str(key)] = digest(header)
    sdk_inputs["addons/include/lz4.h"] = digest(sdk / "addons/include/lz4.h")
    if scene_banks:
        flags.append("-DDOTR_SCENE_BANKS")
        if practice_effect_assets is not None:
            flags.append("-DDOTR_DUEL_BANKS")
    if narration_bank:
        flags.append("-DDOTR_NARRATION_BANK")
        for item in ("addons/include/kos/ovl_bank.h", "utils/kos-overlay/bank.py"):
            sdk_inputs[item] = digest(sdk / item)
    if shared_media_executor:
        for header in ("addons/include/kos/lz4_block_service.h", "include/kos/fiber_service.h"):
            sdk_inputs[header] = digest(sdk / header)
    lod_members = 0
    if compact_monsters:
        lod_members = sum("lod" in item for item in
                          json.loads((dest/"compact-monsters.json").read_text()).values())
        print(f"Board LOD: {lod_members} reduced polygon members", flush=True)
        flags.append("-DDOTR_BOARD_VQ")
        sdk_inputs["utils/pvr-model-convert/pvr-model-convert"] = digest(converter)
        for name in ("libVQ/vq.c", "libVQ/vq.h", "libVQ/vq_metric.h", "libVQ/vq_encode.h",
                     "libLZ4/upstream/lib/lz4.c", "libLZ4/upstream/lib/lz4hc.c",
                     "libLZ4/upstream/lib/lz4hc.h"):
            sdk_inputs["addons/"+name] = digest(sdk / "addons" / name)
    actor_work = None
    if first_practice is not None:
        flags.append("-DDOTR_DUEL_PORTRAIT_ROWS")
        work_header = "kernel/arch/dreamcast/include/dc/pvr_chunk_work.h"
        actor_work = "packed-joint-spans"
        if (sdk / work_header).is_file():
            sdk_inputs[work_header] = digest(sdk / work_header)
            actor_work = "compact-joint-spans"
    native_textures = bool(release_renderer and campaign_map and practice_effect_assets
                           and first_practice and campaign_opening)
    objects = []
    for path in sources:
        name = f"dotr_native_{path.stem}.o"
        select = ["-DDOTR_COMPARE_STAGED_CARD_ATLAS=1"] if not direct and path.stem == "boot_card_room" else []
        if campaign_map and path.stem in ("campaign_window_draw", "duel_player_panel_draw", "scene_models", *MAP_GRAPHICS):
            select.append("-DDOTR_DREAMCAST_CAMPAIGN_MAP")
        if vmu_picker and path.stem == "boot_card_room":
            select.append("-DDOTR_DC_VMU_FILE_PICKER")
        if path.stem == "practice_actor_binding" and actor_work == "compact-joint-spans":
            select.append("-DDOTR_COMPACT_JOINT_SPANS")
        if shared_media_executor and path.stem == "practice_actor_slot":
            select.append("-DDOTR_DC_SHARED_MEDIA_EXECUTOR")
        if path.stem == "battle_flare":
            select.append("-ffp-contract=off")
        if path.parts[:2] == ("dreamcast", "math") or path.stem in (
                "card_frame", "battle_sea", "battle_sea_pass", "battle_world", "battle_shadow"):
            select.extend(("-ffp-contract=off", "-isystem", str(sh4zam_headers.resolve())))
        if path.stem in ("model_draw_bounds", "model_palette", "practice_model_draw"):
            select.append("-DDOTR_DC_SHZ_GEOMETRY")
        # Hoist invariant draw choices out of the weighted skin loop.
        if path == Path("dreamcast/graphics/retained_model_draw.c"):
            select.append("-O3")
        elif path in (Path("dreamcast/math/model_point.c"), Path("dreamcast/math/model_vertex.c"),
                      Path("dreamcast/graphics/battle_sea.c"), Path("dreamcast/graphics/retained_field.c"),
                      Path("dreamcast/graphics/scene_models.c"), Path("dreamcast/graphics/battle_pool.c")):
            select.append("-O2")
        if path.stem == "card_frame":
            select.append("-DDOTR_SAVE_SPIRAL_ATLAS")
        if path.stem in (*PRACTICE_GRAPHICS, *MAP_GRAPHICS):
            select.extend(("-DDOTR_DREAMCAST_FIRST_PRACTICE", "-ffp-contract=off",
                           "-isystem", str(sh4zam_headers.resolve())))
        # HOMING and SEALS change the shared window owner's layout. All
        # consumers (including the campaign instance) need the same flags.
        if practice_effect_assets is not None and path.stem in (
                "duel_window_media", "campaign_opening_world", *MAP_GRAPHICS,
                "battle_world", "battle_shadow",
                *PRACTICE_GRAPHICS, *practice_profile.GRAPHICS):
            select.append("-DDOTR_DREAMCAST_BATTLE_WORLD")
            select.extend(practice_profile.RESIDENT_FLAGS)
            if path.stem in practice_profile.GRAPHICS:
                select.extend(("-ffp-contract=off", "-isystem", str(sh4zam_headers.resolve())))
        if path.stem in (*OPENING_GRAPHICS, *STARTER_GRAPHICS):
            select.extend(("-DDOTR_DREAMCAST_CAMPAIGN_OPENING", "-ffp-contract=off",
                           "-isystem", str(sh4zam_headers.resolve())))
            if campaign_starter:
                select.append("-DDOTR_DREAMCAST_CAMPAIGN_STARTER")
        if shared_media_executor and path.stem == "title_room":
            select.append("-DDOTR_DC_BGM_CHECKPOINT")
        if board_shadows:
            select.append("-DDOTR_BOARD_SHADOWS")
        if replay_trace and path.name in ("campaign_opening_world.c", "practice_world.c"):
            select.append("-DDOTR_DC_REPLAY_TRACE")
        if native_textures and path.stem == "gallery_queue":
            select.append("-DDOTR_NATIVE_TEXTURES")
        select.extend(renderer_flags(path, release_renderer))
        subprocess.run([cc, *flags, *select, "-c", path, "-o", dest / name], cwd=root, check=True)
        objects.append(name)
    return dict(objects=objects, data_afs=data_catalog, atlas_route="direct" if direct else "staged-comparison",
                vmu_file_picker=vmu_picker,
                campaign_opening=opening_sha if campaign_opening is not None else None,
                first_practice=PRACTICE_INPUTS_SHA256 if first_practice is not None else None,
                campaign_map_models=campaign_map, native_textures=native_textures,
                actor_work=actor_work, board_lod_members=lod_members,
                practice_effects=practice_profile.NAME if practice_effect_assets is not None else None,
                archives=native_archives, narration_bank=narration_bank, scene_banks=scene_banks,
                disc_asset_sha256=disc,
                title_chunks_sha256=chunk_hash, title_layout_inputs=layouts,
                duel_panel_layout_sha256=panel_layout_hash,
                duel_base_ranges_sha256=base_ranges_hash,
                sdk_sha256=sdk_inputs), [*generated, *sources]
