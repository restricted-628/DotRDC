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
   For checked Flycast audio with the standard KOS archive, pass
   `--flycast-restart` and the SDK's normal `kos-cc` on both links. This
   compiles the SDK stream object locally; do not also inject a carrier.
   Without `--shared-bindings`, the output is an address probe
   (`overlay-link-probe.elf`), not a bootable resident.
3. Fixed-link all 762 members using the probe's `bindings.json`. The following
   command takes the same import audit as step 2, the directory of rooted
   `<member>.o` files and a **new** output directory. It verifies the fixed
   ELFs and writes compact packages and the three AFS archives at the
   original ordinals:

   ```sh
   python3 dreamcast/effects/link_shared_members.py "$probe" "$imports" "$objects" "$run" --sdk "$KOS_BASE"
   ```

4. Supply that new package/AFS directory and the probe JSON as
   `--shared-bindings` to the same startup link. Do not stage a resident unless
   `shared-overlay-link.json` records `matched_packages: true`.
5. For `dreamcast/budget/preflight.py` use the final ELF and map with
   `--require-mmu-off --overlay-project "$run/overlays.json"`. This input
   references the fixed ELFs; `package/project.json` is a different receipt.

All members use the same 20 KiB execution reservation, starting on a 4 KiB
boundary. The linker and loader take the size from `shared_window_layout.WINDOW`.
Check the loaded extent including BSS, not the on-disc package size. The
reservation must contain whole 32-byte cache lines. Member work and
verified package loans are separate. A successful link verifies imports
and layout, not gameplay rendering, DMA retirement or physical timing.

## Overlay draw coverage

Run `python3 dreamcast/effects/render_source_progress.py` for one source
total across all 762 members, including verified non-drawing controllers.
A shared helper alone does not qualify a member. The selected
profile uses the model marker for M000 and the sprite pool for B096.
B008 and B086 use camera-facing rows, B517 also spins whole clouds, and
B276, B278, B515, B548, B595 and B618 use tilted quads. B038 and B356
also use a 32 KiB additive strip (BATSMOKE.PVR) loaded on demand.
B350 and B538 select corners per particle. B350 and B425 share
BATDARK.PVR (16 KiB). B227 and B514 use the
native emitter rows and both need BATRING.PVR (32 KiB). B197
uses BATRISE.PVR (8 KiB) and the three-pose battle trail below.
Check selectors and draw order with
`check_battle_jitter.py --emitter-baseline <prior-objects> --emitters-only`.
The original fourteen plus B227, B514, B520 and B760 share
BATPOOL.PVR. Prepare it before the first active member advances; it must
not depend on B096 running first. Each invocation owns its own span; this does
not admit mixed effects. Do not select the pool switches globally. Rebuild
the imports, resident and packages together after changing the selection.

Run `render_sites.py members.json audited sites.json --batches batches.json --check-progress`
with the selected rooted objects to group all remaining legacy relocations by
source shape and check the exact member list against source sign-off.
Add `--families families.json` for disjoint review groups. The planner
chooses a controller that covers the largest remaining set of whole draw
signatures and groups its subsets with it. The media list flags separate
sampler, feedback and model-shot imports. Grouping does not approve a port.
Review texture bindings and indirect calls separately. From the
repo root run `python3 dreamcast/tests/check_battle_jitter.py SDK audited`
for the SH simulator controller and packet checks.

Line particles test their frame clock after incrementing the signed age,
even during the spawn delay. A zero rate advances the cell only at age
zero. Keep that rule separate from ordinary emitters that replace a zero
period with one. The line clock fix alone does not close any drawing path.

### Shared packet hot paths

Use the SH4ZAM position batch only for known W=1 points. Preserve homogeneous
W for other inputs. The SH4DER flare guard operates on the 1/16-pixel grid
before crop intersections. A fixed card priority replaces the perspective
divide, not validation of the clip coordinates.

