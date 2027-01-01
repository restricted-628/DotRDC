"""Select the SDK overlay sources and verify the loader used by each link."""
from hashlib import sha256


def addon(sdk):
    current = sdk / "addons/libOVL"
    return current if current.is_dir() else sdk / "addons/libkosoverlay"


def checked_addon(sdk):
    directory = addon(sdk)
    # The shared window compiles the package reader, not the full slot owner.
    # The current package reader accepts EL/PK layouts, not numbered packages.
    if directory.name == "libOVL":
        files = {
            directory / "package.c": "aab5ae24e2e37daffe9e572fe582fc7765a3c9382c109383dd6ac4ce50ae310c",
            directory / "package.h": "490f1c66d9cbf76b815fe96ac16cc0cfb775f0d80c0c4aa5a81a78dcacaef4b9",
            sdk / "addons/include/kos/overlay.h": "a42d65524c6367a8b5b87d636f94f5723d2713e39d479a6210241fad4923de96",
        }
    else:
        files = {directory / "package.c": "d108e14139fcddc475f8b4c67b7daf6b88a4cea47a4cd400e813f473bbdfb870"}
    for path, expected in files.items():
        if sha256(path.read_bytes()).hexdigest() != expected:
            raise ValueError(f"unreviewed overlay source: {path}")
    return directory
