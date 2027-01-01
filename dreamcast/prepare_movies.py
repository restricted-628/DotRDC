"""Cook the owner's NTSC-U PSS movies as native MPEG-2 SFD with stereo ADX."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

from disc_map import Iso

NAMES = {"OPMV_US": 3440, "EDMV_A5": 3600, "EDMV_C5": 3600}


def inspect(path, frames):
    data = path.read_bytes()
    if len(data) % 2048 or data[30:38] != b"KOSdecM2" or data[38] not in (1, 2):
        raise ValueError(f"expected sector-padded MPEG-2 SFD: {path}")
    video, audio = bytearray(), bytearray()
    pos = 0
    while data[pos:pos+3] == b"\0\0\1":
        kind = data[pos+3]
        if kind == 0xb9:
            break
        if kind == 0xba:
            pos += 12
            continue
        end = pos+6+int.from_bytes(data[pos+4:pos+6], "big")
        if end > len(data):
            raise ValueError("truncated SFD packet")
        if kind in (0xe0, 0xc0):
            skip = {3:10, 2:5, 0:1}[data[pos+6] >> 4]
            (video if kind == 0xe0 else audio).extend(data[pos+6+skip:end])
        pos = end
    if (data[pos:pos+4] != b"\0\0\1\xb9" or video.count(b"\0\0\1\0") != frames
            or video[:7] != b"\0\0\1\xb3\x28\x01\xc0" or video[7] & 15 != 5
            or audio[4:8] != b"\x03\x12\x04\x02"
            or struct.unpack_from(">II", audio, 8) != (32000, frames*32000//30)):
        raise ValueError(f"expected {frames} native pictures with matching stereo ADX: {path}")
    return hashlib.sha256(data).hexdigest()


def disc_assets(directory):
    rows = json.loads((directory/"inputs.json").read_text())["files"]
    result = {}
    for name, count in NAMES.items():
        rel = "MOVIE/"+name+".SFD"
        movie = directory/"files"/rel
        sha = inspect(movie, count)
        if dict(path="/cd/"+rel, bytes=movie.stat().st_size, sha256=sha) not in rows:
            raise ValueError(f"unmatched movie {rel}")
        result[rel] = sha
    return result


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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("iso", type=Path)
    parser.add_argument("tools", type=Path, help="Xcast HostTools/KOSenc directory")
    parser.add_argument("output", type=Path)
    parser.add_argument("--opening", type=Path, help="already tuned native opening")
    parser.add_argument("--kbps", type=int, default=1600)
    args = parser.parse_args()
    folder = args.output/"files/MOVIE"
    folder.mkdir(parents=True, exist_ok=False)
    files = []
    with args.iso.open("rb") as f:
        iso = Iso(f)
        for name, count in NAMES.items():
            out = folder/(name+".SFD")
            if args.opening and name == "OPMV_US":
                shutil.copyfile(args.opening, out)
            else:
                # PSS carries private interleaved PCM. Keep the exact source
                # picture count and author a 30 Hz clock without frame conversion.
                data = iso.read(*iso.find("MOVIE/"+name+".PSS"))
                with tempfile.TemporaryDirectory(dir=args.output) as tmp:
                    video, audio = Path(tmp)/"raw.m2v", Path(tmp)/"audio.adx"
                    ff = [args.tools/"ffmpeg", "-nostdin", "-v", "error", "-xerror"]
                    subprocess.run([*ff, "-f", "mpeg", "-i", "-", "-an", "-map", "0:v:0",
                                    "-vf", "setpts=N/(30*TB)", "-r", "30", "-pix_fmt", "yuv420p",
                                    "-c:v", "mpeg2video", "-threads", "1", "-bf", "1", "-g", "24",
                                    "-b:v", f"{args.kbps}k", "-seq_disp_ext", "1", "-f", "mpeg2video",
                                    video], input=data, check=True)
                    subprocess.run([*ff, "-f", "s16le", "-ar", "48000", "-ac", "2", "-i", "-",
                                    "-ar", "32000", "-c:a", "adpcm_adx", "-f", "adx", audio],
                                   input=soundtrack(data, count), check=True)
                    subprocess.run([sys.executable, "-B", args.tools/"sfdmux.py", "--mpeg", "2",
                                    video, audio, out], check=True)
            files.append(dict(path="/cd/MOVIE/"+out.name, bytes=out.stat().st_size,
                              sha256=inspect(out, count)))
            print(name, count, files[-1], flush=True)
    (args.output/"inputs.json").write_text(json.dumps(dict(format=1, files=files), indent=2)+"\n")


if __name__ == "__main__":
    main()
