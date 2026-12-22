# Overlay effects and resident graphics: source-retarget checkpoint

This is a native SH-4 source and object checkpoint. The retail reference was
the registered NTSC-U executable (SHA-1 `bee9fc13d12ab2818822d905d820320fc6427f23`)
and the matching per-module images in `config/modules.tsv`. No original
executable, overlay or game asset is included here.

| Original routine | Contract verified for the native retarget |
| --- | --- |
| Model color, `001F63E0`–`001F64C0`, `001F2660` | The color pointer is not a packed integer. Resolve side and unit before using the model slot. Set only the two blend bits for modes 0–3; null color supplies four 0x80 bytes. Readback allows a mode-only query at the model leaf. The unit getter initializes the output on failure. When output overlaps the mode, the leaf returns the *post-write* mode. |
| Camera, `00205C90`, `00205CA0` | Both select view zero. The argument is the matrix destination. The roll variant multiplies the base matrix by a rotation about Z using the negated roll at view offset 0x40. No camera means no matrix write. |
| Depth, `00205D10` | Two matrix transforms, with bias subtracted in between. Nonpositive W returns 0xFFFFF6; otherwise nonpositive Z returns zero. All 20 reviewed packet writers restrict the resident word to its low 24 bits. |
| Blend and clamp, `002086D0`, `00208CB0` | These operations really write full 64-bit register values. The packet index chooses the destination. Clamp does not modify a packet with texturing disabled. |
| Direction and ring effects, `00103C40`, `00108030` | The former copies a 16-byte direction record before writing the matrix. Its angle uses arc **sine**, not arc cosine. The latter takes a table address: in the 27 ring routines it is the *caller* that narrows each endpoint angle to a signed halfword before lookup. |
| Private default quad color | 74 call sites in 65 overlays jump to their own identical 38-instruction routine, not a resident export. It reads BGRA, writes RGBA plus Q=1 at 24-byte intervals, and reloads color bytes between stores. Those reads matter for overlapping source and destination. Of these overlays, 14 already emit objects: all 14 previously imported the alternate name and now have the local symbol without that unresolved import. |
| Point light, `00209110`, `00209270` | An active light emits 48 bytes, caches both full vectors and three range parameters. Either null input disables it and clears the packet payload without erasing the previous parameters. Each getter output is optional. |
| Texture, `0020F250`, `0020F290` | Relocation records stride by 0x30. The flush builder uses an aligned cursor and emits one GIF A+D write (TEXFLUSH). The standalone test uses the same C packet builders included by the original SDK translation unit; the rest of that unit still contains unported VU code. |

## Reproduce

From the repository root, substituting the local SH-4 GCC path and original
module directory:

```sh
python3 -B dreamcast/tests/check_effect_import_calls.py /path/to/registered/modules
sh dreamcast/tests/check_overlay_model_view.sh /path/to/sh-elf-gcc entry
sh dreamcast/tests/check_overlay_model_view.sh /path/to/sh-elf-gcc geometry
sh dreamcast/tests/check_overlay_texture.sh /path/to/sh-elf-gcc
sh dreamcast/tests/check_overlay_quad_binding.sh /path/to/sh-elf-gcc
sh dreamcast/tests/check_overlay_point_light.sh /path/to/sh-elf-gcc
sh dreamcast/tests/check_texture_flush_packet.sh /path/to/sh-elf-gcc
python3 -B dreamcast/compile_c.py --cc /path/to/sh-elf-gcc --jobs 10
python3 -B dreamcast/check_object_imports.py /path/to/result/report.json --nm /path/to/sh-elf-nm
```

The model/view entry test passed 97 cases with a matrix-call observer. The
working-tree geometry test passed 665 with real geometry, angle, conversion
and table routines (synthetic camera, board mapping and projection inputs).
The texture/packet and particle tests passed 290 and 182; three full overlay
units passed 12 private color cases each. The resident point-light and texture
flush tests passed 164 and 9 respectively, also from clean staged exports.
All executions above used the SH-4 instruction simulator, not Flycast.

The strict full working-tree compile includes earlier uncommitted port work.
SH-4 GCC 16.2 produced **373 of 896 objects** (75 resident, 298 overlay),
up from 339. No previously emitted object was lost. **523 still failed**
(59 resident, 464 overlay). Across the 298 compiled overlays, 8,061 import
entries have one compiled resident definition, 3,913 do not, and 446 still
have a same-overlay name candidate. These are per-overlay entries, not
distinct global symbols and not proof that their ABIs or lifetimes match.
Compiled objects and isolated test ELFs are not a linked game, a booted disc,
or a visual comparison. The next shared graphics dependency is the projected
quad path (`PAINT_PIRM_G4` and `PAINT_PIRM_GT4`): verify the corner,
matrix, packet and ordering-table arguments together before changing the
callers. Do not treat writing a legacy packet as submitting it to PowerVR.

### Projected effects and chained packets

The original flat and textured quad entries at 0x108f90 and 0x108ff0 pass a
matrix (or null for the camera transform), project all four vertices, then
sort by truncated average W only if no vertex clipped. The two-point line at
0x109050 instead forces the two packed 24-bit Z fields to maximum and sorts
at depth zero. The neighboring RGBAQ and fog fields are not recolored.
The direct sorter at 0x207650 returns the cursor for the next packet; a
disabled primitive neither advances it nor changes the draw list.

`check_effect_import_calls.py` checks 68 flat-quad, 9 textured-quad,
2 line and 61 direct-sorter calls against the registered original MWOs.
`sh dreamcast/tests/check_projected_quad.sh /path/to/sh-elf-gcc` passed
58 SH-4 simulator cases, including partial projection on clipping, explicit
and fallback matrices, draw-list buckets, unchanged line colors/fog and
successive writes to the same packet stream. These are CPU and packet-byte
checks, not rendered-image comparisons.

The full working-tree build after these changes emitted 377 of 896 objects
(75 resident, 302 overlay). Four additional overlays compiled: b089, b192,
b207 and b705. No previously compiling unit regressed. 519 units still fail.
Across the 302 overlay objects, 8,148 import entries have one compiled
resident definition, 3,955 lack one, and 496 have a same-overlay name
candidate. Neither the isolated test ELF nor this inventory links the
game. Next shared caller boundary: duel card setup and its packet writer
(`SzDuel_SetupCard` at 0x1da7a0).

### Card nodes, duel-window icons and overlay matrices

- The retail `Ex3d_ViewClip` at 0x206d00 tail-jumps to the six-plane clipper.
  At 0x1da3dc the screen-card caller reads the result and stores its low
  12 bits as the vertex count. The native wrapper now returns that count.
  The original MWOs confirm 54 card-setup calls and 31 card-draw calls.
  The color helper shared by another 70 ring callers has the same original
  38 instructions and writes the same four 24-byte vertex records; the
  call audit now covers 144 private color calls.
- `sh dreamcast/tests/check_card_node.sh /path/to/sh-elf-gcc` passed 20
  simulator cases through the real card builder, clipper, projection and
  node packet sorter. Synthetic camera/planes exercise 0, 3, 4 and 5
  visible vertices in both card sizes, the draw cursor and emitted XYZs.
- The original short icon entry at 0x1b3c80 supplies zero flips and alpha
  0x80 to the extended writer at 0x1b3cc0. Both now share the native
  10-byte icon record contract. `check_window_icon.sh` passed 640 SH-4
  cases: record offsets 0–3, all four flip combinations, short form,
  shrink, background/image/border/blend order, UVs, colors, cursor and
  guards. Background and texture registers were synthetic test inputs.
- `check_matrix_product.sh` passed 40 SH-4 cases covering both multiply
  orders, the current matrix, identical operands and overlapping columns.
  The forward product preserves the original interleaved column loads
  and stores. The MWO audit covers 23 explicit forward destinations, six
  reverse callers and 12 model animation flag calls in those six overlays.
  The matrix and icon tests also passed from a clean export of local commit
  `9bb39b1c`. The full game build still includes uncommitted port work.

At `a674975c` the strict working-tree sweep emitted **434/896 SH-4 objects**
(76 resident, 358 overlay), up 57 with no lost objects compared with 377.
**462 still failed.** The digest-checked symbol inventory found 9,876
per-overlay import entries with a unique compiled resident definition, 4,560
without one, and 629 same-overlay name candidates. No game ELF or CDI was
linked or run in this batch.