Both packet sorters preserve descending depth and newest-first ties. They
operate in the CPU capture arena, before submission. The aligned mover
copies whole 32-byte lines in overlap-safe order; it is not a VRAM writer.
Run `python3 dreamcast/tests/check_battle_jitter.py SDK OBJECTS --order-only`
for byte comparisons, including tied keys, capacity refusal and overlapping
copies. `--c-scenes-only` checks crop edges, frame layouts and projection.

### Battle mesh controllers

`B_MESH` and `B_CONTROLLERS` select 578 whole group-1 controllers.
The members own their animation clocks, joint queries and RNG. Shared
SH-4 transforms and the ordered strip writer handle meshes, waves,
single- and two-color lines, projected sprites and particle tracks.
`cook_battle_pool.py DISC OUT` produces `UI/BATMESH.PVR` (5,353,472
bytes, 226 views). Bind by physical model and slot, not card number.
Handles 1–8 select local views; 9–24 select shared CEFFECT sheets.
Wave and ring views bake their horizontal repeat masks into small strips.

Prepare only required views before invocation. Keep the union of used
views through the last render retirement. The simulator's `--c-scenes-only`
check covers both recipe types. Compare dense grids, texture seams,
feedback, and the approximation of subtractive blending on target.
Feedback samples the previous displayed image. Ordered groups preserve
submission order at a common key, including back-layer masks. Short VQ views on B135 and B546 are expanded offline for whole-sector direct uploads.

The 136 model-shot controllers record up to three independent views in
one retained frame. Each borrows space after the previous view's opaque
packets and post pass. The 28 post writers run synchronously; never
keep a callback across a member swap. A color render and its optional
silhouette reuse one scratch buffer in ticket order. Alpha compositing
uses the silhouette to distinguish holes from black model pixels.
Check combined lane capacity, live VRAM and shot timing on target.

Generate a fresh entry-rooted baseline when changing the B size profile.
The wrapped B build uses strict `-Os -ffp-contract=off`; neither that flag
nor the size of a relocatable object qualifies an effect for presentation
or changes the fixed window.

### Two-corner bursts

B100, B141, B261, B587, B599 and B643 keep the joint, timer and random
sequence in each controller. The selected bodies pass the two world
corners explicitly, including B261 (never rely on adjacent stack locals).
The renderer transforms them together, discards invisible rectangles,
and orders by the projected midpoint or the authored front override.
Two stable six-bit radix passes use the unpublished part of the retained
span. Equal keys are newest first. Each visible sprite, including its
individual colour, costs 96 bytes. The packet control exercises 2,016
sprites; actual available space still depends on the rest of the frame.

The seven ranges in BATBURST.PVR are shared by authenticated model/slot
identity. Each family requests only its own two or three sheets. Five
are ARGB4444 with the palette resolved offline, one is ARGB1555, and
one is VQ with a full sector-aligned codebook. Distinct prepared sheets
stay live until the arena drains. Total if all seven coexist: 169,984
bytes. Select only with the matching cooker output. Compare the six
controllers with `check_battle_jitter.py SDK audited --burst-baseline prior`
using pre-conversion entry-rooted SH-4 objects for `prior`.

### Camera-facing particles and rings

B425, B428, B520, B547, B615, B760 and the five radial controllers below
use `DOTR_BATTLE_NATIVE_ORBIT`.
The entry owns the simulation and random sequence. The resident rotates a
plane once per sample row, or anchors one edge for the directed sparks.
Textured quads and untextured gradients share the same depth sort and
retained translucent span. Two stable six-bit passes store the sort keys,
material IDs and indices in the unpublished vertices' unused offset colours.
The writer clears them before submission. Available frame space for vertices
and material headers, not the jitter index array, limits the capture.

The cooker verifies three aliases against BATPOOL, BATDARK and BATBLM1.
BATORBIT.PVR adds seven directly readable ranges (128 KiB total). A single
controller needs at most three sheets, 48 KiB including the shared ones.
Previously sampled sheets remain live until the pool drains. Run
`check_battle_jitter.py SDK audited --orbit-baseline prior --orbits-only`
with pre-conversion entry objects for the eleven controller comparisons.
Use repeatable `--orbit-member bNNN` to run a subset.

