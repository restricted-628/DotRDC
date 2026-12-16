# Battle fields and Sea (stage 4)

The SH4DER Practice profile installs the arena callbacks on the board
renderer. D38 case 2 prepares the chosen field before battle initialization;
case 7 retires its last replay before restoring the board. Neither switches
renderers. The tutorial still uses short combat.

With `--practice-effect-assets`, campaign battle selection and Custom Duel
confirmation request the same retained board explicitly. Keep the stack
argument: campaign ends its parent, Custom Duel retains it. The latter
uses a black frame, not the loading atlas, while the board is pending.
Help and debug pushes do not opt in. Board IDs 0–45 are built in, 46–50
and 51–55 select each player's saved maps. Only the terrain under combat
selects an arena (0–9). The Compact plans cover 683 distinct bodies in 685 role plans:
62 inline bodies and 621 on-demand field recipes. That includes all 23
leaders and 379 nonleader models in the built-in deck rows 26–50.
Only the two combatants are held by the arena. A shared recipe does not
mean a shared pose or clock. Read one to three sectors from DATA/ACTORS.BIN
on demand for their bounds and references into the matching MONSTER.AFS.
The field recipes preserve sparse motion slots and up to 15 textures,
including compact VQ codebooks. The texture DMA owns whole sectors; sampling
uses only the logical payload. Translucent strips keep their source-alpha
or additive destination factors in the actor draw and Sea reflection.
For 51 field models, ACTORS.BIN also holds one sector-aligned texture
pair. Models 92 and 475 use two pairs with independent clocks. One
verified transfer per pair loads both views into VRAM. The actor selects
prebound materials without rewriting sampled texels. Models 8 and 548
instead apply per-strip UV offsets to synchronized sheets. Model 8 uses
an 85-row pitch to preserve the five rows below its 80-row copy region;
the guarded texture replaces the original at the same size. Sea previews
the same phase on a copy of the actor's state; only the main draw advances it.
Before starting the field, D38 checks both card IDs against the current
model bookings and waits for publication.
The extended recipes use precomputed, twiddled texture views and strip
ranges rather than copying animated texels every tick. Graded alpha uses
ARGB4444, not a one-bit cutout. Model 679's subtractive prefix is bracketed
by two destination inversions in the ordered pass, including in reflections.
Rebuild ACTORS.BIN and its matching recipe header together.

On admission, remap sparse joints to dense palette slots. Use the SDK
Compact work visitor when available, otherwise group runs directly from
the packed skin rows. Each rigid group reuses its SH-4 matrix. Weighted
rows keep their authored influence order and all output stays indexed by
the original vertex number. Skip the optional schedule when the stream
is already contiguous, it exceeds 8 KiB, or its allocation fails.

The arena projects directly from checked, single-influence Compact rows.
Labyrinth needs 7,860 projections; only the board and leaders use the
2,048 expanded sample descriptors. On SH-4 this saves 59,360 bytes versus
the former 7,040-entry buffers after alignment. Ordinary arena strips drop
only end triangles entirely outside one display edge. Preserve strip
winding, including when the first retained index is odd.

Each binding counts list-local headers and corners once. Reserve cutout
and ordered space from the loaded scenery and actor costs before recording.
The shared ring alone can use 186,560 cutout bytes. Shadow masks share
their unused tails. Sea accounts for the reflected ring and ship and can
borrow HUD preview storage and the empty display actor range for the
reflected ordered and cutout lists until COMPLETE. These are CPU spans,
not extra VRAM. Repeated placements and clipping still need runtime checks.

After the offscreen pass, filtered actors share the two coverage ranges.
The adjacent HUD cutout (when hidden) and retired offscreen scratch bring
the pool to 845,600 bytes. Selected terrain uses the preserved depth in the
ordered field pass and never borrows that scratch. Two all-visible model 671 silhouettes need
831,040 bytes. Each cropped color pass borrows its future ordered output
until COMPLETE, then the composite replaces it. Aborting an unpublished
frame must drain that pass before releasing the two actor loans.

On the board, model 668 needs 50,112 cutout bytes at full visibility,
more than the default 32 KiB. When the bound exceeds the remaining space,
count visible packets before shifting live list prefixes into opaque
slack. Never expand the total budget. Run `check_field_mesh.py` with
physical IDs `671 668 679 512 372 614` for the duplicate-body controls.
These packet tests do not establish a full scene's TA or VRAM peak.

