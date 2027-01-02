"""Check the actual Dreamcast link. Do not scan game data for address patterns."""
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
import subprocess
import sys

LEGACY = re.compile(
    r"_?(?:sce[A-Z].*|Sif[A-Z].*|RhVu[01].*|SDFS_.*|SDRPC_.*|i?Gs(?:Get|Put)IMR|"
    r"RhModelCpu_.*|lRhModelCpu_.*|RhZSort_.*|RhBase_(?:GetUserGsAddress|[GS]etVifPacketArea|"
    r"GetZBufInfo|GetBufferFormatEx)|Ex(?:SortPrim.*|Assign(?:Texture|Clamp|Alpha|FrameBuffer))|"
    r"Ex3d_RotTransPersAuto.*|dotr_(?:effect_scratchpad|overlay_projection_work|frame_work|"
    r"duel_field_card_extend_vram|gallery_vram_crc32|submit_clear_packet|ram_sha256_.*)|"
    r"snd_flycast_.*|kosdec_adx_compat_player_enable_flycast_pause|screenState|screenModes|frameSkipCounter|VifPacketArea|renderFrameState|tm2x_.*|kosdec_tm2x_.*)"
)
REQUIRED = {
    "_dotr_battle_load_cameras", "_dotr_battle_camera", "_dotr_file_queue_actor_camera",
    "_pvr_wait_vblanks", "_dotr_native_game_flip", "_dotr_mat4_apply", "_pvr_init_multipass_routed",
    "_pvr_render_ticket_wait", "_pvr_txr_residency_reserve", "_pvr_txr_surface_yuv_upload_async",
    "_fs_iso9660_read_direct_async", "_fiber_service_executor_start", "_lz4_block_service_add",
    "_kosdec_sfd_queue_acquire", "_kosdec_adx_compat_player_use_borrowed_producer",
    "_snd_pcm16_park_port", "_snd_ordinary_pcm16_restart",
    "_ovl_bank_acquire", "_ovl_bank_retire",
}
FORBIDDEN_GROUPS = {
    "framebuffer", "material", "model_shot", "ordering", "packet_projection",
    "packet_setup", "scratch_abi", "submit", "texture_registry", "native_projection_work",
}


def check_elf(path, kind):
    with path.open("rb") as stream:
        h = stream.read(52)
    # ELF32, little endian, current version, EM_SH. These builds use
    # EF_SH4 or EF_SH4_NOFPU objects merged into an SH-4 executable.
    if (len(h) != 52 or h[:7] != b"\x7fELF\x01\x01\x01"
            or struct.unpack_from("<HH", h, 16) != (kind, 42)
            or h[36] & 0x1f not in (9, 12)):
        raise ValueError(f"unexpected Dreamcast ELF header in {path}")


def check_names(names, owner):
    bad = sorted(n for n in names if LEGACY.fullmatch(n.split(".")[0]))
    if bad:
        raise ValueError(f"{owner} references retired platform code {bad}")


def audit(final, overlays, rows):
    game = final/"game.elf"
    check_elf(game, 2)
    listing = subprocess.check_output(["sh-elf-nm", game], text=True)
    names = {line.split()[-1] for line in listing.splitlines() if line.strip()}
    check_names(names, game)
    if REQUIRED - names:
        raise ValueError(f"missing native providers {sorted(REQUIRED - names)}")
    contracts = json.loads((final/"overlay-render-contracts.json").read_bytes())
    counts = contracts["member_counts"]
    bad = sorted(k for k in FORBIDDEN_GROUPS if counts.get(k) != 0)
    if bad:
        raise ValueError(f"legacy or unaudited renderer contracts {bad}")
    expected = {f.stem for f in Path("src/mod").glob("*.c")}
    bound = {p.stem for p in (overlays/"fixed").glob("*.elf")}
    if (len(rows) != 762 or len(expected) != len(rows) or expected != bound
            or expected != set(contracts["members"]) or expected != {r["member"] for r in rows}):
        raise ValueError("overlay sources, imports, contracts and fixed images differ")
    # An overlay can carry a private helper without importing it from the
    # resident. Check local symbols in one host tool invocation as well.
    listing = subprocess.check_output(["sh-elf-nm", "-A", *sorted((overlays/"fixed").glob("*.elf"))],
                                      text=True)
    for line in listing.splitlines():
        if not line.strip():
            continue
        owner, symbol = line.rsplit(":", 1)
        fields = symbol.split()
        if len(fields) < 2 or fields[-2] == "U":
            raise ValueError(f"unresolved or invalid overlay symbol {line}")
        check_names((fields[-1],), owner)
    for row in rows:
        name = row["member"]
        check_elf(overlays/"fixed"/(name+".elf"), 2)
        check_names((v["name"] for v in row["imports"]), name)
    return dict(resident=True, overlays=len(rows), required=sorted(REQUIRED), renderer=counts)


if __name__ == "__main__":
    product = json.loads(Path(sys.argv[1]).read_bytes())
    final = Path(product["resident"])
    if sha256((final/"game.elf").read_bytes()).hexdigest() != product["elf"]:
        raise ValueError("resident differs from the Xcast build record")
    overlays = Path(product["overlays"])
    rows = json.loads(Path(product["imports"]).read_bytes())
    print(json.dumps(audit(final, overlays, rows), indent=2))