Next dependency: model-to-texture effect callbacks. The original renderer
consumes each indirect callback's return as the next packet cursor
(0x1eec40 and 0x1ef5f0). In b066, both private callbacks end by disabling
the framebuffer mask; the original return register survives that last call.
Their recovered `void` signatures cannot express the result on SH-4.
Trace each callback's actual binding and exit before substituting native
function pointers; not all callbacks end in the same resident routine.

## Model snapshot callbacks

The follow-up covers 36 snapshot registrations in 29 overlays. In 34
registrations, the final hook is the module's own sprite/grid writer: its
last framebuffer-mask write returns the next packet cursor. The remaining
two (b543 and b848) each register two hooks. They modify the camera before
the model, restore the scene camera afterward, and both return the cursor
from the view-parameter writer. None of these registrations should resolve
to a different module merely because it used the same PS2 load address.

To reproduce the binding check, run
`python3 dreamcast/tests/check_model_post_bindings.py <original-mwo-directory>`.
It verifies each module hash, the two-instruction address materialization
in the correct call argument register and the return-preserving epilogue
after the final writer. For b296 and b723 the scene context is data even
though its retail word overlaps a trailing code fragment: the stores/loads
are at 0x1e01cd0/0x1e0200c and 0x1e01c98/0x1e0541c, respectively.
The SH-4 objects keep the native context in BSS and the pending-code marker
separate. This does not qualify the trailing fragment as ported.

`sh dreamcast/tests/check_model_post_shot.sh /path/to/sh-elf-gcc` exercises
the real b066 gray sprite and b848 camera hooks in the SH-4 simulator.
All three registration forms passed: the supplied texture-output addresses,
writer order, packet values, camera copy/restore and returned cursor.
Resident writers are controlled test doubles; there was no game link, PVR
submission, boot or visual comparison. No game data is part of the test.

Working-tree checkpoint at `34cf8b63`: **463/896 game C units produce
SH-4 objects** (76 resident, 387 overlay); 433 remain rejected. The
full strict GCC 16.2 sweep produced 461 and lost none of the previous
434. Two sources changed during that sweep (b151 and b296, verified
from its per-source SHA-256s); both emitted SH-4 objects on their final
sources with the same flags. The include/configuration hashes matched.
All 29 overlays in this batch were checked individually. Next build
dependency: the motion-blur effect registration takes two address-bearing
arguments; check the referring overlays against the resident entry before
retargeting their declarations.

## Motion trails, joint positions and scene frame steps

At local commit `dc4fc763`, **485 of 896** game C units emitted strict
SH-4 objects (76 resident, 409 overlay). This is 22 more than the previous
checkpoint; **411 still fail**. This is a working-tree count, including
pre-existing port changes. GCC 16.2 compiled all 896 units; on checking
the final inputs, the common headers/configuration matched, and rebuilding
the three changed sources with the recorded per-unit flags left their
outcomes unchanged (shfx compiled; szeffect and b537 still failed).

- The native model trail pool retains the scratch record and the ordered
  live slots. `check_motion_blur_inputs.py <original-mwo-directory>`
  checks that both colour arguments are addresses at 138 original calls
  across 76 overlays. The SH-4 simulator passed 248 checks for trail
  registration, draw, expiry, cancellation and pose restoration.
- The camera vector and joint getters now pass writable native destinations
  at their recovered call sites. The camera fixture passed 55 checks.
  The joint/scene fixture passed 180, including a b537 frame sequence:
  no requests at frame 0x86, two per frame at 0x87 through 0x93, and
  none at 0x94. Coordinates came from the real selected joint; the child
  creation endpoint was captured, not rendered.
- `check_scene_step_bindings.py` verifies the retail bindings used for
  156 private frame steps. The SH-4 calls pass the scene pointer directly;
  the original build still passes its unused second register argument.

Next compile dependency: private child updates pass both a scene pointer
and a pointer to one of its elements. Check each element's base offset,
stride and selected callback in the original overlay before changing
those calls. The simulator fixtures do not link the complete b537 overlay
or a game ELF; there is no new CDI, game boot or visual comparison here.

## Child dispatch and duelist portraits

At `6afbfae0`, **489/896 working-tree C units** compile to SH-4 objects
(77 resident, 412 overlay); **407 remain**. GCC 16.2's full sweep emitted
487 objects. The four final changed sources were checked separately with
the same flags: b001 and b129 now emit objects; c021 and b537 still fail
on unrelated calls. No previously successful unit was lost.

- `check_scene_child_bindings.py <original-mwo-directory>` verifies 203
  private update calls in 37 hashed overlays: direct target, scene register,
  element offset and loop stride. Native C checks the last two against the
  actual member layout. The SH-4 joint/scene fixture passed **206 checks**,
  including both real b537 smoke routines and the manager's update loop.
  First and last slots tick; inactive and unrelated slots do not. Position
  lookup goes through the resident effect function to a controlled model.
- `check_face_slots.sh /path/to/sh-elf-gcc` passed **114 checks** using
  the resident ShFace and ShAnime units. The eight 0x34-byte slots correspond
  to the BSS range 0x350fd0–0x35116f; the original init loop at 0x246450
  clears only their active words. DrawOne reads byte indices for both
  rectangle lookups, but halfwords for the screen offsets. The fixture
  covers exhaustion, close/reuse, animated and fixed portrait parts,
  and each quad's four UV/XYZ pairs up to the real sort call. The portrait
  art, texture provider and renderer are not part of this test.
- In b001, b129 and c021 the original call sites at 0x1e044f4, 0x1e04bc4
  and 0x1e00658 call the resident variadic debug printer with format data
  from their own module, not a different fixed-argument function.

The binding check and both SH-4 fixtures pass from a clean export of the
committed changes. Next related compile targets include b249/b575, which
pass four-component scene records to the triangle-centre and surface-normal
math routines. No game ELF, CDI or visual result is claimed.

## Triangle effects and shared overlay runtime

At `b26f517f`, the strict working-tree GCC 16.2 sweep emitted **493/896
original game objects** (77 resident, 416 overlay); **403 original units
still fail**. The build also emitted **two new Dreamcast support objects**,
so the raw build-tool result is 495 successes over 898 sources. The newly
compiling original modules are b249, b575, c518 and c533.

- In both triangle effects the four centre calls use the same resident
  routine at 0x100f60: midpoint, subtract, multiply by one third, add.
  This includes W. Surface-normal accumulation at 0x205e70 instead starts
  at zero and normalizes XYZ. The native vector and matrix routines have
  external definitions, not test-only emulations. Apply reads the entire
  input before writing; matrix multiply reads the right columns one at a
  time; translation preserves basis and W. The two modules have 20 original
  calls to apply-matrix between them.
- The random stream is shared across game callers. The retail executable's
  0x28fa98 points to 0x28f7a8; its initial 64-bit state at +0xa8 is one.
  Seed keeps the low 32 bits; each draw advances the 64-bit state and
  returns bits 32–62. c518 and c533 each seed per cell, then draw twice.
  Neither uses KOS's process RNG. The byte-clear entry at 0x195108 takes
  a 32-bit count and touches no memory at zero.
- With a simulator-enabled SH-4 GCC, `check_triangle_geometry.sh` passes
  28 checks and `check_matrix_product.sh` passes 40. Finite inputs, lane
  order, both winding directions and operand overlap are covered, not PS2
  exceptional floating-point values. `check_game_runtime.sh` passes 913
  checks of seed truncation, shared state, byte-range guards, and all 60
  grid cells in both directions in each overlay with synthetic tables.
  Set `DOTR_GRID_SCOPE=module` to compile the complete working-tree modules;
  the default uses their actual grid routines alone. Both scopes passed.
- Of the 416 compiled overlays, 407 import at least one entry now provided
  by those two support objects (1,355 distinct overlay/symbol pairs).
  Separate SH-4 relocatable links of b249/b575/c518/c533 resolve these
  entries. Respectively 39/41/30/33 other symbols remain undefined in
  those partial links. No whole-game link, boot, or visual comparison.

