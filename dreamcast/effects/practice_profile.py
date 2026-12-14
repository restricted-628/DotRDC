"""Verified inputs and typed overlay contract for the optional Practice build."""

import hashlib
from pathlib import Path
import re
import subprocess
import sys


NAME = "practice-effects-v1"
RESIDENT_FLAGS = (
    "-DDOTR_DREAMCAST_BATTLE_POOL",
    "-DDOTR_DREAMCAST_PRACTICE_CLASH",
    "-DDOTR_DREAMCAST_PRACTICE_MARKERS",
    "-DDOTR_DREAMCAST_PRACTICE_AFTERIMAGES",
    "-DDOTR_DREAMCAST_PRACTICE_FIELD_GLOW",
    "-DDOTR_DREAMCAST_PRACTICE_BOARDS",
    "-DDOTR_DREAMCAST_PRACTICE_C611",
    "-DDOTR_DREAMCAST_PRACTICE_FLAMES",
    "-DDOTR_DREAMCAST_PRACTICE_C523",
    "-DDOTR_DREAMCAST_PRACTICE_HOMING",
    "-DDOTR_DREAMCAST_PRACTICE_SEALS",
    *("-DDOTR_DREAMCAST_PRACTICE_C" + card for card in ("500", "513", "514", "557", "601", "603", "612", "613")),
)
GRAPHICS = (
    "battle_pool",
    "practice_seal", "practice_homing", "practice_c500", "practice_c500_flash", "practice_c500_strip", "practice_c500_tail",
    "practice_field_glow", "practice_c513", "practice_c557", "practice_c604_numeral", "practice_c605_flakes",
    "practice_c603", "practice_c611", "practice_c612", "practice_marker", "practice_flame",
)
MEMBER_FLAGS = {
    "b096": ("",),
    "m000": ("",),
    "c518": ("",), "c533": ("",),
    "c509": ("",), "c547": ("",),
    "c501": ("",), "c502": ("",),
    "c500": ("FLASH", "STRIP", "TAIL", "PARTICLES"),
    "c503": ("",), "c523": ("",), "c540": ("",), "c545": ("",),
    "c538": ("",), "c615": ("",),
    "c513": ("",), "c514": ("",), "c531": ("",), "c532": ("",),
    "c557": ("",),
    "c601": ("",),
    "c603": ("",),
    "c604": ("CARDS", "NUMERAL", "SPARKS", "GLOW"),
    "c605": ("CARDS", "FLAKES"),
    "c606": ("",), "c607": ("",), "c608": ("",),
    "c611": ("",), "c612": ("",),
    "c613": ("",),
}
DRAW_IMPORTS = {
    "m000": {"model"},
    "c518": {"quad"}, "c533": {"quad"},
    "c509": {"quad","trail_group"}, "c547": {"quad","trail_group"},
    "c501": {"frame", "flash"}, "c502": {"frame", "flash"},
    "c606": {"triangles"}, "c607": {"triangles"}, "c608": {"triangles"},
    "c500": {"flash", "strip_quad", "tail_face", "particle"},
    "c503": {"emit"}, "c523": {"emit"}, "c545": {"emit"},
    "c538": {"bind", "card"}, "c540": {"bind", "card"}, "c615": {"bind", "card"},
    "c513": {"quad"}, "c514": {"fan"}, "c531": {"fan"}, "c532": {"fan"},
    "c557": {"draw"},
    "c601": {"card", "spark", "glow"},
    "c603": {"card", "quad", "tile8"},
    "c604": {"card", "numeral", "spark", "glow", "slash"},
    "c605": {"card", "flake", "flame"},
    "c611": {"frame"}, "c612": {"sprite"},
    "c613": {"quad"},
}
ASSETS = {
    "UI/SEALS.PVR": "00f94405e8c6e785923f7377623f318f628733ca815f8fb8f697fe5f3181cdcf",
    "UI/HOMING.PVR": "1f9035575405ba596b8416c78c5991fdd5443030f4ecd91fbf844af33b138e66",
    "UI/DUELFAN.PVR": "18640e6f64d069583e9fc69d5e1a704cb2b16d9744dd6674700b44bb6155e6a6",
    "UI/DUELMOTE.PVR": "a6cf26cbb95e085547f4ac35526830a65e234ae151a48fb7fbe3a3a373e11fd3",
    "UI/DUELFX.PVR": "d1e3ddb6ca8f0eee4d438afc867eaed539ed3a753315e85c5aed789de479a46d",
    "UI/DUELNUM.PVR": "607f83eea9670612375362bdb0df443be06c13261094851867bbb7b6f25f4dad",
    "UI/DUELSPRK.PVR": "9943f7cbd0803bc1c29299dc3da30921fdb62b9ed3f733553eb61556c7bdf10b",
    "UI/DUELGLOW.PVR": "bd3b4ee5cf3476e147b3ffd6ff3489bc94eda02127a79719617786b805afb060",
    "UI/DUELCRS.PVR": "8f75a151ba0cf75c075f780fcfd23b9e72b4dd38058406bdfbf3656adfe9213f",
    "UI/DUELBOLT.PVR": "188adcbb9fcaa01992605701254543d5dc24aedf43979a5f42ecbe21a3ab0e94",
    "UI/DUELHIT.PVR": "699a36981913db733758c1fb83d3436fad251623b3b991c0aa6b8c115df17f3e",
    "UI/DUELPT2.PVR": "f6ffff0139b5afb9b84206eab09be157178919e19fbeaa3bac54acce2377dc0a",
}
LESSON_PAGES_SHA256 = "11e7381c5cb62ca7c3be1c9ebe40e9fa461f7c6cacf9fb8c1ed403d0f531a562"
HUD_TEXTURES = {
    "UI/MAPLEPAD.PVR": "9c75fa9252afc4954bd9f4a21cd7062b9d542ca68a45dfee69c0123a78f03081",
    "UI/LESSON.PVR": "9c5569c7ec9f40c2bd30866e843354d6627f8559c7dcd098e40cf31bf7f6dd0c",
}
# KOS-Exp 49b428cd, SH4DER 2e128b0a. See DREAMCAST.md for deterministic build.
SH4DER_SHA256 = "21430d4e1998942b3f999f18f1204987b024c70709642eaceacc5d9a9a973d94"


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def select(bundle, sdk):
    bundle = bundle.resolve(strict=True)
    for name, expected in ASSETS.items():
        path = bundle / name
        if not path.is_file() or digest(path) != expected:
            raise ValueError(f"Practice effect asset missing or changed: {name}")
    sh4der = (sdk / "addons/lib/dreamcast/libsh4der.a").resolve(strict=True)
    if digest(sh4der) != SH4DER_SHA256:
        raise ValueError("Practice effects need the checked SH4DER archive")
    return sh4der


