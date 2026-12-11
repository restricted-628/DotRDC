"""The KOS CRT owns reset, stack, heap and constructors in every SH-4 profile."""
from pathlib import Path

PS2_BOOT_SOURCES = frozenset(map(Path, (
    "src/core/crt0.c", "src/core/mw_cpp_rts.c",
)))

PS2_VU_SOURCES = {Path("src/sdk/libvu0_1.c"), Path("src/sdk/libvu0_2.c")}
PS2_DEVICE_SOURCES = {Path("src/sdk") / name for name in (
    "kernel_glue.c", "kernel_sif.c", "kernel_syscalls_1.c", "kernel_syscalls_2.c",
    "kernel_syscalls_3.c", "sif_fileio.c", "libcdvd_1.c", "libcdvd_2.c",
    "libmc.c", "libgraph.c")}


def ps2_movie_sources(paths):
    return {p for p in paths if p.parent == Path("src/movie") or
            p in (Path("src/sdk/libmpeg_1.c"), Path("src/sdk/libmpeg_2.c"))}


def verify_boot_providers(report):
    forbidden = sorted(str(path) for path in PS2_BOOT_SOURCES
                       if any(Path(row["source"]) == path for row in report["units"]))
    if forbidden:
        raise ValueError("retail startup in Dreamcast source selection; rebuild: " + ", ".join(forbidden))
