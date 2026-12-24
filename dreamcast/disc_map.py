"""Build the original LBA -> named file map from the owner's NTSC-U ELF."""
import json
import hashlib
from pathlib import Path
import struct
from effect_entries import image_reader


class Iso:
    """Read single-extent files from the owner's cooked (2048-byte sector) image."""
    def __init__(self, f):
        self.f = f
        pvd = self.read(16,2048)
        if pvd[:7] != b"\x01CD001\x01" or int.from_bytes(pvd[128:130],"little") != 2048:
            raise ValueError("expected cooked ISO9660 PVD")
        self.root = self.extent(pvd[156:190])

    def read(self,lba,size):
        self.f.seek(lba*2048)
        data = self.f.read(size)
        if len(data) != size: raise ValueError("short original ISO extent")
        return data

    @staticmethod
    def extent(record):
        if record[1] or record[25]&0x80 or record[26:28] != bytes(2):
            raise ValueError("unsupported ISO extent")
        return struct.unpack_from("<I",record,2)[0], struct.unpack_from("<I",record,10)[0]

    def find(self,path):
        entry = self.root
        for part in path.replace("\\","/").strip("/").upper().split("/"):
            data = self.read(*entry)
            pos = 0
            while pos < len(data):
                length = data[pos]
                if not length:
                    pos = (pos//2048+1)*2048
                    continue
                record = data[pos:pos+length]
                if len(record)<34 or len(record)<33+record[32]: raise ValueError("bad ISO directory record")
                pos += length
                if record[33:33+record[32]].split(b";")[0] == part.split(";")[0].encode("ascii"):
                    entry = self.extent(record)
                    break
            else: return None
        return entry

# Replaced by the retained scene owners, not by identically named AFS files.
TEXTURE_MERGES = frozenset(f"DATA/{stem}.MRG" for stem in (
    "PICTURE", "PICMINI", "PICPACK", "TEXSYS", "TEXEFF", "TEXANM", "TEXEVE", "TEXETC"))


def scene_assets(report, seed):
    """Resolve scene digests before adding the new same-link overlay set and boot."""
    from storage.tools.verify_disc_layout import read_manifest
    scene = report["native_scene"]
    selected = dict(scene["disc_asset_sha256"])
    native = scene.get("native_textures")
    if native and any(name.upper() in TEXTURE_MERGES for name in selected):
        raise ValueError("native scene still selects a legacy texture merge")
    for path, (_, digest) in read_manifest(seed).items():
        name = path[4:]
        if not name.startswith(("DATA/", "MODEL/", "SOUND/")) or name.endswith("MODULE.AFS"):
            continue
        if native and name.upper() in TEXTURE_MERGES:
            continue
        selected.setdefault(name, digest)
    return selected


def emit(elf, out, disc=None, *, native_textures=False):
    span = image_reader(Path(elf).read_bytes())
    if disc and hashlib.sha1(disc.read(*disc.find("SLUS_205.15"))).hexdigest() != hashlib.sha1(Path(elf).read_bytes()).hexdigest():
        raise ValueError("disc does not contain the selected US executable")
    rows = []
    end = -1
    for i in range(97):
        name, _, first, _, last, _, count, _ = struct.unpack("<8I", span(0x293090+32*i, 32))
        path = span(name, 128).split(b"\0", 1)[0].decode("ascii")
        if first <= end or count != last-first+1 or not path.startswith("\\") or not path.endswith(";1"):
            raise ValueError(f"invalid original ISO extent at row {i}")
        end = last
        if native_textures and path[1:-2].replace("\\", "/").upper() in TEXTURE_MERGES:
            # Preserve file-number ordinals without allowing LBA or name lookup.
            first,count,path = 0,0,""
        elif disc:
            e = disc.find(path)
            if e: first,count = e[0], (e[1]+2047)//2048
            else: first,count,path = 0,0,""
        # Keep the row ordinal and extent; only the source-image reader needs
        # the original root separator and ISO version suffix.
        relative = path[1:-2].replace("\\", "/") if path else ""
        rows.append(f"    {{{json.dumps(relative)}, {first}u, {count}u}},")
    keys = (0x2b8f00,0x2b8f05,0x2b8f07,0x2b8f0d,0x2b8f13,0x2b8f18,
            0x2b8f2c,0x2b8f32,0x2d063d,0x2d0648,0x2d064d,0x2d0655,0x2d0680,0x2d0686)
    # Rebuild the four sound-group pathname pointers in SH-4 address space.
    se = struct.unpack("<4I",span(0x295090,16))
    keys += (0x2d0930,0x2b9090,0x2b90b0)+tuple(dict.fromkeys(se))
    strings = "".join(f'char D_{k:08X}[] = {json.dumps(span(k,64).split(bytes(1),1)[0].decode("ascii"))};\n'
                      for k in keys)
    strings += 'char *seGroupFileNames[4] = {'+', '.join(f'D_{k:08X}' for k in se)+'};\n'
    strings += 'char s_szReadPCMListAtFirst[] = '+json.dumps(span(0x28c230,32).split(bytes(1),1)[0].decode("ascii"))+';\n'
    Path(out).write_text('#include "dreamcast/file_disc.h"\n'+strings+
                         'const struct dotr_disc_file dotr_disc_files[97] = {\n'
                         + "\n".join(rows)+"\n};\n")


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description="Select scene assets, excluding boot and overlay packages")
    parser.add_argument("report", type=Path)
    parser.add_argument("seed", type=Path, help="previous /cd input manifest")
    args = parser.parse_args()
    print(json.dumps(scene_assets(json.loads(args.report.read_bytes()),
                                  json.loads(args.seed.read_bytes())), indent=2, sort_keys=True))
