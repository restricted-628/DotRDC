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
            directory / "package.c": "8fee62abafd82225cf1f4b3cd80d69ca3d395f5ff07f368352f0a75d71854a2c",
            directory / "package.h": "490f1c66d9cbf76b815fe96ac16cc0cfb775f0d80c0c4aa5a81a78dcacaef4b9",
            sdk / "addons/include/kos/overlay.h": "b1a403a897488f4ca3d5ef3c72a7e953cd34749d3d91acd0100c9ddfed580f9f",
        }
        if pilot:
            files[directory / "overlay.c"] = "a6287cc17195b4663de11c0db96ae261dc8124f828c557687adba0e50da7de9a"
    else:
        files = {directory / "package.c": "d108e14139fcddc475f8b4c67b7daf6b88a4cea47a4cd400e813f473bbdfb870"}
        if pilot:
            files[sdk / "addons/include/kos/overlay.h"] = "26c10fb222cc5c40760c40f083148dc6ac84506a3844d62493a76c211faabe6b"
            files[directory / "overlay.c"] = "b2cd3f94fadf7774b85e961d60fad26d5b34efd9d1a0075c892a51ba86c795d2"
    for path, expected in files.items():
        if sha256(path.read_bytes()).hexdigest() != expected:
            raise ValueError(f"unreviewed overlay source: {path}")
    return directory
