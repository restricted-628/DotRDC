"""Check both layout input forms without shipping private media or manifests."""
import hashlib
import json
from pathlib import Path
import sys
import tempfile

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "dreamcast"))
from native_components import prepare_title_layout

tool = root / "dreamcast/graphics/tools/prepare_title_roses.py"
header_sha = "46344e6ea772688ee652dd87b6ccd3658ed3c11709892cb0b29cca4f382119fa"


def reject(inputs, dest, manifest_sha, expected_sha, message):
    try:
        prepare_title_layout(root, tool, inputs, dest, manifest_sha, expected_sha)
    except ValueError as error:
        if not str(error).startswith(message):
            raise
    else:
        raise AssertionError(f"accepted unexpected layout: {inputs}")


with tempfile.TemporaryDirectory() as tmp:
    stage = Path(tmp)
    manifest, cooked, dest = (stage / name for name in ("layout.json", "mesh.h", "out.h"))
    # Minimal synthetic JSON with the real layout. Only this test admits its digest.
    sources = []
    for slot, offset in [(34, 404), (35, 860)]:
        sources.append(dict(slot=slot, vertex=dict(offset=offset, bytes=84),
                            polygon=dict(offset=offset+84, bytes=202),
                            skin=dict(offset=offset+288, bytes=120),
                            material=dict(offset=offset+408, bytes=48)))
    manifest.write_text(json.dumps(dict(geometry_bytes=1316, yaw=dict(offset=0, bytes=402),
                                        sources=sources)))
    pin = hashlib.sha256(manifest.read_bytes()).hexdigest()
    kind = prepare_title_layout(root, tool, [manifest], cooked, pin, header_sha)
    if kind != "manifest" or hashlib.sha256(cooked.read_bytes()).hexdigest() != header_sha:
        raise AssertionError("layout cooker")
    kind = prepare_title_layout(root, tool, [cooked], dest, pin, header_sha)
    if kind != "header" or cooked.read_bytes() != dest.read_bytes():
        raise AssertionError("header reuse")
    cooked.write_bytes(cooked.read_bytes() + b"\n")
    reject([cooked], dest, pin, header_sha, "unapproved")
    reject([manifest], dest, pin, "0" * 64, "unexpected cooked")
    manifest.write_text(manifest.read_text() + "\n")
    reject([manifest], dest, pin, header_sha, "unapproved")
    print("title layout: manifest, cooked header and 3 refusal cases passed")
