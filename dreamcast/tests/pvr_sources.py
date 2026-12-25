"""Locate SDK units compiled directly into the freestanding SH-4 tests."""


def overlay_dir(sdk):
    """Locate the SDK package reader; digest fixtures are in tests/asset_checks."""
    path = sdk / "addons/libOVL"
    return path if path.is_dir() else sdk / "addons/libkosoverlay"


def pvr_source(sdk, unit):
    driver = sdk / "kernel/arch/dreamcast/hardware/pvr"
    addon = sdk / "addons/libPVR/src"
    high_level = unit.startswith("chunk_") or unit in {"material", "frustum", "texture_residency"}
    root = addon if high_level and addon.is_dir() else driver
    return root / f"pvr_{unit}.c"