Next high-impact dependency: the resident effect manager. Its 0x354-byte
state starts at 0x31bb50; the slot array, effect target and effect source
have labels inside that storage. Reconcile the views before allocating
them on Dreamcast so clearing the manager and reading an interior label
operate on the same bytes.

## Resident effect manager, duel unit state and native overlay entries

The full SH-4 GCC 16.2 working-tree C sweep now emits **496 of 896 original
game units** (79 resident and 417 overlay), plus two native support units.
The newly compiling units are the complete resident effect manager,
the duel UI unit and overlay c572. 400 original units still reject.

- At retail 0x1f3790 the manager clears the low state bits in 24 slots
  (stride 24) and 32 module records (stride 8). It frees each nonzero
  module handle at +4, then writes the four words at +0x340..+0x34c.
  Source, target and blackout labels now refer into that one 0x354-byte
  native allocation. The release callback and neighboring slot data were
  checked using the real manager at -O2: `check_effect_registry.sh`, 336
  checks. The existing joint, motion-blur and model-view entry tests pass.
- In the first manager sweep, individual SH-4 relocatable links with
  401 of 416 previously compiled modules resolved 2,679 module/symbol
  pairs. This includes GetFrom (383 modules) and GetTarget (376).
  The manager object itself still has 91 external imports. The ordinary
  compile-only build can combine all 498 emitted objects with `ld -EL -r`;
  that partial link has 2,007 undefined symbols. It is not an executable.
- Supply `--effect-elf /path/to/SLUS_205.15` to `dreamcast/compile_c.py`
  to compile named native effect entries. The generator checks the NTSC-U
  executable identity, maps its three dispatch tables through ELF load
  segments, and checks the card-to-archive block and module text extent
  against the manifest. It calls the actual private C function in its own
  translation unit, without exporting an EE code address. Each module
  keeps its own identity, even when multiple original entry addresses
  coincide. Of 762 named modules, 758 have C entry wrappers. b032, b150,
  b647 and b705 still have assembly entries. Compiling their other C or
  producing an empty object does not make their entry callable.
- `check_effect_entries.sh /path/to/sh-elf-gcc /path/to/SLUS_205.15` calls
  the distinct c000 and c572 wrappers on simulated SH-4. c000 returns
  its immediate finish; c572 sets up, interpolates through 32 ticks and
  releases the intended unit. Real manager, duel UI, byte clear and
  transit-vector code; board lookup, coordinates, model storage and
  ordering table supplied by the fixture. 397 checks passed, including
  XYZ movement, preserved W, actual busy bits and the final return code.
  This includes calls through the generated native catalogue and rejects
  holes, invalid groups and out-of-range cards. It does not exercise the
  renderer or establish visual fidelity.
- `python3 dreamcast/effect_catalog.py <entries/inventory.json> <new-catalog.c>`
  generates strong references for **all named modules in that inventory**,
  including unimplemented ones. A full catalogue never substitutes a
  successful no-op for missing code. An archive member's physical presence
  is distinct from permission to start it via the game's loader.
  The final entry-enabled build emitted 413 named entry symbols. Linking
  its 498 objects and the full catalogue with `ld -EL -r` resolves those
  413 and leaves 349 entry symbols undefined, in addition to the 2,007
  other imports. Neither the catalogue nor the two support units are
  included in the count of original game units.

The remaining dispatch boundary is the resident loader: it still copies
an EE image into the original overlay address, runs EE relocation and
uses fixed work addresses. The exported native entries supply the callable
functions; they do not yet supply module-local data, work ownership or
the game's loading and callback lifecycle. No game boot or CDI claimed.

## November 27: recovered upstream entries on the native restart branch

Integrated the six recovered functions from kira-502/dotr-decomp commits
`1aef0975` (B058), `d41489ee` (C560), `a9b55589` (B647), `5b5342d7`
(B150), `cddc529b` (B705), and `d0dde3f8` (B032). Their Dreamcast call
sites use the resident prototypes and packet adapters. Did not enable the
eight separately guarded NON_MATCHING alternatives or merge upstream main.
Five redundant declarations in B208/B239/B251/B288 no longer override
their own module's typed definitions on SH-4. Their direct call targets
were checked against the hash-matched module images.

- **Source and compile:** 762/762 named entry wrappers generated against
  the US dispatch tables (previously 758). 501/896 original game units
  compile with SH-4 GCC 16.2, up from 496 without losing any: 79 resident
  plus 422 overlays. The two port support units are additional. Previously,
  some of the newly callable modules could emit an object with an assembly
  marker in place of their entry. Object and entry gains are therefore
  not the same number.
- **Partial link:** `compile-luby96rk/report.json` in the private build
  directory records the sweep. B058 was then recompiled with the same flags
  to bind the two calls at 0x01e01c28/0x01e01c3c to its local function
  rather than the unresolved EE spelling. All other source and input
  hashes still match the report. With that object and the strong full
  catalogue, `ld -EL -r` defines 422 named entries; 340 entry references
  and 2,041 other symbols are unresolved. No executable or CDI.
- **SH-4 instruction simulator:** `sh dreamcast/tests/check_recovered_scenes.sh CC`
  runs the actual B150 start branch, including its 54,624-byte clear, adjacent
  guards and nine ordered calls to controlled providers. For B058, it runs
  both packet setup and draw modes on all seven rows, checking the corners
  and taper of 49 quads before projection. The expanded
  `check_model_post_shot.sh` exercises the actual B705 backdrop callback's
  packet and returned cursor. `check_model_post_bindings.py MODULES` checks
  39 hook sites in 30 hash-matched modules. The independent C000/C572
  catalogue/manager regression still passes its 397 checks.

Next loader target: the native B032 entry has code, but imports nine
module-local data labels and a local emitter under its EE spelling. Bind
these against the module layout and real caller before admitting that
scene. For later PVR work the original port's scene passes, texture I/O,
and saved CDIs are design and comparison references, not behavioral
authority. None of the simulator checks above renders a Dreamcast frame.

## Native B032 and C560: numeric data and callable local effects

The owner's module images are optional build inputs, not repository assets.
Pass `--effect-modules /path/to/modules` alongside `--effect-elf` in
`dreamcast/compile_c.py`. The generated object contains nine B032 numeric
tables and three C560 tables, each with its own symbol and extent. These two
images have constants before the nominal end of text: copying a whole text
or data segment would be wrong. No EE instructions, callback addresses or
blanket fixed-address aliases are imported.

- `check_effect_tables.py CC MODULES`: all 12 assembled objects match their
  input bytes and lengths; the wrong-module and existing-output tests pass.
  `check_ring_bindings.py MODULES`: 45 scheduler call targets checked against
  the individual retail images (34 and 11 in the two different emitter families).
- `sh dreamcast/tests/check_b032_burst.sh CC MODULES`: both SH-4 simulator
  fixtures pass. B032's actual start installs the event lists in the cleared
  0x1c00-byte work area. The first listed event spawns four particles. A separate
  simultaneous two-list event fills a six-particle pool, records both unavailable
  slots as -1 and then refuses a further emitter. Skeleton and trig inputs are
  controlled; allocation, timers, RNG and writes use game code.
- C560's two calls to its allocator (file offsets 0x2694, 0x28c8) and its
  drawer (0x2da4) now target native functions. The allocator overwrites the
  spare a1 argument at 0x1ca0 before reading it. The target fixture links
  parent and child trail segments, exhausts the real 20-entry allocator, and
  observes 20 projected quads and 10 accepted sorts with controlled projection.
  This does not establish the rendered appearance.
- Final sweep `compile-s2pg7le7/report.json`: **504/896 original units**
  (79 resident, 425 overlay), plus two native support objects. B040, B132 and
  B455 are newly compiling; none regressed. 762 named entry wrappers generated.
  `python3 dreamcast/partial_link.py BUILD --cc CC --with-runtime` produces
  a relocatable link and per-symbol user inventory. The full catalogue still
  has **337 undefined named entries and 2,043 other imports** before runtime
  libraries. GCC/newlib resolve 13 imports and introduce two lock imports.
  B032 and C560 have no *direct* undefined imports left in that combined
  runtime link; their providers' dependencies remain relevant. No boot or CDI.

