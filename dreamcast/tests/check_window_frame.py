"""Run the full SH-4 frame writer through the real packet sorter; no Flycast required.

Usage: python3 -B dreamcast/tests/check_window_frame.py ORIGINAL_ELF [sh-elf-gcc [mkdcdisc]]
"""
import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path
from tempfile import mkdtemp

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "dreamcast"))
from effect_entries import image_reader
from resident_data import emit
from resident_names import emit as emit_aliases


def check(image, capture):
    read = image_reader(image)  # checks SHA-1 and file-backed PT_LOAD bounds

    def rect(index):
        return struct.unpack("<Bx4H", read(0x290080 + 10*index, 10))

    # Expected cut lines in local pixels. In particular the map-editor panel
    # and row use absolute negative dimensions, *not* negative tile counts.
    # The fill rectangle is independent of the border: 13/15-pixel margins
    # in the tiled case and truncation of an odd gradient height in case 4.
    cases = [
        (11, 20, 30, [0,5,105,110], [0,5,165,170], (0,0,110,85,0), True),
        (5, 41, 35, [0,5,79,84], [0,5,11,16], (0,0,84,8,13), True),
        (0,-13, -9, [0,30,178,208], [0,24,76,100], (13,15,182,37,1), False),
        (4, 10, 15, [0,12,12,24], [0,12,12,24], None, True),
        (4, 10, 15, [0,12,59,71], [0,12,29,41], (0,0,71,20,14), True),
        (4,-24, 17, [0,12,59,71], [0,12,20,32], None, False),
    ]
    assert len(capture) == len(cases)*4128
    masks = bytearray([255])*len(capture)
    packets = 0
    for case, (style, x, y, xs, ys, fill, bright) in enumerate(cases):
        blob = capture[case*4128:(case+1)*4128]
        used, zqueries = struct.unpack_from("<2I", blob, 4112)
        assert 0 < used <= 4096 and used % 16 == 0 and zqueries == 0
        assert blob[:16] == bytes([0x69])*16
        assert blob[16+used:4112] == bytes([0x69])*(4096-used)
        words = struct.unpack_from(f"<{used//8}Q", blob, 16)
        at = 0

        def packet(prim, pairs):
            nonlocal at, packets
            pairs = [(prim,0), (0x5000c + bool(prim & 0x40),0x47)] + pairs
            length = len(pairs)+1
            expected = [0x10000000 | length, 0x5100000011000000 | (length << 32),
                        0x1000000000008000 | (length-1), 14]
            for val, reg in pairs:
                expected.extend((val, reg))
            for j, val in enumerate(expected):
                # Only U[13:0] and V[29:16] are specified in the UV word.
                mask = 0x3fff3fff if j >= 4 and not (j%2) and expected[j+1] == 3 else -1
                if mask != -1:
                    struct.pack_into("<Q", masks, case*4128+16+8*(at+j), mask)
                if at+j >= len(words) or words[at+j] & mask != val:
                    got = hex(words[at+j]) if at+j < len(words) else "missing"
                    raise AssertionError(f"case {case}, qword {at+j}: {got}, expected {val:#x} (mask {mask:#x})")
            at += len(expected)
            packets += 1

        def xyz(px, py, dx=0, dy=0):
            return ((0x12abcd << 32) | (((0x720+y+py)*16 + dy) << 16)
                    | ((0x6c0+x+px)*16 + dx))

        if fill:
            fx, fy, width, half, color = fill
            rgb = read(0x2be840 + color*8, 8)
            colors = [int.from_bytes(bytes((r,g,b,a)), "little") | 0x3f80000000000000
                      for b,g,r,a in struct.iter_unpack("4B", rgb)]
            blend = []
            if color >= 12:
                mode = 0 if color >= 14 else 2
                blend = [(int.from_bytes(read(0x2d0830+8*mode,8), "little"),0x42)]
            for h in (0,1):
                pairs = blend.copy()
                for v in range(4):
                    pairs += [(colors[h ^ (v//2)],1),
                              (xyz(fx + width*(v%2), fy + half*(h + v//2)),4)]
                packet(0x0c | (0x40 if blend else 0), pairs)

        def textured(index, quad, points, uv_offset=0):
            texture, u, v, r, b = rect(index)
            corners = [(u,v),(r,v),(u,b),(r,b)] if quad else [(u,v),(r,b)]
            rgb = 0x808080 if bright or quad else 0x303030
            pairs = [(0x8000000044,0x42), (0x60f00000+texture,6),
                     (0x14000000+texture,0x14), (0x3f80000080000000 | rgb,1)]
            for (tu,tv), pt in zip(corners,points,strict=True):
                pairs += [(((tv*16+uv_offset) << 16) | (tu*16+uv_offset),3), (pt,4)]
            packet(0x154 if quad else 0x156, pairs)

        for cell in (0,1,2,3,5,6,7,8):
            row, col = divmod(cell,3)
            if xs[col] != xs[col+1] and ys[row] != ys[row+1]:
                textured(59+9*style+cell, False, [
                    xyz(xs[col],ys[row],-8,-8), xyz(xs[col+1],ys[row+1],-8,-8)])
        if case == 2:
            # 0x37 emits a centered badge (low nibble) followed by mirrored
            # side arrows. Their four vertices rotate the atlas rectangle.
            textured(47+7, False, [xyz(56,0),xyz(152,16)],8)
            for side in (False,True):
                outer, inner, x_bias = (207,195,-24) if side else (1,13,8)
                textured(47+3, True, [xyz(px,py,x_bias,8) for px,py in
                                      [(outer,47),(outer,15),(inner,47),(inner,15)]])
        if case == 5:
            textured(47, False, [xyz(3,-15),xyz(67,8)],8)
        assert at == len(words), f"case {case}: {len(words)-at} unexpected qwords"
    print(f"PASS: {len(cases)} frames, {packets} ordered packets, guards and exact returned extents")
    return masks


def main():
    elf = Path(sys.argv[1]).resolve()
    cc = shutil.which(sys.argv[2] if len(sys.argv)>2 else "sh-elf-gcc")
    if not cc:
        sys.exit("sh-elf-gcc not found")
    os.chdir(ROOT)
    parent = ROOT / "build/dreamcast"
    parent.mkdir(parents=True, exist_ok=True)
    out = Path(mkdtemp(prefix="window-frame-",dir=parent))
    print(out, flush=True)
    emit(elf, out/"resident.S")
    emit_aliases(ROOT, out/"dotr_resident_aliases.generated.h")
    flags = ["-ml","-m4-single","-Wa,--isa=sh4","-std=gnu17","-O0","-ffreestanding",
             "-fno-strict-aliasing","-ffunction-sections","-fdata-sections",
             "-DDOTR_DREAMCAST","-DDOTR_DREAMCAST_GAME","-DDOTR_DC_LEGACY_SCREEN_TEST",
             "-Iinclude","-Isrc","-I"+str(out)]
    objects = []
    for src in [out/"resident.S", Path("src/render/exprim.c"), Path("src/duel/szduel_window.c"),
                Path("dreamcast/tests/window_frame.c")]:
        obj = out/src.with_suffix(".o").name
        subprocess.run([cc,*flags,*(["-g"] if src.stem=="window_frame" else []),
                        "-c",src,"-o",obj],check=True)
        objects.append(obj)
    exe = out/"check.elf"
    subprocess.run([cc,"-ml","-m4-single","-nostdlib","-Wl,-e,_main,-Ttext,0x1000,--gc-sections",
                    *objects,"-lc","-lgcc","-o",exe], check=True)
    with (out/"run.log").open("w") as log:
        subprocess.run([cc.removesuffix("gcc")+"gdb","-nx","-q","-batch",exe,
                        "-ex","set endian little","-ex","target sim","-ex","load",
                        "-ex","break *main","-ex","break *dotr_window_frame_result","-ex","run",
                        "-ex","set $r15=0xf0000","-ex","continue","-ex",
                        "dump binary memory frames.bin &captures (&captures + 1)"],
                       cwd=out, stdout=log, stderr=subprocess.STDOUT, check=True)
    masks = check(elf.read_bytes(), (out/"frames.bin").read_bytes())
    if len(sys.argv)>3:
        (out/"mask.bin").write_bytes(masks)
        # Compare only fields specified by the packet format on the BIOS guest.
        (out/"oracle.S").write_text('.section .rodata\n'+''.join(
            f'.global _frame_{name}\n_frame_{name}:\n.incbin "{out/file}"\n'
            for name,file in [("expected","frames.bin"),("mask","mask.bin")]))
        disc = out/"disc.o"
        subprocess.run([cc,*flags,"-DDOTR_WINDOW_DISC","-c","dreamcast/tests/window_frame.c","-o",disc],check=True)
        oracle = out/"oracle.o"
        subprocess.run([cc,"-ml","-m4-single","-c",out/"oracle.S","-o",oracle],check=True)
        subprocess.run(["kos-cc","-Wl,--gc-sections",*objects[:-1],disc,oracle,"-o",out/"guest.elf"],check=True)
        subprocess.run([sys.argv[3],"-N","-n","DotRDC duel windows","-e",out/"guest.elf","-o",out/"guest.cdi"],check=True)


if __name__ == "__main__":
    main()
