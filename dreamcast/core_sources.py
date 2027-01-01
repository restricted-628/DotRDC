"""Native source selection: the KOS CRT and toolchain libc own the runtime."""
from pathlib import Path


def pvr_archive(sdk):
    """The split SDK supplies high-level graphics outside libkallisti."""
    if not (sdk / "addons/libPVR").is_dir():
        return None
    archive = sdk / "addons/lib/dreamcast/libPVR.a"
    if not archive.is_file():
        raise ValueError("split PVR SDK requires a rebuilt libPVR.a")
    return archive.resolve()

def check_native_sources(root):
    """Reject old platform branches before generating any game objects."""
    import re
    banned = re.compile(
        rb"^\s*#\s*ifndef\s+DOTR_DREAMCAST\b|"
        rb"^\s*#\s*include\s*[<\"](?:sce/|ps2/platform\.h|ee_regs\.h|"
        rb"include_asm\.h|labels\.inc|macro\.inc|mwccgap\.inc)|"
        rb"\b(?:sce[A-Z]\w*|Sif(?:InitRpc|CallRpc|SetDma|BindRpc)|SDRPC_\w+|SDFS_\w+|"
        rb"RhVu[01]\w*|vu1(?:DrawMethod|LightDirs|LightColors)|sendToIOP\w*|viBuf\w*|"
        rb"SCRATCHPAD_ADDR|dotr_effect_scratchpad|dotr_overlay_projection_work|"
        rb"Ex3d_RotTransPersAuto(?:CalcQ)?|DOTR_PS2_IMPORT|[A-Z]+_(?:EE|PS2)_DECL|screenModes|screenState|VifPacketArea|"
        rb"RhBase_(?:GetUserGsAddress|GetZBufInfo|GetBufferFormatEx|[GS]etVifPacketArea)|"
        rb"Ex(?:SortPrim(?:_Pipe)?|Assign(?:Alpha|Clamp|Texture))|dotr_submit_clear_packet|"
        rb"dotr_display_(?:open|read_page|clear|present|flip))\b", re.M)
    for folder in ("include", "src", "dreamcast"):
        for path in (root / folder).rglob("*"):
            if path.suffix not in (".c", ".h", ".inc", ".s", ".S"):
                continue
            source = path.read_bytes()
            match = banned.search(source)
            if match:
                line = source.count(b"\n", 0, match.start()) + 1
                raise ValueError(f"{path.relative_to(root)}:{line}: PS2 dependency {match[0].strip()!r}")


def verify_core_providers(report):
    paths = {Path(row["source"]) for row in report["units"]}
    if any(path.is_absolute() or ".." in path.parts for path in paths):
        raise ValueError("expected repository-relative game sources; rebuild")
    root = Path(__file__).resolve().parents[1]
    if any(not (root / path).is_file() for path in paths):
        raise ValueError("retired provider in source selection; rebuild")