Next loader boundary: `SzEffect_EntryCallback` and `SzEffect_Draw` must use
the same verified ID translation, scene-work owner and resource readiness for
start and subsequent calls. Both still contain EE image relocation and fixed
work addresses. An entry in the compiled catalogue alone is not permission
to run the scene.

Original port references to revisit at the renderer stage: the four passes
in `native/src/renderer/render_passes.inc` split opaque/cutout, ordered
field, sorted translucency and ordered UI. `texture_io.inc` coordinates a
direct disc-to-texture batch with loader/verifier fibers; `renderer.c` waits
on the last render ticket before recycling residency. Reevaluate those
patterns against current fork semantics, particularly later-pass depth and
color behavior. They are not evidence that these native effects rendered.

### Queued effect dispatch on SH-4

The Dreamcast paths in `SzEffect_EntryCallback` and `SzEffect_Draw` now
select the same native entry. The resident object no longer imports the
EE overlay initializer or instruction-cache flush. The generated catalogue
keeps the three different selector bounds (1000/854/1); the alternate
card numbering is not the module filename suffix. All 762 named module
headers matched the local inventory. A cache load must identify the expected
module; for a model-supplied image the lookup checks its header and entry
class before using the native function. Neither path executes image bytes.

The port now owns the 24 slot work areas, shared battle/campaign scratch,
and 32 input blocks. They reserve 1,856 KiB in total; this is a static
budget, not measured console headroom. Clearing a scene retires its effects,
but pending input destinations cannot be reused until their callbacks arrive.

- `sh dreamcast/tests/check_effect_entries.sh CC ELF MODULES`:
  `native-entries-EsZtlA/run.log`, 697 checks, zero failures on the SH-4
  instruction simulator. With controlled file delivery, public entry and
  draw advance C572 through 32 frames and deliver its completion callback.
  The fixture also exercises C000, B737 model selection, a mismatched
  header and pending module/sound completions across clear. Catalogue
  regression: 336 checks, zero failures.
- `sh dreamcast/tests/check_file_request_kind.sh CC`: 11 cases pass. The
  original request parser now distinguishes cached and uncached Dreamcast
  main-RAM filename pointers from tagged disc sector values. This tests
  request decoding, not an actual disc transfer.
- Full build `compile-s0haii2d/report.json`: 504/896 original units (79
  resident, 425 overlay), two additional native support units, 392 rejected.
  `partial-hpz1q72d/imports.json`: 337 unresolved named entries and 2,035
  other imports before runtime libraries, down from 2,043 other imports.
  This is a relocatable link, not a bootable executable.

Next: compile the full resident file queue, preserving group identity and
callback/destination lifetime; then exercise an actual named read through
the Dreamcast provider. No CDI, rendered frame or comparison is claimed here.

### File queue to a bootable effect-test disc

The resident `szfile.c` queue now builds as a full unit. Its 256 requests,
64 groups, indices, callbacks and flags are views of one native allocation,
at the original offsets. The original priority selection, enqueue and
group-completion code runs. The device branch uses KOS
`fs_iso9660_read_async` for arbitrary byte spans. It retains the file and
buffer until terminal status and successful request destruction; only then
does the game poll deliver callbacks. Queue reset/teardown cannot silently
drop pending reads. `SzMem_*` uses the native heap instead of an EE address.

The US ELF's cached LBAs are not the production disc layout. For example,
CMODULE.MRG starts at 19077 in that table but **17216** in the supplied
US ISO. Retail refreshes its table at startup. With `--original-disc` the
build checks the ISO's executable identity and reads the actual named
extents. An original-sector read is then translated to a file plus offset
on the newly mastered disc. Neither the original nor the Dreamcast physical
address is guessed. Unknown sectors are rejected; this is not a raw-disc API.

`sh dreamcast/tests/build_effect_disc.sh ELF ORIGINAL_ISO MKDCDISC` (with
the fork environment sourced) builds a private CDI from two original files
plus a 79-byte test file. Only the build recipe is source. The guest uses the
real allocator, file queue, model-independent C572 code and manager. The
board/model coordinates and drawing interface remain controlled. The tests
check priority and group completion, a missing file, an unaligned named read
with guard bytes, a checked original-sector read and both blocking outcomes.
The full companion-resource sector is checked against the user's ISO. The
cue's content is not played by this guest. The 32 effect frames are logical
updates, not rendered or compared frames.

Final private disc: `build/dreamcast/effect-disc-JAHVzD/guest.cdi`, SHA-256
`337e309ab1ec77a414d4d48ece9b651bbf85deda3019a5237b9ef4ee077ffdf0`.
The same image booted with the installed BIOS and 16 MiB in both Flycast
CPU modes. Logs: `dynarec-l0vk9zz5/console.log` and
`interpreter-ecs7hm10/console.log` beside the disc. Both reported priority
order 2/3/1, one group completion, one effect completion and zero failures;
the outer fixture counted 690 checks. The guest uses the same seven startup
environment assignments as game main. It links the complete duel-state and
effect-vector units with section GC; a test-only guard catches any unexpected
model-motion call. The earlier controlled-delivery regression still passes
(697 checks), and the target address-kind regression still passes (11 cases).

Full sweep: `compile-7polxoom/report.json`, 505/896 original C units
(80 resident and 425 overlays), 391 rejects and three additional port C
units. Only the original file unit moved from rejected to compiled.
`partial-r2z_y6eh/imports.json`: 337 missing named entries and 2,027 other
imports before runtime libraries; the corresponding previous count was 2,035.
All source and shared-input digests in the final report match the worktree.

The next executable startup dependency is `Main_Init -> RhBase_Init`: the
file service now exists, but the same initializer still configures EE DMA,
GS surfaces and an EE timer. Resolve the display initialization, surface
clear and scanout against the real scene callers. Do not count a fixture's
successful boot as execution of the game's main loop.

## Logical display startup, packet construction and HBlank clock

The restart branch includes upstream decomp main 03cd12eb. The original port
is a separate design reference; it is not the game source for this build.
In that project's native tree the particularly useful reference points are:

- `src/renderer/render_passes.inc`: independent ordered field, sorted world,
  and ordered UI stages after opaque/cutout, all within one scene. Do not
  assume its last depth-clear preserves the preceding color on hardware.
- `src/renderer.c`: a tracked scene submission and a checked render-complete
  fence before texture residency changes. Completion is not presentation.
- `src/renderer/texture_io.inc`: validate the source extent and prepared
  destination before direct GD-to-PVR transfers; keep the destination until
  request destruction succeeds. This is not a loader for arbitrary retail
  texture bytes.
- `src/renderer/practice_shadows.inc`: SH4ZAM matrix save/restore around
  frustum tests and modifier-volume submissions. Check actual geometry,
  clipping and ordering against the game before selecting this path.

The native game build now uses the actual screen-state setup, draw/clear
environment constructors, screen selectors and game-mode C. The eight mode
records are generated only in the ignored build from the hash-checked US
executable. The renderer's named interior symbols refer to their parent
records, not to separate copies of the values. The packet builder now has
one native owner shared with the texture-flush regression. PS2 device
control routines are not exposed as runnable SH-4 functions. Timer 1
reads now use a logical NTSC/PAL 16-bit HBlank counter; the startup/flip
owner must reset the epoch at the original reset points.

`sh dreamcast/tests/build_screen.sh ORIGINAL_ELF MKDCDISC` with the fork
environment builds a private BIOS guest. It verifies 640x448 startup,
the other seven modes, rejection without mutation, the 70-page back color
buffer, texture start at 8960 in 256-byte units, both clear color records,
and both phases of the real main scanout selector. It inspects the original
160-byte VIF/GIF startup list and both 288-byte clear packets (startup black
and an independent channel-order control), with guards on the startup list.
These are **commands**, not pixels: the test sinks inspect scanout and
clear intent. The game clears a 1024x1024 logical 16-bit surface, not just
the visible 640x448 region. Both display circuits select the same surface
one scanline apart with different blend settings. A flat brightness change
is not established as an equivalent.

Saved `build/dreamcast/screen-start-213SYi/guest.cdi`, SHA-256
`427af2a7c6d41e669c4c9cd3f7d1d2076fe9a89cefcd0711747e55e159d852db`.
Both installed BIOS modes passed 90 checks with zero failures on that same
disc (dynarec-fvm3jcl_ and interpreter-7j662ui4). The earlier 81-check CDI
was also retained. No title boot, visual comparison or hardware claim.

