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

## Overlay draw coverage

Run `python3 dreamcast/effects/render_source_progress.py` to count whole
draw paths. A shared helper alone does not qualify a member. The selected
profile uses the model marker for M000 and the particle pool for B096.
The other 48 users of the same particle step still have separate draw work;
do not select the pool switch globally. B096 needs the cooked BATPOOL.PVR
in UI with the pinned digest in battle_pool.c. Rebuild the import list and
resident together after selecting either member.

## Practice clash capture

Select the private effect assets with `compile_c.py --practice-effect-assets
<asset-root>` in addition to the existing opening and first-Practice
bundles. The asset root contains the eight verified `UI/*.PVR` files from
`effects/practice_profile.py`. The compiler authenticates the assets
and SH4DER archive, registers the packet writers, and regenerates the
lesson pages from the supplied retail ELF. The guarded board remains
the default without this option.

Run `dreamcast/effects/build_practice_members.py` with the selected compile,
current 762-member source audit and rooted baseline objects. It rebuilds
the six typed Practice bodies and the two native opening bodies. Pass
its `members.json` to the shared-window address probe, then fixed-link and
package from its `audited/` directory. The linker refuses untyped
Practice members and an unmatched final package ledger. The probe is
not bootable.

`DOTR_DREAMCAST_PRACTICE_CLASH` enables the scoped capture. Mode 1
preflights all active and ending slots and accepts only matched
group-0 C604/C605 images, with at most one drawable body per frame.
With `DOTR_DREAMCAST_PRACTICE_C513` it can instead admit up to two verified
C513 slots in authored slot order, with no clash slots in the same frame.
`DOTR_DREAMCAST_PRACTICE_C500` and `DOTR_DREAMCAST_PRACTICE_C557` each
admit one verified member of that card, exclusively. The selected C612
route admits up to two verified slots and borrows unused opaque packet
storage; the combined field still counts against the existing capacity.
Campaign mode 11 retains its separate C400/C401 admission.
`dreamcast/tests/practice_effect_capture.c` exercises the real manager
with controlled scheduler and device boundaries.

Rule 023 has a separate mixed cohort: up to 22 C523 emitters and one C603
breakup, rechecked by slot identity after callbacks. Its particles and nested
card group share the retained field span and may borrow unused opaque space.
Keep other unaudited mixed cohorts and unsupported member IDs refused. The
selected build and package checks do not establish the authored
walkthrough or the separate starter return and packed slot-30 handoff.

## C606–C608 game entries

The fixed overlays' two packet projectors share a 256-byte SH-4 work area,
separate from the resident model code's old 16 KiB scratch area. Each call
has one 64-bit tag word and can transform at most sixteen XYZW vectors.
Both calls finish before returning; no device or callback retains that
storage. The build rejects other uses of the old address spelling in module
sources and rejects old rooted objects that still import the model scratch.

These three modules keep the recovered C bodies from `3d0c39c1`, including
the original draw-call sequence. In a Dreamcast build each exports its own
callable entry (`dotr_c606_step`, `dotr_c607_step`, `dotr_c608_step`).
The selected Practice build submits these triangles to the ordered PVR
list without a GS packet or PS2 order table. Each entry keeps its own
six-point table, rotation and 60-tick lifetime. The shared untextured
renderer uses at most 224 bytes of the existing frame span. Practice admits
one authenticated marker at a time; this is not a general mixed-effect draw.
Run `sh dreamcast/tests/check_native_markers.sh` with the selected KOS
environment for the SH-4 entry, clipping, ordering and retirement checks.

To inventory remaining direct renderer imports in **all** rooted objects,
run `python3 dreamcast/effects/render_sites.py members.json probe sites.json`
with the selected `sh-elf-objdump` on PATH. The tool verifies per-member
source and object hashes. Relocations identify compiled dependencies;
they do not establish invocation counts or visual parity.

The unselected reference objects bind the projection and alpha calls to the real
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

### B023 battle gusts

The Dreamcast member only visits its 150 booked particles. The retail draw
visits 160: the last ten probe the random table and following workspace.
`DOTR_B023_NATIVE_GUST` captures the live puffs without texture lookups,
GS packets or an order-table address. The frame supplies one camera and
lens. Each accepted puff has a depth key and a 96-byte PVR sprite run.

The actual attacker maps to MONSTER physical 102, effect-texture slot 0.
After verified transfer, bind the eight 32×32 views on its single 8 KiB
PAL8 surface and reserve the adjusted palette until the last render.
Its source alpha never exceeds 60/128: scaling it in the palette preserves
the particle fade above unity without clamping the vertex gain. Submit the
runs in battle order, not grouped by texture cell. The battle scene still
needs to own this selection and the actor motion-blur draw. B023 remains
open; the comparison switch alone does not enable it for gameplay.

Run `sh dreamcast/tests/check_b023_gust.sh` with the selected SDK, and
`python3 dreamcast/tests/check_b023_asset.py DISC` for the retail counts,
model lookup and all eight cell views.

### Shared battle model trails

