# C606–C608 game entries

For native effects using `SCRATCHPAD_ADDR`, the resident `ex3d.c` already
provides the 16 KiB aligned CPU workspace; don't allocate another per
module. This does not implement the EE scratchpad DMA channels.

These three modules keep the recovered C bodies from `3d0c39c1`, including
the original draw-call sequence. In a Dreamcast build each exports its own
callable entry (`dotr_c606_step`, `dotr_c607_step`, `dotr_c608_step`).
The production objects bind the projection and alpha calls to the real
resident C in `src/render/ex3d.c` and `src/render/exprim.c`. A combined
SH-4 relocatable link resolves those two references; it does not supply
a loader, matrices, point data or a Dreamcast renderer. Each module needs its own six-point table at module offset
`0x380`. The eight retained resident imports are listed by
`nm -u` below; their names are in `config/symbol_addrs.txt`.

Run from the game root with the Dreamcast SH-4 compiler/binutils on PATH:

```sh
out=$(mktemp -d)
for mod in c606 c607 c608; do
    sh-elf-gcc -DDOTR_DREAMCAST -ml -m4-single -std=gnu17 -O0 -Iinclude \
        -c "src/mod/$mod.c" -o "$out/$mod.o" || exit 1
done
sh-elf-ld -EL -r "$out"/c60?.o -o "$out/entries.o"
sh-elf-nm -g "$out/entries.o"
sh-elf-gcc -DDOTR_DREAMCAST -ml -m4-single -std=gnu17 -O0 \
    -c dreamcast/effects/test_marker.c -o "$out/test_marker.o"
sh-elf-ld -EL -r "$out/entries.o" "$out/test_marker.o" -o "$out/witness.o"
sh-elf-nm -u "$out/witness.o"
clang -DDOTR_DREAMCAST -std=gnu17 -O0 -fsanitize=address,undefined \
    -fno-sanitize-recover=all src/mod/c60[678].c dreamcast/effects/test_marker.c \
    -o "$out/test_marker"
"$out/test_marker"
```

The target link is relocatable; the second link deliberately supplies test
doubles, not production services. The host witness injects tagged synthetic
geometry and projection results and checks each original entry's timing,
per-triangle short-circuit rejection, colors, order and truncated mean depth.
It does not compare rendered output, verify retail assets, or run SH-4 code.
