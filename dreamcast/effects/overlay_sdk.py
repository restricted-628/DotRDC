"""Select the SDK overlay sources and verify the loader used by each link."""
from hashlib import sha256


def addon(sdk):
    current = sdk / "addons/libOVL"
    return current if current.is_dir() else sdk / "addons/libkosoverlay"


def checked_addon(sdk, *, pilot=False):
    directory = addon(sdk)
    # The shared window compiles the package reader, not the full slot owner.
    # Keep the historical pilot's separately reviewed owner/header pair.
    if directory.name == "libOVL":
        files = {
            directory / "package.c": "231d834784bc5f70b6724d379691d62e0d6ae1be2cf8e6d0652d88675e0c5ddd",
            directory / "package.h": "d76a0f2537a24cb212edcbafddae57a341e007ab54d8c24c2b3155e30460b630",
            sdk / "addons/include/kos/overlay.h": "a495add78c8df2fab195feb96454ed58f082a1ff8e5cdeee18814f6e6644a2f6",
        }
        if pilot:
            files[directory / "overlay.c"] = "dcf62e64a43346ac33070e72bbe8ca1a6016ec8a946fb04b538d0dec272c1d98"
    else:
        files = {directory / "package.c": "d108e14139fcddc475f8b4c67b7daf6b88a4cea47a4cd400e813f473bbdfb870"}
        if pilot:
            files[sdk / "addons/include/kos/overlay.h"] = "26c10fb222cc5c40760c40f083148dc6ac84506a3844d62493a76c211faabe6b"
            files[directory / "overlay.c"] = "b2cd3f94fadf7774b85e961d60fad26d5b34efd9d1a0075c892a51ba86c795d2"
    for path, expected in files.items():
        if sha256(path.read_bytes()).hexdigest() != expected:
            raise ValueError(f"unreviewed overlay source: {path}")
    return directory
