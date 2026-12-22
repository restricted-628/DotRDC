"""Pack verified DotRDC SFB2 monster banks into a sector-addressed wave pool."""
import hashlib
import struct

PATH = "SFX/MONSTER.SFA"
BANKS = 683
SECTOR = 2048


def pack(directory, output, digests):
    # A fixed sector per physical monster means one directory read and no
    # resident index. Only waveform bytes alias; even identical sounds can
    # have different playback, loop or long-source policies.
    image = bytearray(BANKS * SECTOR)
    offsets = {}
    for member in range(BANKS):
        name = f"M{member:03}.SFB"
        data = (directory/name).read_bytes()
        if len(data) < 32 or hashlib.sha256(data).hexdigest() != digests["SFX/"+name]:
            raise ValueError(f"changed sound bank: {name}")
        magic, size, nc, ns = struct.unpack_from("<4sIII", data)
        table = 32 + 8*nc
        end = table + 16*ns
        if (magic != b"SFB2" or size != len(data) or size % SECTOR or size > 2*1024*1024
                or not 1 <= ns <= nc <= 255 or end > SECTOR or any(data[16:32])
                or any(data[end:SECTOR]) or any(struct.unpack_from("<H", data, 38+8*i)[0] >= ns
                                               for i in range(nc))):
            raise ValueError(f"invalid monster directory: {name}")
        base = member * SECTOR
        image[base:base+end] = data[:end]
        cursor = SECTOR
        for i in range(ns):
            entry = table + 16*i
            off, n, frames, loop = struct.unpack_from("<4I", data, entry)
            if (off != ((cursor+31)&~31) or not n or off+n > size or frames != 2*n or frames%28
                    or (loop != 0xffffffff and (loop >= frames or loop%28))):
                raise ValueError(f"invalid waveform: {name} sample {i}")
            cursor = off+n
            wave = data[off:cursor]
            # First-use ordering clusters new waves for the same bank. Use
            # full equality, not a truncated fingerprint, to share payloads.
            if wave not in offsets:
                offsets[wave] = len(image)
                image.extend(wave)
                image.extend(bytes(-n % SECTOR))
            struct.pack_into("<I", image, base+entry, offsets[wave])
        if ((cursor+SECTOR-1)&-SECTOR) != size:
            raise ValueError(f"invalid bank tail: {name}")
    for member in range(BANKS):
        base = member * SECTOR
        struct.pack_into("<4sI", image, base, b"SFA1", len(image))
        struct.pack_into("<I", image, base+16, member)
    path = output/PATH
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("xb") as stream:
        stream.write(image)
    return hashlib.sha256(image).hexdigest()


def select(directory, output, digests):
    sha = pack(directory, output, digests)
    for member in range(BANKS):
        del digests[f"SFX/M{member:03}.SFB"]
    digests[PATH] = sha