B236, B396, B549, B606 and B631 also require the 64 KiB BATRAD.PVR pack.
The renderer selects only the current controller's sheets. B236 uses a
64×128 crop of atlas 15 for the graded band. B396 uses a distinct 32×128
model image. B549 reuses B428's padded image and B631 reuses B425's
128×128 image with a separate 128×32 spark strip. B606 shares the smoke
and particle sheets. As with BATORBIT, keep sampled ranges through the
last render completion; these packs are private build inputs.

The preparation query returns either shared sheet flags (bits 0–11) or
an exclusive recipe (B number in bits 12–21, its complement in 22–31).
Use the same recipe number in the controller allowlist and slot table. Never OR
recipes to request simultaneous controllers. The manager authenticates
one owner; the texture selector does not authorize drawing.

### Streaks, sparks and discs

B269, B447, B489 and B496 select `DOTR_BATTLE_NATIVE_FOUNTAIN`. Their
resident shares the orbit depth sorter, then emits the first-submitted
key-zero disc in reverse triangle order. B489 has only streaks. The
cooker checks that B269 can borrow BATBLM1 and B489 can borrow B615's
BATORBIT sheet. BATLINE.PVR contains only the two other 16 KiB sheets,
B447 then B496. B447 also uses BATPOOL. Keep all sampled sheets live
through the last render completion.

B057 and B416 use the same selection for drifting billboards. The
respawn clock samples the old cell before updating the position and
still consumes the authored random sequence while invisible. BATDRIFT.PVR
stores B057's streak and eight frames (6 KiB) followed by B416's first
sheet (16 KiB). B416 reuses BATPOOL for its subtractive layer; each
affected quad uses invert, add, invert with the same depth and coverage.
The setup-only spark and ring populations still consume RNG but request
no textures.

B545 uses BATLINE's B447 sheet for three populations, including a fixed
second-row cell. Its key-zero framebuffer sprite sorts after the disc
and before field cards. The retained frame stores a byte offset, not a
framebuffer pointer. Replay checks the preceding displayed ticket and
budgets 40,992 bytes of TA data for each 640×448 history pass (field
and optional late UI blur). Run `python3 dreamcast/tests/check_field_feedback.py`
for ordering and interleaved-word controls.

B047, B102 and B600 combine the same field history with scrolling
cylinders. BATBEAM.PVR holds two repeating 128×128 sheets (B102 and
B600 share one), then five clamped 32×64 B102 cells in 16+4 KiB reads.
B047 and B600 share B057's 2 KiB fixed streak. Each rim is projected
once per row, closing at point zero but using the far U for the last
quad. Keep depth sorting across the beam and streaks. B047 can reach
3×19×32 beam quads plus 256 streaks. The existing shared opaque space
has to accommodate that workload; packet overflow refuses the frame.

Compare the ten entry objects through retirement with
`check_battle_jitter.py SDK audited --fountain-baseline prior --fountains-only`.
The prior objects must include the zero-rate line animation fix.

B103, B244, B274 and B419 share a depth-sorted shower of streaks,
growing trails, animated bands and radial discs. Their key-zero flash
precedes the history blend on replay. BATSHOW.PVR contains three line
sheets, two bands and two cropped trails. B244/B419 reuse line cell 3
for the trail (48 KiB total); B103/B274 each read 56 KiB. Selected
sheets remain pinned through pool close.

For these four reference objects compile the current controller without
DOTR_BATTLE_NATIVE_FOUNTAIN, with DOTR_DREAMCAST_MODULE. The old SH-4
objects can divide by zero on the first trail and overwrite the second
corner depth with the fourth. The corrected reference advances a
zero-period trail at age zero *before* incrementing age, unlike a line.

### Arc, ribbon and lightning effects

The ARC entries in `practice_profile.py` share native draw routines in
`battle_arc.inc`. The controller owns the timers, work and random sequence.
Prepare only the selected recipe before invoking it. Cook BATARC.PVR,
BATCOL.PVR and BATBOLT.PVR with the pool sheets; the verified texture
ranges go to their final VRAM surfaces and stay live until pool close.
Sorting uses one span per invocation. Triangle compaction and subtractive
passes share that span, so budget for the expanded packets, not just the
number of source primitives.