Full sweep `compile-3kxr0n75/report.json`: 508/896 original units emit
SH-4 objects (425 callable overlays), plus four port units. The additional
three original units are szgame, rhbase, and the data-construction portion
of libdev; this count does not imply every device function in them runs.
`partial-nslzhb85/imports.json`: 337 named overlay entries and 2118 other
imports remain before runtime libraries. Against the earlier file-queue
sweep 49 previously unresolved names are satisfied, and linking the added
code exposes 140 new dependencies. All 900 source and 62 shared input
digests match. The SH-4 texture-flush regression links the same builder
and passes its nine cases.

Next: connect the game's packet arenas and first frame submission to a
renderer-owned surface and completion fence. Do not execute EE DMA, silently
drop unsupported commands, or treat a clear of the currently visible KOS
framebuffer as a clear of the game's full logical memory range. A real
flip with pixel readback is the next rendering milestone, still distinct
from reaching Main_Loop or matching original-game presentation.


## First framebuffer from the game's renderer (2026-11-27)

The screen startup packet and the real SzGame_ClearGsMem packets now feed a
bounded native display owner. The original mode-0 640x448 surface resides
in logical GS space; pages outside the currently displayed surface can be
cleared without overwriting it. A PVR RGB565 texture and a real displayed
render ticket bridge that surface to KOS. Presentation is centered in
640x480 with 16 black lines above and below; this placement is provisional.
Only rectangular whole-page clears with the expected write mask and startup
empty/dither lists are supported. Nonuniform soft focus and general draw
packets are not rendered. Uniform depth clear is logical state, not sampled
PVR depth. No claim about the original game's appearance or retail hardware.

The first preserved disc (present-start-lFOT6E, b4f57ddd0e817ae5bf57a61804ed00b858fbb4dfc265a3e2ce243f339fe8d59a)
exposed a useful negative: normal Flycast settings changed the displayed
address but CPU readback stayed black. With framebuffer writeback enabled
the identical disc passed all 17 checks in both installed CPU modes.
The readback traverses the actual displayed buffer, not the renderer's
texture or shadow pages, including every border and interior pixel.
This test does not measure frame time.

The integrated disc (present-start-7zzix1, e290ba7d0d41a39b2827f36c7518969315f2f4b8325ba1147a3da8cfdaedbf39)
passed 25 checks in both installed BIOS modes. It calls the same startup
prefix as Main_Init, including the file and renderer services. After direct
mode-0 scanout controls, RhBase_FlipBuffer runs twice: the first flip
shows the green/red control while clearing the opposite target blue; the
second consumes the RNG-derived dither packet and displays blue. Checks
include both distinct scanout addresses, the alternating original 1.5 MiB
packet arenas, and the expected next packet offset. CDIs, ELF/maps and
separate console logs are in build/dreamcast under the indicated names.
No placeholder for a nontrivial frame list or original scene was rendered.

Final disc present-start-29fll2 (ee94b560cffef4a0020a69136269a43c1cf20819c98c0ec6b188cfcf22bcecd6)
adds the real SzText_Init to the shared prefix and checks the cleared
texture registry and rejection of a layout reset while the renderer owns
the arenas. Both CPU modes passed 27 checks on the unchanged disc:
dynarec-t9lo1g8a and interpreter-zh9wvjtn. An earlier concurrent
compiler/Flycast run timed out without a guest result; its log is retained.
The subsequent runs were serial with respect to the full-source sweep.

Full-source batch compile-33k9um8z: 508 of 896 original TUs emit SH-4
objects, including 425 callable overlays, plus four port units. The
relocatable partial-4un4qtbt link still needs 337 named overlay entries
and 2,124 other symbols before runtime libraries. Since the previous
inventory this satisfies 18 names (including RhBase_Init, RhBase_FlipBuffer
and RhZSort_Finish_Pipe) and exposes 24 other imports. A smaller guest
link that includes KOS and discards unused sections does not satisfy the
whole-game link. Verified 900 source hashes and 65 shared input hashes
against this batch. The KOS base was cdcd95a2e23ca03b92a50abf989521757db1e802.

Reproduce with the existing full compile_c.py / partial_link.py commands,
or use tests/build_screen.sh with profile present in the sourced fork
environment and tests/run_disc_probe.py with the same profile per CPU
mode. The guest uses an original source startup prefix, not Main_Loop.
Next executable startup boundary is SzPad_Init: port the original pad
state's platform calls to Maple and exercise reads/disconnection without
substituting the earlier prototype's game loop. The first general
geometry list, full title startup and original-game comparison remain open.

## Controller startup, card colour, and sound command boundary (2026-11-27)

The shared Main_Init prefix now runs SzPad_Init. There is one 0x2c0-byte
relocatable pad state, with the original two buffers, record stride and
interior views. SzPad_Status and SzPad_VSync poll physical Maple A/B, unit 0,
using the pinned KOS controller driver's cont_get_snapshot and the device
function-data descriptor. No callback registration or retained device pointer:
enumeration, capability lookup and the copy share a short IRQ exclusion.
The original game combines multiple vblank samples, computes presses/holds
and repeat counters, and owns the tutorial stick overrides. The game sees
no pressure mode on a standard controller; unavailable axes remain centered.
The face buttons retain cross/circle/square/triangle, the triggers feed
L1/R1 with KOS's digital hysteresis, and extended Z/C/D can send L2/R2/Select.
The old prototype's contextual duel/deck chords are not a substitute for the
original input consumers. Full retail action coverage on the standard pad,
including secondary shoulders and Select, is still open.

Subsequent source update: the standard pad now handles human board and
selected-card actions, deck/library shortcuts, and both trade ports. See
[Maple controls](../maple-controls.md) for the tested scope. The guest below
predates these changes and is not evidence of their presentation.

Final present-start-uKWiHj/guest.cdi, SHA256
34b79de1bbbed0f919d449cbf87868f70eb24930b94b1787ccb290861fe8a8d7,
passed 41 checks each, installed BIOS dynarec-l3_7s035 and
interpreter-a3lq3uo5. Guest checks include a completed real emulated
controller snapshot, game analog negotiation, and the preceding displayed
pixel/arena regression. Controlled device replies through a second build
of the identical adapter verify both ports, edge/held/repeat, two reads
before one game tick, axis extremes, absent axes, unplug, reconnect, loss
of a first sample, change to a digital device without an observed empty
port, and termination. These are not manual or physical input tests.
The earlier 40-check disc present-start-aD38KB is retained separately.

Eight original overlay sources use a resident setter with a 32-bit address
argument: SzEffect_SetCardRgba2 forwards the pointer to SzDuel_SetCardRgba,
which copies four bytes into the selected card request. Do not pass a packed
pixel. c531 and c532 now emit full callable SH-4 objects. The card-rgba
simulator test uses the real setter, board lookup, and destination storage;
eight cases pass, including an unaligned input, adjacent guards and bad units.

SzSound's high-level source now builds with one 12-byte shared state and
relocated filename table. Its positive SDDIR branch has not been disabled.
The sound-start SH-4 simulator test runs real SzSound_Init/SD_Init and
SD_InitializeDevice, with captured transport commands and controlled file,
thread and DMA setup. Fourteen checks pass for the bank command sequence,
source level, shared flags, mono/stereo change, and stop. No PCM was emitted.
The native SD work owner and actual media/device services are not provided
by this fixture. The exact next original file dependency is
SOUND/BGM/PCMLIST.BIN, read by SD_vInitializeFileHandler. The old port's
music code is a reference; validate its assumptions against this game's
original SD state and disc, not against its tutorial frontend.

Whole compile-tkac1a8x: 511/896 original units (427 callable overlays)
plus four port units; 385 original units still reject. Object gains since
the previous batch: c531, c532, szsound. Partial-_dbje_2a still needs 335
named overlay entries and 2110 other imports before runtime libraries.
Final pad refinements were recompiled with the same flags in pad-final-82ptjn58,
all other unit/67 shared-input hashes verified, full relocatable link rerun,
and the exact undefined set matched. Simulator logs: card-rgba-q6sy1I
and sound-start-VOBMiF. Reproduce via tests/run_effect_helper.sh card-rgba
or sound-start; the latter takes DOTR_ORIGINAL_ELF. Full title and retail
comparison remain unverified.