The arena replaces the board geometry, not the unit, window, effect and
after-draw clocks. The two visible units borrow their exact slot generations
from the arena frame. Normal and Grass render the ring and actors into one
512×128 RGB565 silhouette atlas (128 KiB per sampling bank) and project
seven fading bands for each caster. This is a lower-resolution approximation.
The Sea and shadow passes borrow the tint and coverage scratch sequentially.
Neither needs another packet arena. The [field pack](../storage/AFS.md)
keeps the actors' two palette banks intact while D38 hides the player panels.

## Campaign map geometry

Use `prepare_battle_fields.py --campaign-map` before binding the AFS
recipes to include group 3/sets 0 and 2 alongside the ten arenas. The map has
32 Compact models (slots 34–65), 28 shared images, 894 KiB of texture
storage and one PAL8 bank. It has no arena ring. Slots 40 and 41 own
MOT0 clips of 301 and 601 frames. Slot 65 is untextured.

The late Stonehenge scenes use IDs 0–9 (slots 34–43), not the eight
opening models. They have 11 images, 1,088 KiB of textures, one PAL8
bank and 501/100-frame clips at slots 37/38. In-mode swaps wait for
render completion and release replay banks before changing group 3.
The HUD and leaders remain resident. Audio and files continue while
the game holds the pending draw.

After the outgoing scene retires, `dotr_map_fields_begin` reserves the
event slots. Use the common fields poll and publish functions. A successful
`dotr_map_fields_acquire` returns a scene and lease; set its work pointer
before calling `dotr_scene_capture_map` once. Activate the palette after
incompatible readers retire, release each lease after its last replay
completes, and retry close until both reads and leases have drained.

The map binding fixture (`check_battle_fields.py --map-only`) controls the
device and leader endpoints. The game's `--campaign-map-models` selection
installs the mode-11 presenter and retains the HUD, portraits and rival
preview separately from the field.

## Sea pass

1. Use `dotr_battle_frame_acquire` after unit entry. Activate the field with
   the returned lease after previous palette users retire. Keep the field and
   up to two visible actor loans through the last replay. Use one stable, zeroed
   `dotr_sea_pass_t` per retained bank. Allocate the reflection packet scratch
   separately from all three display spans.
2. Call `dotr_sea_record` once with the applied camera and paused game time in
   seconds. Slot 15 supplies the silhouette. The actor slots, shared ring (7)
   and ship (16) use the game's reflected camera. Do not mirror it again.
3. Retry `dotr_sea_resolve` on `-EAGAIN` with the same bank and preceding ticket.
   The visible path renders a 320×224 viewport into linear 512×256 RGB565
   storage (256 KiB per allocated bank). The owner can reuse packet scratch
   after successful resolution. An invisible surface needs no new render.
4. The game appends to the resolved spans and submits the complete frame
   through the board compositor. Supply its last reader to `dotr_sea_retire`,
   including replays. Only then release the field and actors. An uncertain
   submission retains the loans. The standalone `dotr_sea_submit` helper
   instead reserves the entire ordered-field list.

`sh dreamcast/tests/check_battle_room.sh` with the SDK environment loaded
exercises delayed combatant admission, both unit draw callbacks and replay
drain on ten terrains with controlled asset and device endpoints. It skips
the combat sequence. Run `sh dreamcast/tests/check_battle_world.sh`
for controlled actor animation, light-camera clipping, shadow packets,
palette exclusion, retry and replay tests. It controls the game inputs
and GPU endpoints, not the elapsed time or final pixels.

Slots 8 (sky), 10 (base ocean) and 15 (surface and reflection mask) retain
homogeneous X, Y and W until strip emission. Keep interior runs intact and
use the KOS frustum clipper on boundary triangles, including triangles with
no corner inside. Apply the reflection offset to the clipped screen position.
For a preview using bind-space vertices, subtract the scaled bind translation
and apply the parent scale to child motion. Model 401's peak vertical motion
is 2 units, not 58.5.

`DOTR_SEA_FIVE_LAYERS` keeps four offset samples and one centered sample.
`DOTR_SEA_WAVES` approximates their blend with one weighted lookup, bent by
two SH4DER waves. Neither path moves the authored silhouette. Run
`dreamcast/tests/check_battle_fields.py` as in [AFS.md](../storage/AFS.md)
for controlled SH-4 coverage. The simulator does not establish pixel parity,
frame rate or full-scene memory fit.

For a full-visibility stress report, pass the field and actor simulator
logs to `python3 dreamcast/tests/check_battle_occupancy.py FIELD_LOG MESH_LOG
--ordered-kib 80` (64 without C612). Use `check_field_mesh.py` with
`671 668 679 512 372 614` for 21 pairs per terrain. The balance excludes
UI, additional effects and offscreen targets; a positive total does not
guarantee each list fits. A negative total is not a measured overflow.
