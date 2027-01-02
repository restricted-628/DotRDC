"""Pack the ten stage tracks followed by optional monster camera pairs."""
from hashlib import sha256
from pathlib import Path
import struct
import tempfile

from disc_map import Iso
from effect_entries import image_reader
from storage.tools.pack_data_afs import pack

PATH = "DATA/STAGECAM.AFS"
ELF = "1df7759b68e6aee73d8deab2efd2e556ec553d952af00fe8bf0f499a57298719"
SOURCE = "0a59ce214cb117599e88e19019eac07f2bff56e93d54e99768186c546ffd3759"
ARCHIVE = "6b6f86607dd4928b15fd0319693525bd64fb5c7cf8e2de47694463d67b42aafc"
BATTLE_ARCHIVE = "817606459308d1b28ea00b873e01be0749ff2caeb1106fc9864dca55fb14d104"


def cook(disc, dest, actors=False):
    with disc.open("rb") as stream:
        iso = Iso(stream)
        elf = iso.read(*iso.find("SLUS_205.15"))
        source = iso.read(*iso.find("DATA/STAGECAM.MRG"))
    if sha256(elf).hexdigest() != ELF or sha256(source).hexdigest() != SOURCE:
        raise ValueError("unexpected stage camera source")
    offsets = struct.unpack("<11I", image_reader(elf)(0x292170, 44))
    if offsets[0] or offsets[-1] != len(source):
        raise ValueError("incomplete stage camera table")
    target = dest / "files" / PATH
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        rows = []
        for stage, (start, end) in enumerate(zip(offsets, offsets[1:])):
            data = source[start:end]
            if (start | end) % 2048 or not data.startswith(b"CMOT"):
                raise ValueError(f"invalid stage {stage} camera")
            track = Path(tmp) / str(stage)
            track.write_bytes(data)
            rows.append((track, dict(bytes=len(data), sha256=sha256(data).hexdigest())))
        if actors:
            for physical in range(683):
                track = dest / "actor-cameras" / str(physical)
                data = track.read_bytes()
                rows.append((track, dict(bytes=len(data), sha256=sha256(data).hexdigest())))
        if pack(target, rows)["sha256"] != (BATTLE_ARCHIVE if actors else ARCHIVE):
            raise ValueError("stage camera archive mismatch")
    return target