def hud_inputs(dest, disc):
    for name, expected in HUD_TEXTURES.items():
        if digest(dest / name) != expected or disc.get(name, expected) != expected:
            raise ValueError(f"unexpected Practice HUD texture: {name}")
    disc.update(HUD_TEXTURES)
    return [dest / name for name in HUD_TEXTURES]


def lesson_header(root, dest, source, *, iso=False):
    cooker = Path("dreamcast/graphics/tools/cook_practice_entry_messages.py")
    header = dest / "practice_lesson_pages.inc"
    options = ["--iso"] if iso else []
    subprocess.run([sys.executable, "-B", cooker, *options, source.resolve(strict=True), header],
                   cwd=root, check=True)
    if digest(header) != LESSON_PAGES_SHA256:
        raise ValueError("Practice effect lesson pages differ from the reviewed catalogue")
    return cooker, header


def member_flags(member):
    if member == "b096":
        return ["-DDOTR_BATTLE_NATIVE_POOL"]
    prefix = f"-DDOTR_{member.upper()}_NATIVE"
    return [prefix + (f"_{variant}" if variant else "") for variant in MEMBER_FLAGS[member]]


def validate_projection_workspace(member, source):
    # Keep the recovered token only for the synchronous temporary-output
    # argument. Reject offsets, stores, escaped addresses and new consumers.
    source = re.sub(r"/\*.*?\*/|//[^\n]*", "", source, flags=re.S)
    allowed = r"\bfunc_00205(?:630|8D0)\((?:(?!SCRATCHPAD_ADDR)[^,;\n])*,\s*(?:\(void \*\)SCRATCHPAD_ADDR|DOTR_EFFECT_PTR\(\(void \*\)SCRATCHPAD_ADDR\)),"
    if re.search(r"\bSCRATCHPAD_ADDR\b", re.sub(allowed, "", source)):
        raise ValueError(f"unclassified overlay scratch use: {member}")


