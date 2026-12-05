"""Build the admitted native components without putting private packs in Git."""
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys


GRAPHICS = ("boot_card_room", "card_text", "card_frame", "card_commands",
            "gallery_texture", "title_assets", "picture_draw", "model_texture_motion",
            "title_draw", "title_rose_mesh", "title_rose_light", "title_rose_layers",
            "title_media", "title_room", "loading_draw", "loading_room",
            "duel_window_assets", "duel_window_media", "duel_window_icon",
            "duel_player_panel_draw", "duel_leader_base_draw")
STORAGE = ("card_frame_io", "card_text_io", "model_range", "vram_read",
           "gallery_queue", "gallery_window", "title_io", "starter_portraits",
           "gallery_details", "gallery_reincarnation", "gallery_texture_source",
           "monster_viewer", "duel_hud_io")
MATH = ("model_draw_bounds", "model_palette", "model_point", "model_strip",
        "model_vertex", "practice_field_math", "practice_projection")


def build(root, sdk, cc, dest, assets, direct, rose_assets, title_scene, sh4zam_headers,
          original_disc, *, vmu_picker=False):
    card_dir, atlas, title_chunks = (Path(part).resolve(strict=True) for part in assets)
    sdk = Path(sdk).resolve(strict=True)
    cooker = Path("dreamcast/graphics/tools/prepare_card_text.py")

    def digest(path):
        return hashlib.sha256(path.read_bytes()).hexdigest()

    chunk_hash = "e448c8473210de53c72c5f12b91c469c95dc3d38d75dab8f53c3eb28331004d4"
    if digest(title_chunks) != chunk_hash:
        raise ValueError("title descriptors do not match the approved chunk manifest")
    shutil.copyfile(title_chunks, dest / "title_chunks.h")
    subprocess.run([sys.executable, "-B", cooker, card_dir, dest / "card_assets.generated.h",
                    "--frame-atlas", atlas, *(["--vmu-text"] if vmu_picker else [])],
                   cwd=root, check=True)

    sources = [Path(f"dreamcast/{folder}/{stem}.c") for folder, names in
               (("graphics", GRAPHICS), ("storage", STORAGE), ("math", MATH))
               for stem in names]
    generated = [cooker]
    disc = {"UI/CARDTEXT.PVR": digest(card_dir / "CARDTEXT.PVR"), "UI/CARDFRME.PVR": digest(atlas)}
    manifest, package = (Path(part).resolve(strict=True) for part in rose_assets)
    title, ranges, loading_layout, loading = (Path(part).resolve(strict=True) for part in title_scene)
    expected = (
        (manifest, "af77456652dc0884724fa0900a601c213e26637c2885f49eede8efeb99581752"),
        (package, "c3d71bc749c007dfd819a49228a3ea4b125211476e4df551ae6cec247a9ac788"),
        (title, "b26c3f03a87a8af445e13bd373137478087fd2997b38d6bcf2c946050ed92aad"),
        (ranges, "fe0bb629f8aab8e421967940a09321695654be02914446888fa158c28dd39c29"),
        (loading_layout, "a701d87a3d3bbd487d5740b687a8602424cc889d8f2394f323735156b0f3b221"),
        (loading, "45f2c1253869130a3d4a89243b38159f3085473b63c7e4014db4c86a1b6be77f"),
    )
    for path, sha in expected:
        if digest(path) != sha:
            raise ValueError(f"unapproved title scene input: {path.name}")
    for name, inputs, output in (
        ("prepare_title_roses.py", [manifest], "title_roses.generated.h"),
        ("prepare_title_draw.py", [title], "title_draw.generated.h"),
        ("prepare_loading.py", [loading_layout, loading], "loading.generated.h"),
    ):
        prepare = Path("dreamcast/graphics/tools") / name
        subprocess.run([sys.executable, "-B", prepare, *inputs, dest / output],
                       cwd=root, check=True)
        generated.append(prepare)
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
        ("duel_guide_layout.inc", "e5887c0de5ac6687ccd372d31a65b0f78041b33431eb8533d258eeaece4674fc"),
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
                      dest / "save_vmu.generated.h", dest / "hud_controller.generated.h"))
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
    # The practice owner has not selected the banner, so do not add its
    # cooked atlas to the stock disc asset requirements.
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
    overlay = sdk / "addons/libkosoverlay"
    flags = ["-ml", "-m4-single", "-std=gnu17", "-Os", "-ffreestanding",
             "-ffunction-sections", "-fdata-sections", "-fno-strict-aliasing",
             "-D_arch_dreamcast", "-DDOTR_DREAMCAST", "-DDOTR_DREAMCAST_GAME"]
    for d in (root / "include", root / "dreamcast/graphics", root / "dreamcast/storage", root / "dreamcast/math",
              sdk / "include", sdk / "addons/include", sdk / "kernel/arch/dreamcast/include",
              overlay, dest):
        flags.append("-I" + str(d))
    objects = []
    for path in [*sources, overlay / "sha256.c"]:
        name = f"dotr_native_{path.stem}.o"
        select = ["-DDOTR_COMPARE_DIRECT_CARD_ATLAS=1"] if direct and path.stem == "boot_card_room" else []
        if vmu_picker and path.stem == "boot_card_room":
            select.append("-DDOTR_DC_VMU_FILE_PICKER")
        if path.parts[:2] == ("dreamcast", "math"):
            select.extend(("-ffp-contract=off", "-isystem", str(sh4zam_headers.resolve())))
        subprocess.run([cc, *flags, *select, "-c", path, "-o", dest / name], cwd=root, check=True)
        objects.append(name)
    return dict(objects=objects, atlas_route="direct-comparison" if direct else "staged",
                vmu_file_picker=vmu_picker,
                disc_asset_sha256=disc,
                title_chunks_sha256=chunk_hash,
                duel_panel_layout_sha256=panel_layout_hash,
                duel_base_ranges_sha256=base_ranges_hash,
                sdk_sha256={"addons/libkosoverlay/sha256.c": digest(overlay / "sha256.c"),
                            "addons/libkosoverlay/sha256.h": digest(overlay / "sha256.h")}), [*generated, *sources]
