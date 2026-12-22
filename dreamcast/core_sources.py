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

PS2_BOOT_SOURCES = frozenset(map(Path, (
    "src/core/crt0.c", "src/core/mw_cpp_rts.c", "src/sdk/lgcc.c",
)))

# Retail newlib uses the EE reentrancy record, ABI and file handles. The
# Dreamcast links its toolchain libc and the narrow native game adapters.
PS2_LIBC_SOURCES = frozenset({Path(f"src/sdk/newlib_{i}.c") for i in range(1, 9)} |
                             {Path("src/sdk/newlib_findenv_r.c")})
# Legacy packet fixtures may compile these explicitly, but they are not
# providers for the native executable or its fixed members.
PS2_VU_SOURCES = {Path("src/sdk/libvu0_1.c"), Path("src/sdk/libvu0_2.c"),
                  Path("src/render/rhvu1mac.c"), Path("src/sdk/dreamcast/game_packets.c")}
PS2_DEVICE_SOURCES = {Path("src/sdk") / name for name in (
    "kernel_glue.c", "kernel_sif.c", "kernel_syscalls_1.c", "kernel_syscalls_2.c",
    "kernel_syscalls_3.c", "sif_fileio.c", "libcdvd_1.c", "libcdvd_2.c",
    "libmc.c", "libgraph.c", "libdev.c")}


def ps2_movie_sources(paths):
    return {p for p in paths if Path("src/movie") in p.parents or
            p in (Path("src/sdk/libmpeg_1.c"), Path("src/sdk/libmpeg_2.c"))}


def ps2_sources(paths):
    providers = PS2_BOOT_SOURCES | PS2_LIBC_SOURCES | PS2_VU_SOURCES | PS2_DEVICE_SOURCES
    return (paths & providers) | ps2_movie_sources(paths)


def verify_core_providers(report):
    paths = {Path(row["source"]) for row in report["units"]}
    if any(path.is_absolute() or ".." in path.parts for path in paths):
        raise ValueError("expected repository-relative game sources; rebuild")
    forbidden = sorted(ps2_sources(paths))
    if forbidden:
        raise ValueError("PS2 providers in Dreamcast source selection; rebuild: " +
                         ", ".join(map(str, forbidden)))