B164, B210, B609 and the B_FLARES set also sample a model snapshot. Only the selected
`DOTR_BATTLE_FLARE_OWNER` profile admits them. Borrow unused actor
coverage storage, record the held opaque model during the actual call
and replay its additive or alpha fan at key zero, before any earlier
zero-key fades. Prepare the render target
before main submission; abort waits for the writer, publication waits
for the reader. Missing leases, nonopaque models and exhausted lanes
are errors. Run `check_native_model_shot.sh` and `check_battle_world.sh`.

For the controlled comparison, compile matching reference entry objects
with DOTR_DREAMCAST_MODULE but without DOTR_BATTLE_NATIVE_ARC. Run
`check_battle_jitter.py SDK audited --arc-baseline prior --arc-disc PATH --arc-only`
with your original disc image. Repeat `--arc-member bNNN` to restrict the
set. The fixture compares state and primitives with a controlled camera;
it does not establish scene fit or display correctness.

### Weather and campaign effects

C020 rain and C034 light bands use the battle pool's untextured
ordered span. Exercise the actual controllers and capacity checks with
`check_battle_jitter.py SDK audited --weather-only`.

C006, C015, C022, C026, C027, C030, C031 and C051 use the same ordered span with
`UI/CRAIN.PVR` from `cook_battle_pool.py`. Rebuild the pool and member
set together. The nine direct-read views total 108 KiB; each controller
requests at most 20 KiB, sharing already resident views until close.
C051 uses point sampling, C030 turns its panel, and C027/C031 keep
the three additive draws with a single projection per glow quadrant.
Run `check_battle_jitter.py SDK audited --rain-only` for the eight full
controller schedules with controlled camera, media and device endpoints.

`--campaign-map-models` selects C402 screen motes, C403 ship wake and
C404 place glows. The map scheduler checks every slot separately from
the opening's C400/C401. Cook `UI/MAPFX.PVR` and `campaign_map_fx.inc`
together with `cook_map_effects.py DISC audited` for the controller test:
`check_battle_jitter.py SDK audited --map-effects-only`. The selected
build generates both automatically. A single 16 KiB direct VRAM read
supplies two PAL8 views; reserve PAL4 banks 41–47 for their colors.
Effects use the largest unused opaque, sorted or cutout tail. Snapshot
them after the leader composite, before the cloud and HUD. Retire every
sampled bank before releasing the map texture.

### C scene effects

The source inventory covers 76 drawing C controllers and two non-drawing
ones (C000 and C572). This does not certify a disc or visual parity.
The selected C bodies use strict `-Os -ffp-contract=off` (including the
opening and optional map). Regenerate the resident and member packages
together: a size change can change compiler-helper imports. The SH4ZAM
position path assumes W=1 only for known positions, not homogeneous
vectors. SH4DER rejects strips with no area; equal-depth quads still play
newest first. Header reuse ends at a placement change or pool close.

For the final 33 controllers, `practice_profile.C_SCENES` selects matching
fixed members and checks their resident imports. One authenticated pool
recipe per frame resolves its textures before invocation. The member
retains the animation clock; the resident sorts the captured geometry,
batches adjacent materials and inserts delayed card bindings. C035, C062,
C063 and C625 sample the last displayed image, not a stale VRAM address.
Compare darkening against the original reverse subtract on target.

`cook_battle_pool.py DISC OUT` also produces `UI/CEFFECT.PVR` (1,196,032
bytes). Only selected views are read, directly into final VRAM in ranges
up to 32 KiB. Views accumulate until pool close, so budget for the union
of effects used, including the summon actor and system page. Run
`dreamcast/tests/check_battle_jitter.py SDK audited --c-scenes-only`
with Python for SH-4 packet and lifetime controls, and
`dreamcast/tests/check_field_feedback.py` for host display checks.