def validate_imports(rows):
    selected = {row["member"]: {item["name"] for item in row["imports"]} for row in rows}
    pool = selected.get("b096", set())
    if "_dotr_battle_particle_record" not in pool or pool & {
        "_ExGetMyOT", "_ExSortPrim", "_ExSortPrim_Pipe", "_SzText_LoadRequest",
        "_ShFx_SetTexFT4", "_ExAssignTexture", "_ExAssignClamp", "_ExAssignAlpha",
    }:
        raise ValueError("B096 requires the retained battle pool")
    for member, names in selected.items():
        if "_dotr_effect_scratchpad" in names:
            raise ValueError(f"rebuild overlay against its bounded projection workspace: {member}")
    for member, leaves in DRAW_IMPORTS.items():
        writer = draw_writer(member)
        required = {f"_dotr_practice_{writer}_{leaf}" for leaf in leaves}
        if member == "c540":
            required.add("_dotr_practice_flame_emit")
        if member in {"c538", "c540", "c601", "c603", "c604", "c605", "c615"}:
            required.add("_dotr_duel_effect_card_session")
        if not required <= selected.get(member, set()):
            raise ValueError(f"Practice effect needs the typed fixed member: {member}")
        # A claimed Practice scene no longer mounts TEXEFF or legacy pictures.
        if selected[member] & {
            "_LkInitTex2", "_SzText_LoadRequest", "_SzText_GetItem", "_SzText_GetReadyItem",
            "_SzText_LoadMerge", "_SzText_LoadFileEx",
        }:
            raise ValueError(f"Practice effect still requests legacy textures: {member}")
        if (writer == "flame" or member == "c540") and selected[member] & {
            "_LkAssignUVST3", "_ExGetMyOT", "_ExSortPrim", "_ExSortPrim_Pipe",
            "_ExAssignAlpha", "_ExAssignClamp", "_ExAssignTexture",
        }:
            raise ValueError(f"Flame emitter retains a legacy renderer: {member}")
        if writer in {"homing","seal"} and selected[member] & {
            "_ExGetMyOT","_ExSortAnchor","_ExSetAnchor","_ExSortPrim","_ExSortPrim_Pipe",
            "_ExAssignAlpha","_ExAssignTexture","_ExAssignClamp","_LkAssignUV","_LkAssignUVST","_LkAssignUVST3",
        }:
            raise ValueError(f"{member} retains a legacy draw service")
        if writer == "field_glow" and selected[member] & {
            "_ExSortPrim", "_ExSortPrim_Pipe", "_ExGetMyOT", "_ExAssignAlpha", "_Ex3d_RotTransPers",
        }:
            raise ValueError(f"Field glow retains legacy drawing: {member}")
        if writer == "afterimage" and selected[member] & {
            "_SzDuel_DrawCard", "_SzDuel_SetupCard", "_SzDuel_StartCardSession",
            "_SzDuel_FinishCardSession", "_ExGetMyOT", "_ExSortAnchor", "_ExSetAnchor",
            "_ExSortPrim", "_ExSortPrim_Pipe",
        }:
            raise ValueError(f"Afterimage retains a legacy card or order-table service: {member}")
        if writer == "marker" and selected[member] & {
            "_Ex3d_RotTransPersAuto", "_dotr_overlay_projection_work",
            "_ExGetMyOT", "_ExSortPrim", "_ExSortPrim_Pipe", "_ExAssignAlpha", "_Ex3d_RotTransPers",
        }:
            raise ValueError(f"Marker retains a legacy renderer: {member}")
        if member == "c603" and selected[member] & {
            "_ExSortPrim", "_ExSortPrim_Pipe", "_ExAssignAlpha", "_Ex3d_RotTransPersAuto",
            "_dotr_effect_scratchpad", "_ExGetMyOT", "_SzDuel_SetupCard",
        }:
            raise ValueError("Divided card still carries a legacy packet or scratch dependency")
        if member == "c523" and "_LkAssignFrameST" in selected[member]:
            raise ValueError("C523 needs the held mote, trail and hit textures")
        if member in {"c514", "c531", "c532", "c611"} and selected[member] & {
            "_LkAssignUVST", "_ExGetMyOT", "_ExSortPrim", "_ExSortPrim_Pipe",
            "_ExAssignTexture", "_ExAssignAlpha", "_ExAssignClamp", "_Ex3d_RotTransPers",
        }:
            raise ValueError(f"Field effect retains a legacy renderer: {member}")
        if member in {"c513", "c613"} and selected[member] & {
            "_LkAssignUVST", "_ExGetMyOT", "_ExSortPrim", "_ExSortPrim_Pipe"
        }:
            raise ValueError(f"Terrain effect still imports a legacy quad or order-table service: {member}")


def draw_writer(member):
    if member in {"c518","c533"}:
        return "seal"
    if member in {"c531", "c532"}:
        return "board"
    if member in {"c509", "c547"}:
        return "homing"
    if member in {"c501", "c502"}:
        return "field_glow"
    if member in {"c503", "c523", "c545"}:
        return "flame"
    if member in {"c538", "c540", "c615"}:
        return "afterimage"
    if member in {"c606", "c607", "c608", "m000"}:
        return "marker"
    return {"c601": "c604", "c613": "c513"}.get(member, member)