### Sound startup: disc-backed music table

The native SDFS reader now uses the game's serviced file queue instead of the
EE scratch address. The caller owns its destination until the read retires.
SzSound startup declines to mark the driver ready or post its first command
if the table is missing. The PS2 source path is unchanged.

Build with the fork environment sourced:
`sh dreamcast/tests/build_sound_disc.sh "$ELF" "$ISO" "$MKDCDISC"`.
The private CDI contains the owner's 4096-byte PCMLIST and a synthetic short
file. Both BIOS Flycast CPU modes passed the same 17 checks on CDI
`2d48078015bce4af3b2b478955ae83d9837d9e850e9e6c6ebe74b0a6b309db0d`.
The real SD code admits title ID 2, preserves loop [221088,1085088),
rejects unindexed ID 1 at the driver, and changes from prepare to play-requested.
The full table hash, unaligned multi-sector read, busy/overrun rejection,
short named-file read, and shutdown were checked. Device commands were
recorded by the test: the play request did not produce audio.

Use AICA's NTSC-U gameplay driver closeout for device behavior: 21 literal
RPC IDs at 35 resident call sites; 62 indexed 24 kHz music tracks, one
stereo music stream, and four logical banks sharing a 28-voice cue pool.
The movie sound service is separate. The earlier port's prepared-track
and loop handling are references, not a replacement for the original game
state machine. Next device milestone: use the game's prepare/play request
for track 2 to start its converted ADX stream, preserving source-frame
loop coordinates. Neither audible playback nor retail timing is claimed here.

Full GCC 16.2 compile `compile-b54ilc7q`: **513/896 original units** plus
four port units, 427 callable overlays, 383 original units rejected.
Only `src/sound/sdfs.c` and `src/sound/sd_stream.c` moved from rejected
to object. The relocatable link `partial-1uxrmzjh` has 335 named overlay
entry imports and 2,102 other unresolved symbols before runtime libraries.
The earlier controlled sound-start regression still passes all 14 checks.

### Music: retail index to ACX, native ADX preparation, AICA playback

The opt-in `DOTR_DC_ADX_BGM` path feeds the real SzSound/SD track selection
and watchdog into a disc-backed libACX member and a libADX player. On cold
mode 0 the producer fills the PCM queue with key-on held. Mode 1 releases
that same prepared stream. The active flag follows native player START.
The application owns global sound initialization. Checked stop joins before
closing the file; this is not proof that played wave RAM can be reused.
The probe records the remaining device RPCs, including effects setup. It
does not emulate the recovered driver or constitute a whole-game boot.

* Authoring: `dreamcast/bgm_author.py ISO FRESH_DIRECTORY --ffmpeg FFMPEG --acx ACX`
  uses the original 4,096-byte index and verifies each PCM header against
  its entry. Tested with FFmpeg 7.1 ADPCM ADX and the fork's ACX packer.
  All 62 tracks are in 41 archives; game ID modulo 1000 selects the family
  and integer division by 1000 selects its member. The seven four-member
  families remain independent recordings. Of the 62 entries, 31 need a
  16-frame encoding prefix. Shift the encoded bounds, consume the prefix
  exactly once before output, and retain the original loop period.
* Host: `tests/bgm_catalog.c` reads the resulting ACX files through libACX
  and the game pin's libADX stream reader. All 62 first traversals passed;
  59 rewound at the expected endpoint and 3 reached a validated finite EOF.
* SDK: game KOS/libADX pin `639e00c32`; libACX reader and CLI built from
  fork `b4bf2c44d` in isolation (not present at the game pin). On the
  unmodified game-pin ARM `346050dd`, 98,304 stereo frames were submitted
  but checked stop timed out; the played allocation was not released. The
  original interpreter disk recording also failed the source-window check.
  `tests/build_bgm_stop_control.sh` reproduces the pinned ARM byte-for-byte
  and stages only the published, already validated STOP-dispatch change
  from `1e8e82cd7`. Its separate ARM image `46936975` passes the layout
  check (5,804 bytes of headroom). Neither SDK checkout nor pin is modified.
* Target: title ID 2, CDI `825da2c73e5ebc8a59c9fa7612111e2fd9d5d491e31b66b7ebbd12a18114fb90`;
  ID 2008 (family 8, ordinal 2), CDI `0d2e62a62cfd5db7f1b09a18a79b2cd8c68fc1d99aa97cae1d5e22be28022b7f`.
  Both installed BIOS Flycast CPU modes passed all 22 guest checks on each
  image. Each delivered 98,304 frames at 24 kHz stereo over 24 callbacks
  without short refills and completed checked STOP. The unmodified SDL
  recordings matched three independent 4,096-sample stereo windows from
  their respective original PCMs (lowest channel correlation 0.9929).
  This checks content and relative timing over two seconds, not a complete
  track recording, a device loop capture, or an original-console comparison.
* Reproduce: build `libADX.a` from the game pin and `libACX.a` and host
  `acx` from the stated addon revision with out-of-tree BUILD directories.
  Source the game-pin KOS environment. Run `tests/build_sound_disc.sh` as
  above with `DOTR_BGM_FAMILY_DIR`, `DOTR_ACX_SOURCE`, `DOTR_ADX_ARCHIVE`,
  `DOTR_ACX_ARCHIVE`, and the staged `DOTR_BGM_SND_IFACE` object.
  `DOTR_TEST_BGM_ID` selects 2 or 2008. `tests/run_disc_probe.py` mode
  `bgm` preserves the CDI and raw SDL recording; `tests/check_bgm_capture.py
  ISO audio.raw --id ID` checks it against the original PCM. Do not ship
  private assets, test commands, or a second sound owner.

Next: put the recovered per-VBlank raw gain and source gain into the actual
game-facing command path; verify an active ID change through fade, old
output retirement and the next prepared member without accumulating slots.
Live replacement currently reports EBUSY, not a successful switch. Movie
handoff, SFX, device EOF timing and retail hardware remain separate. No
full-title compile/link coverage increase is claimed for this milestone.

### Game sound tick, source mute and raw fade

The native BGM option handles the original fade-up/down and source-level
requests. The game-facing tick is Main_LoopProc → SzSound_VSync →
SD_CallEveryVSync. Source gain moves toward its target independently of
the raw gain (zero slew defaults to 16). The KOS stereo output setter
receives the scaled gain, rounded to its 0..255 linear input domain.
The game observes the raw value, not the rounded value. Muting the source
does not stop the decoder. Raw zero triggers checked stop; a failed stop
does not clear the game owner. The suspend flag inhibits gain ticks; the
music-only fixture does not exercise the movie handoff or suspend case.
The eligible-tick count was tested at one tick per VBlank; matching an
independent audio timer during dropped game frames remains open.

Game-thread fixture `sound-disc-3tzjSn/guest.cdi` SHA-256
`47b428cc10ed5ff0531e68677a3f1a55eecf3f8c928642ab63117f0c19d57330`:
33 checks pass in both installed BIOS Flycast modes using the staged ARM
STOP fix above. Real game VSync services its idle SFX and transfer queues;
the probe records the unimplemented RPC status poll without fabricating
a reply, and fails on any attempted SIF transfer. The same-track request
reverses the raw fade without another START; 0x100 reaches zero on tick
128. The owner continues copying 24,576 new frames while source-muted.
The `--gain` waveform check uses the original timeline without re-aligning
after mute: both channels are silent at source frame 105,000, match full
level at 130,000 and are at about 0.60 gain at 165,000 (1,024-sample
windows). This is not whole-recording equivalence. Retained negative
control `sound-disc-CnIiQE` deliberately posted 127 updates in a tight
loop without a VBlank; this exhausted admission and correctly latched an
error. Never drive the fade from every tight refill-poll invocation.

The full compile driver accepts `--adx-bgm ACX_SOURCE ADX_ARCHIVE ACX_ARCHIVE`
with the existing game KOS/base/ELF/disc flags. It builds the native backend
and original sound callers together and records addon identities. The
partial linker checks archive digests and writes a separate
`music.partial.o`; the unlinked game-import census is still available.
This is not an executable boot. The remaining music transition is checked
replacement of one *played* source with a different track on the same
bounded sound allocation after fading out.

