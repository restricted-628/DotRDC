"""Convert original game SFX groups into per-bank, mono AICA ADPCM images.

Run against a private NTSC-U disc. The temporary VAG/WAV clock is a
transport label, not the playback rate: no resampling is done. The game
retains the original six cue policy bytes, including its note/fine fields.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import wave

from disc_map import Iso


def prepare(data):
    if len(data) < 2048:
        raise ValueError("short group")
    count, size = struct.unpack_from("<II", data)
    if not (0 < count <= 255 and 0 < size <= len(data)-2048 and size % 16 == 0):
        raise ValueError("bad group header")
    body = memoryview(data)[2048:2048+size]
    samples, indices, cues = [], {}, []
    for i in range(count):
        policy, start = struct.unpack_from("<6sH", data, 8+8*i)
        start *= 16
        if start not in indices:
            loop = None
            for j in range(start, size, 16):
                flag = body[j+1]
                if flag & 4:
                    loop = (j-start)//16*28
                if flag & 1:
                    break
            else:
                raise ValueError(f"cue {i} has no END in its bank")
            if flag & 2 and loop is None:
                raise ValueError(f"cue {i} repeats without a loop start")
            indices[start] = len(samples)
            samples.append((body[start:j+16], loop if flag & 2 else 0xffffffff))
        cues.append((policy, indices[start]))
    return cues, samples


def encode(blocks, temp, ffmpeg, encoder):
    # Present just this sample, with a fresh decoder history even when
    # another cue starts inside its span. Include the terminal block.
    header = struct.pack(">4s5I24x", b"VAGp", 32, 0, len(blocks), 48000, 0)
    pcm = subprocess.run([ffmpeg, "-nostdin", "-v", "error", "-xerror", "-f", "vag",
                          "-i", "pipe:0", "-f", "s16le", "pipe:1"],
                         input=header + blocks, stdout=subprocess.PIPE, check=True).stdout
    frames = len(blocks)//16*28
    if len(pcm) != frames*2:
        raise ValueError("decoder changed frame count")
    wav, raw = temp/"sample.wav", temp/"sample.adp"
    with wave.open(str(wav), "wb") as f:
        f.setparams((1, 2, 48000, frames, "NONE", "not compressed"))
        f.writeframes(pcm)
    subprocess.run([encoder, "-n", "-t", wav, raw], check=True, stdout=subprocess.DEVNULL)
    encoded = raw.read_bytes()
    if len(encoded)*2 != frames:
        raise ValueError("encoder changed frame count")
    return encoded


def assemble(cues, samples):
    """Sector-ready directory and wave area; preserve every cue's bytes and loop."""
    order = sorted(range(len(samples)), key=lambda i: len(samples[i][0])*2 > 65534)
    remap = {old: new for new, old in enumerate(order)}
    image = bytearray(32 + 8*len(cues) + 16*len(samples))
    for i, (policy, sample) in enumerate(cues):
        struct.pack_into("<6sH", image, 32+8*i, policy, remap[sample])
    image.extend(bytes(-len(image) % 2048))
    for i, old in enumerate(order):
        payload, loop = samples[old]
        image.extend(bytes(-len(image) % 32))
        struct.pack_into("<4I", image, 32+8*len(cues)+16*i,
                         len(image), len(payload), len(payload)*2, loop)
        image.extend(payload)
    image.extend(bytes(-len(image) % 2048))
    if len(image)>2*1024*1024:
        raise ValueError("bank exceeds the runtime limit")
    struct.pack_into("<4sIII", image, 0, b"SFB2", len(image), len(cues), len(samples))
    return image


def pack(data, temp, ffmpeg, encoder, cache):
    cues, samples = prepare(data)
    encoded = []
    for blocks, loop in samples:
        key = hashlib.sha256(blocks).digest()
        if key not in cache:
            cache[key] = encode(blocks, temp, ffmpeg, encoder)
        encoded.append((cache[key], loop))
    return assemble(cues, encoded)


