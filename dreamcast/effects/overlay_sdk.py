"""Select the SDK overlay sources and verify the loader used by each link."""
from hashlib import sha256


def addon(sdk):
    current = sdk / "addons/libOVL"
    return current if current.is_dir() else sdk / "addons/libkosoverlay"


def checked_addon(sdk, *, pilot=False):
    directory = addon(sdk)
    # The shared window compiles the package reader, not the full slot owner.
    # The current package reader accepts EL/PK layouts, not numbered packages.
    if directory.name == "libOVL":
        files = {
            directory / "package.c": "8cbf67b8cf826118b0f9c171485b80b9cf16297cc455bad49bc13b62baaefb1d",
            directory / "package.h": "95fab427ce9dfe669610de15c31bc3403a8eb2022e21faf9ccd19116b4c8d4df",
            sdk / "addons/include/kos/overlay.h": "a495add78c8df2fab195feb96454ed58f082a1ff8e5cdeee18814f6e6644a2f6",
        }
        if pilot:
            files[directory / "overlay.c"] = "e4c74354c2d732bea7aff19a008621718295f9572f87c0f108afd357985ed17d"
    else:
        files = {directory / "package.c": "d108e14139fcddc475f8b4c67b7daf6b88a4cea47a4cd400e813f473bbdfb870"}
        if pilot:
            files[sdk / "addons/include/kos/overlay.h"] = "26c10fb222cc5c40760c40f083148dc6ac84506a3844d62493a76c211faabe6b"
            files[directory / "overlay.c"] = "b2cd3f94fadf7774b85e961d60fad26d5b34efd9d1a0075c892a51ba86c795d2"
    for path, expected in files.items():
        if sha256(path.read_bytes()).hexdigest() != expected:
            raise ValueError(f"unreviewed overlay source: {path}")
    return directory
