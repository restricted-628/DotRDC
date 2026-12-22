"""Cook the owner's NTSC-U movies for the Dreamcast TM2X/DK4 player."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import tempfile

from disc_map import Iso

NAMES = {"OPMV_US": 3440, "EDMV_A5": 3600, "EDMV_C5": 3600}


def disc_assets(directory, *, native=False):
    """Bind the three complete cooked files to the selected resident report."""
    manifest = json.loads((directory/"inputs.json").read_text())
    rows = manifest["files"]
    paths = {"MOVIE/" + name + ".AVI" for name in NAMES}
    if manifest["format"] != 1 or len(rows) != len(paths):
        raise ValueError("expected the full TM2X opening and both endings")
    by_path = {row["path"]: row for row in rows}
    if set(by_path) != {"/cd/" + path for path in paths}:
        raise ValueError("wrong movie set")
    assets = {}
    for path in sorted(paths):
        row = by_path["/cd/" + path]
        file = directory/"files"/path
        with file.open("rb") as f:
            header = f.read(324)
            # Fixed SDK encoder layout, not an arbitrary RIFF parser.
            frames = NAMES[file.stem]
            if (len(header) != 324 or header[:4] != b"RIFF" or header[8:12] != b"AVI " or
                    struct.unpack_from("<I", header, 4)[0] + 8 != row["bytes"] or
                    header[112:116] != b"TM2X" or
                    struct.unpack_from("<4I", header, 128) != (1, 30, 0, frames) or
                    struct.unpack_from("<2I", header, 176) != ((640, 448) if native else (512, 352)) or
                    struct.unpack_from("<HHIIHHHH", header, 296) !=
                    (0x61, 2, 48000, 1607 * 30, 1607, 4, 2, 1600)):
                raise ValueError(f"unexpected TM2X/DK4 cooker output: {path}")
            f.seek(0)
            sha = hashlib.file_digest(f, "sha256").hexdigest()
        if file.stat().st_size != row["bytes"] or sha != row["sha256"]:
            raise ValueError(f"changed movie: {path}")
        assets[path] = sha
    return assets


def soundtrack(data, frames):
    # Private stream 1 is not exposed as audio by the MPEG demuxer.
    pos = 0
    stream = bytearray()
    while pos + 4 <= len(data):
        if data[pos:pos+3] != b"\0\0\1":
            raise ValueError("invalid PSS packet")
        kind = data[pos+3]
        if kind == 0xb9:
            break
        if kind == 0xba:
            pos += 14 + (data[pos+13] & 7)
            continue
        end = pos + 6 + struct.unpack_from(">H", data, pos+4)[0]
        if end > len(data):
            raise ValueError("truncated packet")
        if kind == 0xbd:
            payload = pos + 9 + data[pos+8]
            if payload+4 > end or data[payload+1] != 0xa0:
                raise ValueError("unexpected private stream")
            stream.extend(data[payload+4:end])
        pos = end
    size = frames * 1600 * 4
    if (struct.unpack_from("<4s5I", stream) != (b"SShd", 24, 1, 48000, 2, 512)
            or struct.unpack_from("<4sI", stream, 32) != (b"SSbd", size)
            or len(stream) < size + 40 or size % 1024):
        raise ValueError("expected matching stereo PCM and 30 Hz picture counts")
    pcm = bytearray(size)
    for p in range(0, size, 1024):
        for i in range(4):
            start = 40 + p + 512*(i//2) + i%2
            pcm[p+i:p+1024:4] = stream[start:start+512:2]
    return pcm


def extract(iso, name, ffmpeg, work, *, native=False):
    source = "MOVIE/" + name + ".PSS"
    data = iso.read(*iso.find(source))
    frames = NAMES[name]
    pcm, yuv = work/"audio.pcm", work/"video.yuv"
    pcm.write_bytes(soundtrack(data, frames))
    width, height = (640, 448) if native else (512, 352)
    # Do not resample the NTSC-U picture in the native profile.
    filters = [] if native else ["-vf", "scale=512:352:flags=lanczos"]
    subprocess.run([ffmpeg, "-v", "error", "-xerror", "-nostdin", "-f", "mpeg",
                    "-i", "pipe:0", "-an", "-map", "0:v:0", "-fps_mode", "passthrough",
                    *filters, "-pix_fmt", "yuv420p",
                    "-f", "rawvideo", yuv], input=data, check=True)
    if yuv.stat().st_size != frames * width * height * 3 // 2:
        raise ValueError(f"unexpected picture count in {source}")
    print(source, hashlib.sha256(data).hexdigest(), frames, "pictures", flush=True)
    return pcm, yuv


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("iso", type=Path)
    cli.add_argument("output", type=Path)
    cli.add_argument("--tools", type=Path, required=True, help="KOSdec tools/.build")
    cli.add_argument("--ffmpeg", default="ffmpeg")
    cli.add_argument("--opening-only", action="store_true")
    cli.add_argument("--native-movies", action="store_true",
                     help="retain 640x448 and use the SDK's offline --detail encoder")
    cli.add_argument("--target-bytes", type=int, default=33100,
                     help="TM2X video budget per frame, not a hard size limit (default 33100)")
    args = cli.parse_args()
    if not 4096 <= args.target_bytes <= 33100:
        cli.error("use a video target from 4096 through 33100 bytes")
    directory = args.output/"files/MOVIE"
    directory.mkdir(parents=True, exist_ok=False)
    rows = []
    with args.iso.open("rb") as f:
        iso = Iso(f)
        for name in NAMES:
            with tempfile.TemporaryDirectory(dir=args.output) as tmp:
                pcm, yuv = extract(iso, name, args.ffmpeg, Path(tmp), native=args.native_movies)
                audio = Path(tmp)/"audio.dk4"
                avi = directory/(name+".AVI")
                subprocess.run([args.tools/"dk4enc", pcm, audio], check=True)
                shape = ("640", "448") if args.native_movies else ("512", "352")
                subprocess.run([args.tools/"tm2xenc", *shape, yuv, audio, avi,
                                str(args.target_bytes), *(["--detail"] if args.native_movies else [])],
                               check=True)
                rows.append(dict(path="/cd/MOVIE/"+avi.name, bytes=avi.stat().st_size,
                                 sha256=hashlib.sha256(avi.read_bytes()).hexdigest()))
            if args.opening_only:
                break
    with (args.output/"inputs.json").open("x") as manifest:
        json.dump(dict(format=1, files=rows), manifest, indent=2)
        manifest.write("\n")


if __name__ == "__main__":
    main()