The original B modules have 175 direct call sites in 113 members for the two
motion-blur request functions. A request saves a pose; it does not itself draw
a model. At the ordinary model boundary, take that model's trails. At the
later sorted boundary, take only alternate trails. Use a fresh
`dotr_model_trail_pass_t` at each authored boundary. Capacity refusal does not
age or retire anything; replay of an already captured pass does not tick it.

Resolve each pose with the matching leased model and the live filter once.
The Compact draw can prepare from those saved inputs without accessing the
live slot again. This is a producer interface, not selection of a battle
renderer: the scene still owns ordered submission, tint and lease retirement.
Run `sh dreamcast/tests/check_motion_blur.sh` and
`sh dreamcast/tests/check_model_trail_inputs.sh` with the selected SDK.

### B272 battle sprites and model-effect textures

B272's `DOTR_B272_NATIVE_SPRITE` branch captures all three spark handlers
as model-texture sprites, with the original rotations, UV flips and depth
ordering. Run `sh dreamcast/tests/check_battle_sprite.sh /path/to/sh-elf-gcc`
with the selected KOS_BASE. This is not a battle-mode selector: the presenter
still needs the attacking model's category-five textures 0 and 1 (registered
by SzModel), and must keep them through the matching rendered frame. The
category-four initialization request is not a substitute for these images.

Run `python3 dreamcast/graphics/tools/cook_battle_textures.py <usa.iso> <new-private-dir>`
to produce the shared battle texture pack. Verify it with
`python3 dreamcast/graphics/tools/check_battle_textures.py <usa.iso> <private-dir>`.
The range map binds the attacking physical model and effect-texture slot, never
the B-module number. It covers 1,618 bindings in 683 model records: 234 distinct
source images, with texture and palette payloads stored separately and shared by
digest. Each transfer is sector-aligned, at most 32 KiB, and carries its own
logical length and hash. The complete 5,298,176 bytes are disc storage, not a
VRAM reservation. Load only needed slots; keep PAL8 banks and sampled surfaces
until render retirement. Preserve the distinction between the authored rectangle,
uploaded pixels, sampler period and padded PowerVR backing. This tool neither
selects a scene nor reserves a palette bank. Keep the generated pack private.
Generate the SH-4 lookup with `battle_texture_plan.py <private-dir> <output.inc>`
in the same tools directory. Repeated `--model N` options restrict the linked
images and ranges to those physical models. It authenticates both the sampler
map and its pack. `sh dreamcast/tests/check_battle_texture_plan.sh <private-dir>
<sh-elf-gcc>` checks all 5,464 lookups and a restricted selection on the SH-4
simulator. A missing slot returns NULL, never the previous model's binding.

`battle_texture_transfer` takes that plan, a slot and caller-owned unsampled
VRAM. It reads one band at a time to the final address, checks the retired bytes
and sector tail, and reads PAL8 colors separately through the game file queue.
Only `take` publishes the surface. For compact VQ, sample via the SDK's texture
address, not the upload address. The caller owns palette activation and the last
render ticket; this transfer does not install a renderer. Exercise its failure
and cancellation paths with `sh dreamcast/tests/check_battle_texture_transfer.sh
<sh-elf-gcc>` and the selected `KOS_BASE`.

### B540 battle disc (comparison build)

With `DOTR_B540_NATIVE_SPOT` on the Dreamcast B540 member, its additive disc
records a native PowerVR run instead of constructing 36 immediate triangles.
Prepare the material once with `dotr_b540_bind_spot`. The scene owns the
packet storage and opens and finishes a capture between ordering barriers.
Other complete native runs can share that capture; equal keys replay in
reverse insertion order. A rejected wedge ends the pair. A full disc uses
one header and 72 vertex records (2,336 bytes); 36 independent triangles
would use 108 vertices with the same header.

Run `sh dreamcast/tests/check_b540_spot.sh /path/to/sh-elf-gcc` with
`KOS_BASE` set to the selected SDK. It compares the two member branches
on the SH-4 simulator, including clipping, gain, order and capacity failure.
The battle scene does not enable this path yet. Its sword trail inserts a
group at a separate ordering barrier; its billboard, particles and earlier
framebuffer-sampling draw still need native producers and matching texture
lifetimes. The test does not establish on-screen blending or hardware speed.

### Sword-trail projections

The 13 fixed B overlays with the same sword-trail loop now project the
midpoint and both edges once per spline station on Dreamcast. Only the last
two stations stay live. At 28 stations this is 84 projections, down from
216. A rejected point invalidates only the halves that reference it. The
original writer emits the first edge then the second with no inner ordering
table; only the completed group enters the outer list at key zero.

Run `sh dreamcast/tests/check_sword_sections.sh /path/to/sh-elf-gcc` with
`KOS_BASE` set. The B540 comparison exercises both UV formats, all six
authored lengths, camera clipping and fade levels against the original loop.

B540 uses category 4 texture 15 (TEXEFF), U=142..173 and V=84.
`python3 dreamcast/graphics/tools/cook_b540_trail.py DISC OUTPUT`
extracts a sector-sized 64×16 twiddled ARGB1555 surface from the verified
NTSC-U source, including the real neighbours for bilinear filtering. The
same UVs become U=6..37, V=4 in the crop. The texture is not a stock disc
input: the native material and whole-group PVR submission are not wired.