### C-module sheet planning

`python3 -B dreamcast/graphics/tools/cook_c_effect_sheets.py DISC OUT --card 507 --card 544`
packs shared category-4 material once, with sector-aligned SHA-256 ranges
of at most 32 KiB. Omit the card arguments for the whole review set.
`c-effect-sheets.json` records full-sheet bytes and separate category
requests. This is an offline input, **not** a request to allocate every
sheet, a substitute for cropped samplers, or an enabled renderer.
Check with `dreamcast/tests/check_c_effect_sheets.py DISC`. Compile
`dreamcast/tests/c059_bindings.c` with the same SH-4 member flags to
check the ten material offsets against C059's five sampled IDs.

### B636 swaying sparks

B636 uses three 128×64 additive sheets in BATSWAY.PVR. The arena reads
each 16 KiB range directly into its own texture. The shared jitter pass
turns the corners about the vertical axis once per node, then uses 6,
18 or 12 samples from the original noise tables. These are separate from
BATPOOL and do not enable mixed B-module admission.

### Ripple bursts

B048, B204, B226, B243, B253, B474, B578, B604, B619, B622 and B639 use
`DOTR_BATTLE_NATIVE_RIPPLE` in the selected profile. Their three shared
model slots use BATRIP.PVR (32 + 16 + 16 KiB), independently of BATPOOL.
The arena reads directly into final texture storage before ticking the
effect and retains it until the arena's last frame retires.

The grid writer projects 17 rows once each, retaining two rows. Sprites
and mesh cells share the same depth order and expand in place in the
ordered frame span. No mixed-owner admission or increase in TA reservation.
Add `--baseline <original-rooted-objects>` to the simulator command above
to compare all eleven entries against their unconverted counterparts with
controlled game services. This checks animation, all particle inputs and
sampled grid inputs, not hardware fill rate or actual scene capacity.

### No-draw members

B737 and C000 are distinct finish-only entries. They return 8 on admission;
neither is a fallback for an unknown ID. C572 is gravity movement, not a
camera effect. The shared Practice scheduler advances up to 22 moves in
slot order without binding HUD textures or opening a draw callback. Each
holds its target busy for 32 ticks. Mixed drawing cohorts remain refused.

Run `sh dreamcast/tests/check_effect_entries.sh CC ELF ISO` with the SH-4
compiler and original NTSC-U inputs. This checks the native entries and
manager with controlled file callbacks; the third argument may also be the
directory of extracted modules. The shared-window cohort checks are in
`dreamcast/tests/practice_effect_capture.c`.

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
runs in battle order, not grouped by texture cell. The selected B023 uses
the shared battle sprite writer and held actor trails. The dedicated
gust switch is for comparison, not a second producer.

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
live slot again. For B197, the battle actor renderer consumes up to three
ordinary poses on physical model 375 before the live draw. It emits them
in order with source alpha and no depth writes. A tight ordered span can
borrow unused contiguous opaque space without retaking the poses. Check
the caller and capacity cases with `sh dreamcast/tests/check_battle_world.sh`.
Both held actors can replay ordinary and late trails from their sampled
models and animated sheets. The retained writer handles filters 0–3;
compare modes 2 and 3 on target before claiming blend parity.
Run `sh dreamcast/tests/check_motion_blur.sh` and
`sh dreamcast/tests/check_model_trail_inputs.sh` with the selected SDK.

### B272 battle sprites and model-effect textures

B272's `DOTR_B272_NATIVE_SPRITE` branch captures all three spark handlers
as model-texture sprites, with the original rotations, UV flips and depth
ordering. Run `sh dreamcast/tests/check_battle_sprite.sh /path/to/sh-elf-gcc`
with the selected KOS_BASE. The selected battle pool loads slots 0 and 1
as BATBLM0.PVR and BATBLM1.PVR (32 + 16 KiB) before the first update.
It expands up to 150 billboards in place in the unpublished frame span
then sorts and emits material runs. The arena retains both images through
the final rendered frame. The pool simulator suite checks this path.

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