### Four more callable overlays and the music-enabled partial link

In C500, C505, C512 and C600 the quad-color writer is local to each
module. Keep the conflicting EE-only aliases out of the native compile;
both recovered packet views in C505 and the additional view in C512 call
the existing local writer. No substitute effect or resident stub. Each
writer (and the three established controls) passed 12 SH-4 simulator
cases comparing all packet bytes, including overlapping inputs;
`check_overlay_quad_binding.sh`, `quad-bindings-qdUJeJ`. This checks
packet behavior, not the presentation of any complete overlay.

Full music-enabled sweep `compile-2er797ja`: **517/896 original units**
plus four port units, 379 rejected, **431/762 callable overlay entries**.
The four named units are the only object-state changes. All recorded
unit and shared-input hashes matched the working tree after compilation.
`partial-jju2yf1u/game.partial.o` has 331 missing overlay entries
and 2,131 other undefined imports before libraries. Linking the exact
selected ADX/ACX archives into `music.partial.o` resolves 13 imports,
introduces 22 lower-level imports and leaves no unresolved native BGM,
ADX or ACX interface symbols. The increase in non-entry imports since
the previous sweep includes the newly linked callers and music backend;
neither relocatable object is a bootable game.

### AICA gameplay driver handoff: verify the game-side cue requests

Use the 2026-11-27 NTSC-U gameplay driver closeout, not the old port's
PCM facade, as the reference for effects. Retail KCEJEAST.IRX SHA-256
`82a79753314a35b574592c70d64a1395f10e2e6104098467140ee564438f78b7`.
The closeout maps 21 directly used command IDs to the retail dispatcher
and separates the movie service from gameplay. The four bank slots
share 28 logical SFX voices; they are not four independent pools.

`run_effect_helper.sh sound-cue` (set `DOTR_ORIGINAL_ELF`) runs actual
SzSound and SD wrappers under the SH-4 simulator, observing only their
transport boundary. The 14 checks include both battle cue pairs (34/35,
36/37), normal versus duplicate-suppressed play, override packing, cue
and whole-bank stop, stop-all, and rejected requests. The second ID is
not pan; the send byte is not pitch; the duplicate flag does not loop
the sample. Parameter names and comments now say so. The test does not
load a bank, admit an AICA voice or produce audible effects. The next
SFX integration case is a real system bank and cue with repeat limit
one; compare both normal replay and duplicate-suppressed replay before
generalizing to the other banks.

### Jitter sprite overlays: native renderer bindings

For all 40 copies, `check_jitter_sprite_bindings.py MODULE_DIRECTORY`
checks the original module hash, packet/rectangle/selector arguments,
private UV call target and three signed byte loads. The two renderer
shapes (19 and 21 copies) index one table at offsets 0, 100 and 180.
The SH-4 implementation no longer indexes across separate C array
members or calls a nonexistent imported UV writer. It uses the local
writer of each overlay: 38 eight-mode and two four-mode implementations.
There is no change to list ordering or the non-Dreamcast call target.

`sh dreamcast/tests/check_jitter_sprite.sh /path/to/sh-elf-gcc`
passed 27 cases each for B020 and B038. Both complete functions ran
under the SH-4 simulator with controlled rotations and projection,
checking all four corners, signed displacement for three sprites,
eight UV permutations plus the unhandled selector, and all three
ordering modes. This is packet and input coverage, not image parity.

Full music-enabled sweep `compile-1ag9tm25`: 523/896 original C units
plus four port units; 373 rejected, 437/762 callable overlay entries.
B020, B038, B108, B356, B394 and B448 are the six new callable units;
each object contains its local UV writer and no import for the old
UV alias. All 970 recorded unit/shared input hashes match. The cue
label corrections leave both original sound objects byte-identical to
the preceding build. The relocatable link `partial-c7sb2_zk` has 325
missing overlay entries and 2,150 other undefined names before libraries.
No full-game executable, game scene capture, or hardware result here.

### Save profiles, resident tables and three more overlay bindings

The native save/deck unit now uses one backing allocation for the two
retail profile labels at 0x0032f790. Each player record occupies
0xffa0 bytes; the separate side flag follows the second record. The
native projection scratch likewise has one 64-byte owner for both
names. The build materializes the named pointer-free numerical tables
from the hash-checked local executable, not EE pointers or code.

`check_save_profiles.sh` exercises the original initializer and game
accessors, checking both entire records, all 2,091 built-in deck
entries, rank thresholds and shared-storage writes. SH-4 simulation
and both installed Dreamcast BIOS Flycast modes passed all 30 checks
on their respective targets. Preserved guest:
`build/dreamcast/save-profiles-1RCUKI/guest.cdi`, SHA-256
`a864e6d4d5a01472e76353c3a9c700c09d92a25f8a1198f1ada685eccddc9ec5`.
This is an in-memory profile test, not VMU persistence.

Music-enabled sweep `compile-qp75ql_v`: 527/896 original units plus
four port units; 369 rejected. B276, B278 and B618 now contribute
callable objects, bringing the total to 440/762. All 972 recorded
input hashes match. The relocatable link `partial-nvgh4b6w` has
322 missing overlay entries and 2,123 other unresolved names before
libraries. The game does not yet link or boot.

For gameplay sound, the reference named above is AICA's private
`audio-irx-review-20261127/retail-audio-re-closeout.md`, together with
`bank-and-cue-contract.md` and `voice-allocation.md`. Use those for the
first real system-bank cue test; no new driver reverse engineering is
needed to start that work.

### Projection arithmetic, outline tables and seven card effects

Music-enabled build `compile-3m7t3b0q`: **534/896 original C units**
plus four port units; 362 rejected. C502, C503, C523, C525, C601,
C604 and C605 now contribute callable objects (447/762 total, none
lost). All 974 recorded source/shared input hashes match. Partial link
`partial-kf3o644d` leaves **315 missing entries and 2,068 other
undefined names** before libraries, down from 322 and 2,123.

* The unsigned-depth conversion now uses the original arithmetic
  without pulling in any EE syscall stubs. It resolves a dependency
  of 50 previously compiled objects. `check_projection_calls.py ELF
  MODULES` checks the original resident instructions and found 83
  direct calls across 56 hash-checked retail modules. At two sites C525
  stores the signed angle left in v0; the native angle function now
  returns that value rather than discarding it. Its two ring initializers
  and trail call also bind to their own verified private routines.
* `check_projection_numbers.sh CC [MKDCDISC]` covers 1,448 depth inputs,
  eight angle directions and a texture frame. The first direct-rounding
  oracle disagreed on 33 very large integers. The original performs a
  binary64 addition before single rounding; the independent two-stage
  integer oracle retains those 33 distinctions. SH-4 sim and both installed
  BIOS Flycast modes passed 1,457/1,457. Retained CDI
  `projection-numbers-GcP4OA/guest.cdi` SHA-256
  `a90ef7c1879969e68540ab561139534699cb48cd7862ab8143d05883936b1327`.
* Each of the 40 eight-point effect setup routines loads its own two
  numeric tables. The generator checks the original module identity,
  instruction operands and span. `check_effect_tables.py CC MODULES`
  separately verifies 95 assembled objects against the source bytes
  (43 modules). `check_outline_setup.sh CC MODULES` ran the real C601
  and C604 functions, 72 checks each including the seeded-random path.
  The initial fixture assumed width/height for a narrow floating-size
  texture; the original uses height/width there. No production aspect
  calculation was changed. C605's private quad writer also passed the
  12 overlapping-source/guard tests.

These are arithmetic, geometry setup and binding results, not a full
scene or title boot. C503 and C605 still reference one unmatched private
call each. For the startup path, Main_Init calls SzDebug_Init and
SzMsg_Initialize; both are still missing from the link. Next: resolve
their actual resident storage and packet-width contracts and exercise
the resulting startup calls before claiming the title can use them.

### Debug and message startup on SH-4

