# Dreamcast effect overlays

## Full shared-window link

This is a separate build profile from the two-member C400/C401 pilot. It needs
the audited 683 B, 78 C and one M member objects and direct imports, the
matching KOS overlay SDK, and private original-disc inputs. The resident
contains providers and catalogue metadata, not the member bodies.

1. Compile with `--stock-overlay-pilot --shared-overlay-window --sectl-afs
   <cue-manifest>` in addition to the selected Dreamcast SDK and asset inputs.
2. Run `dreamcast/startup_link.py` with `--entry main --kos-cc`,
   `--overlay-sdk`, `--shared-imports` and `--shared-overlay`. Supply the
   audited direct-import JSON and a complete seed package/AFS directory.
   Without `--shared-bindings`, the output is an address probe
   (`overlay-link-probe.elf`), not a bootable resident.
3. Fixed-link all 762 members using the probe's `bindings.json`. Repack the
   members and author BMODULE.AFS, CMODULE.AFS and MMODULE.AFS at the original
   ordinals. Supply that new package/AFS directory and the probe JSON as
   `--shared-bindings` to the same startup link. Do not stage a resident unless
   `shared-overlay-link.json` records `matched_packages: true`.

All members use the same 56 KiB execution reservation; their logical work
and verified package loans are separate. A successful link verifies imports
and layout, not gameplay rendering, DMA retirement or physical timing.

## Practice clash capture

`DOTR_DREAMCAST_PRACTICE_CLASH` is an unselected integration profile.
Mode 1 preflights all active and ending slots and accepts only matched
group-0 C604/C605 images, with at most one drawable body per frame.
With `DOTR_DREAMCAST_PRACTICE_C513` it can instead admit up to two verified
C513 slots in authored slot order, with no clash slots in the same frame.
`DOTR_DREAMCAST_PRACTICE_C500` and `DOTR_DREAMCAST_PRACTICE_C557` each
admit one verified member of that card, exclusively. C612 stays refused:
the game can request it for multiple units, and the current packet budget
only qualifies one body.
Campaign mode 11 retains its separate C400/C401 admission.
`dreamcast/tests/practice_effect_capture.c` exercises the real manager
with controlled scheduler and device boundaries.

Before selecting the profile, compile the retained C604/C605 packet writers
and rebuild the resident and fixed packages together with their typed
member imports. Stage the matched private effect textures and validate the
authored traversal. Other conditional effects and mixed cohorts are
deliberately unqualified.

## C606–C608 game entries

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