def repack(image):
    """Upgrade a validated SFB1 without decoding or re-encoding any sample."""
    if len(image)<32 or len(image)>2*1024*1024:
        raise ValueError("invalid SFB1 length")
    magic, total, nc, ns = struct.unpack_from("<4sIII", image)
    at = 32+8*nc+16*ns
    if (magic!=b"SFB1" or total!=len(image) or total%32 or any(image[16:32])
            or not 1<=ns<=nc<=255 or at>total):
        raise ValueError("invalid SFB1 directory")
    cues = [struct.unpack_from("<6sH",image,32+i*8) for i in range(nc)]
    if any(i>=ns for _,i in cues):
        raise ValueError("invalid SFB1 cue")
    samples = []
    for i in range(ns):
        off,n,frames,loop = struct.unpack_from("<4I",image,32+nc*8+i*16)
        if (off!=((at+31)&~31) or not n or off+n>total or frames!=2*n or frames%28
                or (loop!=0xffffffff and (loop>=frames or loop%28))):
            raise ValueError("invalid SFB1 sample")
        samples.append((image[off:off+n],loop))
        at=off+n
    if ((at+31)&~31)!=total:
        raise ValueError("invalid SFB1 tail")
    return assemble(cues,samples)


def groups(disc, wanted):
    for key, path in (("SYSTEM0","SOUND/SYSTEM/SYSTEM0.GRP"),("CARD00","SOUND/CARD/CARD00.GRP")):
        if not wanted or key in wanted:
            yield key, disc.read(*disc.find(path))
    lba, size = disc.find("SOUND/MONSTER/SEGRP.MRG")
    if size != 683*0x80800:
        raise ValueError("unexpected monster bank extent")
    for i in range(683):
        key = f"M{i:03d}"  # archive index, not the pre-remap model number
        if not wanted or key in wanted:
            yield key, disc.read(lba+257*i, 0x80800)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("iso", type=Path, help="original disc, or an SFB1 directory with --repack")
    ap.add_argument("fresh_output", type=Path)
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--wav2adpcm")
    ap.add_argument("--repack", action="store_true", help="reuse existing Yamaha bytes, no encoder needed")
    ap.add_argument("--bank", action="append", help="SYSTEM0, CARD00 or M000..M682 (default all)")
    args = ap.parse_args()
    wanted = set(args.bank or ())
    if wanted - {"SYSTEM0", "CARD00", *(f"M{i:03d}" for i in range(683))}:
        ap.error("unknown bank")
    if args.repack:
        inputs = sorted(args.iso.glob("*.SFB"))
        if wanted:
            inputs = [p for p in inputs if p.stem in wanted]
        if not inputs or (wanted and {p.stem for p in inputs}!=wanted):
            ap.error("missing requested SFB1 input")
        manifest=args.iso/"manifest.json"
        pins={row["bank"]:row for row in json.loads(manifest.read_bytes())} if manifest.is_file() else None
        args.fresh_output.mkdir(parents=True, exist_ok=False)
        rows=[]
        for p in inputs:
            original=p.read_bytes()
            digest=hashlib.sha256(original).hexdigest()
            if pins is not None and (p.stem not in pins or
                    (pins[p.stem]["sha256"],pins[p.stem]["bytes"])!=(digest,len(original))):
                raise ValueError(f"SFB1 input disagrees with manifest: {p.name}")
            bank=repack(original)
            (args.fresh_output/p.name).write_bytes(bank)
            row=dict(bank=p.stem, bytes=len(bank), source_sfb_sha256=digest, sha256=hashlib.sha256(bank).hexdigest())
            if pins is not None and "source_sha256" in pins[p.stem]:
                row["source_sha256"]=pins[p.stem]["source_sha256"]
            rows.append(row)
        (args.fresh_output/"manifest.json").write_text(json.dumps(rows,indent=2)+"\n")
        return
    if not args.wav2adpcm:
        ap.error("disc conversion requires --wav2adpcm")
    with args.iso.open("rb") as f:
        disc = Iso(f)
        if hashlib.sha1(disc.read(*disc.find("SLUS_205.15"))).hexdigest() != "bee9fc13d12ab2818822d905d820320fc6427f23":
            raise ValueError("wrong game revision")
        args.fresh_output.mkdir(parents=True, exist_ok=False)
        rows, cache = [], {}
        with tempfile.TemporaryDirectory(dir=args.fresh_output) as tmp:
            for name, data in groups(disc, wanted):
                bank = pack(data, Path(tmp), args.ffmpeg, args.wav2adpcm, cache)
                (args.fresh_output/(name+".SFB")).write_bytes(bank)
                rows.append(dict(bank=name, bytes=len(bank), source_sha256=hashlib.sha256(data).hexdigest(),
                                 sha256=hashlib.sha256(bank).hexdigest()))
        (args.fresh_output/"manifest.json").write_text(json.dumps(rows, indent=2)+"\n")


if __name__ == "__main__":
    main()