`SzDebug_Init` and `SzMsg_Initialize` now resolve in the music-enabled
game partial link. Both use their original state layouts, including the
interior labels for debug flags, text slots and default depth. The build
generates the mutable text data, 3,073 offsets, 369 packed glyphs and
palette tables from the owner's verified executable. No game data is
stored in the source patch. Native gradient packet fields are explicitly
64-bit; the scaled rectangle callback receives native 32-bit coordinates.

`sh dreamcast/tests/check_message_startup.sh ELF CC MKDCDISC` exercises
both initializers on poisoned storage, EFFECT absent/present, all 30 slot
addresses, initial and subsequent palette allocation, the three palette
packets, and the uploaded bytes for retail message 58. It also checks
duplicate load, scaled callback arguments and slot release. SH-4 simulator
and both installed BIOS Flycast modes: 63 checks, zero failures each.
Retained disc: `message-startup-byG09q/guest.cdi`, SHA-256
`b74ea2c58d0e93daf9450154c0b382aa09e6b17ee4c6ac78e9d24e20c61b8f72`.
These are initialization and packet tests, not visible text on the PVR.

Music-enabled full sweep `compile-c63sxao4`: **536/896 original C units**
plus four port units; 360 rejected, 447/762 callable overlay entries.
The two startup files are the only units that changed state; all 974
recorded input hashes match. `partial-hn41jucx/game.partial.o` has 315
missing overlay entries and 2,063 other unresolved imports before libraries.
The direct startup imports still missing from main include `SzModel_Init`,
`SzDuel_Initialize` and `SzBattle_Initialize`. Next: trace the model
initializer, its storage and its actual first-use callers. Gameplay SFX
remains a separate integration boundary against AICA's existing driver
closeout, starting with a real SYSTEM0 cue; the title does not boot yet.

### Model startup and slot lifetime

`src/battle/szmodel.c` now builds as an original SH-4 object. The
initializer and the 84-record main startup pass use native slot pointers,
the generated retail placement table, and the 32-record blur pool. The
nine folder strings are relocated, not copied as EE pointers. Packed
single-model reads no longer target fixed EE staging areas; successful reads
rejected at the pack callback release only request-owned buffers. A pending
first read prevents destruction or duplicate creation of its slot. The
separate aggregate `SzModel_LoadMerge` ownership path is not qualified.

`sh dreamcast/tests/check_model_startup.sh ELF CC [MKDCDISC]` runs the
actual initializer, main's model creation loop and slot operations. The
duel calls are checked at their interface (48 calls), not replaced in the
game. The simulator also forces allocation failure at slot seven and checks
the default draw callback's primitive and all eight cursor transitions
against the retail instructions at 0x1ee570. Result: 692 checks, zero
failures. Post-shot and blur simulator regressions passed (three registrations
and 248 blur checks). On the 16 MiB BIOS guest with the real heap, both
Flycast CPU modes passed all 485 checks using the same disc:
`model-startup-NkbFY9/guest.cdi`, SHA-256
`c0e1a47df07fd34237cce86d23f29cbdabe76719887104384ed715bccfb843c1`.
No submitted PVR image, streamed model, battle startup, or retail game
comparison is claimed by this test.

Music-enabled sweep `compile-dd7k7vk2`: **537/896 original objects**,
four port objects, 359 rejected; 447/762 callable overlay entries. All
975 recorded source/shared input digests match the working tree. The only
new original object since `compile-c63sxao4` is the model system.
`partial-hadxz91t/game.partial.o` still lacks 315 overlay entries and
2,039 other symbols before libraries (was 2,063). Main now resolves 13
previously missing imports, including the initializer, creation, preset,
load and placement table. Next startup blockers directly imported by
main are `SzDuel_Initialize` and `SzBattle_Initialize`; trace their
shared storage and exercise them before a title boot claim.

### Duel and battle startup on SH-4

The full duel action, duel entry and battle units now compile. Their cold
initializers use native shared state, including the scratch pointers in all
32 card requests. The 37 built-in duelist controller entries have SH-4
relocations and all their targets are defined in the partial link. This is
not execution coverage of those controllers. A separate optional loaded
duelist overlay still needs a native loader: do not copy EE instructions
to a fixed address and jump to them.

`sh dreamcast/tests/check_duel_startup.sh ELF CC [MKDCDISC]` tests the
actual duel and battle initialization, both players, all 49 board squares,
the request pool, all 854 card IDs, and the 3D battle option result.
The fixture uses cold-mode service controls; it does not run a duel or
draw a battle. The SH-4 simulator and both 16 MiB BIOS Flycast modes
each passed 1,793 checks without a failure. Retained guest:
`duel-startup-F9G74m/guest.cdi`, SHA-256
`fd525d3aa843d6755b58fa2d21c61ae7ab0031235f9405e95319d8164dbf163c`.

Music-enabled GCC 16.2 sweep `compile-99uqkbqm`: 540/896 original
units plus four port objects, 356 rejected, 447/762 callable overlay
entries. All 975 recorded source/shared inputs match. The three new
objects are the only changes in compilation status. The relocatable
link `partial-1_v1qgxu/game.partial.o` now supplies every direct
undefined symbol of `src/core/main.o`; dependencies further down remain.
It still lacks 315 overlay entries and 2,085 other imports before
libraries, up from 2,039 other imports as the newly compiled callers
expose their dependencies. No linked game image or title boot yet.
Next: isolate the transitive dependencies of the actual Main_Init path
and distinguish startup calls from functions merely sharing an object.
For gameplay SFX use the existing NTSC-U driver and bank/cue analysis
to exercise a real SYSTEM0 cue; no fresh driver RE is required.

### Camera, fades and actual startup dependencies

The zero unresolved direct imports from main.o did not mean the game could
link. On the above build, `dreamcast/startup_link.py` rooted at Main_Init
retained references to 1,741 unresolved names before libraries. It rebuilds
providers with separate sections when necessary and reads relocations left
after GC, not the undefined symbol table (which includes discarded uses).
This includes callbacks and tables whose branches may never execute during
cold start; it is not a count of functions executed to reach the title.

The missing camera view slot and its alternate name now share one SH-4
pointer. The camera request array, frame counter, camera cache and two
fade records have native storage. Camera creation calls the actual fog
setter ten times and uses the retail four-float forward vector, not a
matrix. The relative-view address is a native vector pointer. The C401
point-light input now backs the full three quadwords copied by the
resident setter. The fade sprite has room for the 64-bit alpha register
written at +0x28 after its three payload words; the old C stack object
ended at +0x28.

`sh dreamcast/tests/check_camera_startup.sh ELF CC [MKDCDISC]` verifies
the real view create/free, camera math, fog and light records, relative
vector, fade start/hold flags and all four alpha modes through the actual
sorter. There are 107 passing SH-4 simulator checks (includes allocation
failure) and 102 passing checks per 16 MiB Flycast BIOS mode with the
real heap. Both final runs used `camera-startup-yLNxPE/guest.cdi`, SHA-256
`0ce87869f52968092e45a8018c76ad7577dd880d22eb7057cfab370ddb1a0f1f`.
An earlier interpreter run of the shorter intermediate test timed out before
a guest result. The final guest checks packed output, not a displayed fade,
an original-game comparison, or execution of a full card effect.

Final sectioned music-enabled sweep: `build/dreamcast/compile-wyxzr176`.
All 975 recorded input digests matched. Four more original units (B177,
B285, B351 and C401) produced objects without losing any prior successes:
544/896 original C units, plus four port units. The full relocatable link
has 451/762 callable overlay providers and 311 still missing. This is not
an executable link. The original `main` path selected 552 objects and had
1,989 referenced unresolved names before libraries; the real KOS link,
with its CRT and the verified music archives, then failed on genuine game
dependencies. See `startup-sd5ktrx4/game-link.log` in that sweep.

The narrower `Main_Init` path (`startup-_lgt00kv/closure.json`) selects
521 objects with 1,743 referenced unresolved names before libraries. Two
directly actionable startup dependencies are the sound workspace reached
by `Main_Init -> SzSound_Init` and the PS2 RPC bind reached through
`SD_Init -> SD_InitializeDevice -> dotr_sound_device_init`. Use the existing audio
driver closeout to implement the native command and bank-loading path;
do not substitute a dummy bind or the test-only small buffer. Battle stage
data and other overlay dependencies remain independently unresolved.
