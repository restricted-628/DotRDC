# Dreamcast game core

The KOS CRT owns reset, stack and constructors. The Dreamcast build excludes the EE startup and Metrowerks runtime, rather than relying on dead stripping. Game startup validates the remaining configuration defaults; it does not set a Sony movie device. The native player selects its own paths.

The native game flip presents the PVR bank. Frame pacing and AI use elapsed KOS microseconds: the original NTSC-U deadlines and VBlank/callback order are retained without wrapping a simulated 16-bit counter. At frame end only expired effect groups lose their texture request bits; this housekeeping neither submits GS uploads nor retires a renderer's leases. The debug menu's old fixed-address texture viewer refuses the command on Dreamcast. It does not have a native replacement.

## Disc access

Dreamcast file routing does not use the PS2 `CDVD` environment switch. The build converts the 97 original map rows to disc-relative names (for example, `DATA/CMODULE.MRG`). The game queue can resolve authored archive aliases; an exact-name AFS request always opens the caller’s path, even if its basename matches a map row. Older tagged-sector requests use the map to select a file and offset, not a physical GD-ROM sector.

The selected Dreamcast build uses the toolchain's newlib, not the nine retail libc source files. Gameplay uses one file-backed KOS request per active read. AFS directory authentication can block during setup: for whole 2,048-byte sectors in a 32-byte-aligned buffer it calls `fs_iso9660_read_direct`. Ordinary byte prefixes use VFS. An aligned direct read that fails or comes back short is an error, not a reason to retry via another path.

Queued reads use `fs_iso9660_read_direct_async` for aligned whole sectors and the byte-range API otherwise. A game caller that must wait on the queue yields until **its own** completion; it neither drains unrelated work nor borrows another callback's result. It refuses to wait inside a file callback or while the movie owns the disc. Cancellation alone never releases the DMA destination. The sound-file existence probe opens and closes its own VFS descriptor without pumping the game queue.

The RH2 registry reads the eight original texture archives by disc-relative path (for example, `DATA/PICPACK.MRG`). Their byte ranges still come from the game. Queue-allocated buffers are 32-byte aligned for direct GD-ROM DMA; loose files with the same basename do not select the archive. Completion validates and relocates CPU-side RH2 descriptors. This is not a PVR upload. Ready-to-sample cooked textures have separate VRAM owners.

## Controller input

Controller input uses two native per-port records, not the PS2 pad DMA block. VBlank samples accumulate button bits until the game tick consumes them; repeat delay, analog attach timing and tutorial writes to the stick axes stay on the original game clock. Maple does not advertise DualShock button pressures to the game.

## Model file selection

The caller’s packed flag, not the PS2 `PACK` or `PACKALL` environment, selects the request. Packed card models first offer the physical ID to the selected practice owner; unclaimed cards read a 1 MiB window of `DATA/MONSTER.MRG`. Packed leaders use the authored offset table in `DATA/MODEL.MRG`. Other packed models use names such as `event007/event007.pck`. Explicit loose reads and the original rejected-pack fallback use `.rh0`. The queue owns the destination; there is no fixed EE staging address. This does not convert the contents of a legacy model or replace a selected Compact/AFS owner.

## Prepared texture and audio transfers

Sector-ready texture extents can go directly from GD-ROM to their reserved VRAM range. When the final texels are in main RAM (for example, a composed card face), the native uploader uses checked, blocking PVR DMA. The source, destination, offset and byte count must be 32-byte aligned. Transfer completion releases the source; the render ticket still governs reuse of the sampled texture.

For SFB2 sound banks, cold startup reads the SYSTEM0 cue directory and any samples required by software voices, then sends the contiguous hardware waveform region directly from GD-ROM to AICA before starting media playback. The file descriptor must describe a contiguous, non-interleaved ISO extent. The game publishes cues only after the transfer and any software-ring preparation retire. A rejected direct load fails startup; it does not publish or silently retry through the BIOS.

During playback, bank swaps use one reusable, at-most-32-KiB buffer between asynchronous disc reads and G2 DMA. No new read can overwrite it before the preceding DMA retires. SFB1 discs use this bounded route even at startup. The separately owned long-effect sources are retained only when their software voices require them. ADX decoding and music ownership are unchanged.

The SFX cooker writes SFB2. To upgrade previously cooked files without re-encoding, run `python3 dreamcast/sfx_author.py --repack OLD_SFB_DIR NEW_SFB_DIR` and stage the resulting banks under `/cd/SFX` with their new lengths and hashes. Keep old discs paired with their original manifests. Run `sh dreamcast/tests/check_sfx_wave_dma.sh /absolute/path/to/banks` for the pooled SH-4 transport fixture.

## VMU and screen ownership

The compact check, save, load, trade and custom-duel jobs poll VMUFS on A1 or B1. The service owns the volume record until request destruction. Restarting a job invalidates its pending result; a changed port cannot consume it. The game checks the encoded VMS size in blocks, never a PS2 KiB quota. The numbered Save/Continue picker keeps its own attachment and overwrite checks.

Native frames use game snapshots for title, loading and dialogs and the native fade layer. Original packet writers are isolated behind per-fixture `DOTR_TEST_*_REFERENCE` switches; the resident audit rejects those switches. The original platform declarations live in `include/ps2/platform.h`. Event setup and teardown remain game-owned. The castle packet comparison is not a native mode-12 renderer.

The native opening captures stone transforms and animated face parts without issuing GS commands. The original face writer, `TkCamp_Draw` dispatcher and model GS texture uploads are comparison-only on Dreamcast. Loose and packed RH0 reads bound relocation entries, texture rows and motion channels before binding. A merged model ends at the next member offset, not the allocation end. Embedded RH2 textures use the same CPU relocation as the texture registry. These checks cover the original game catalogue, not arbitrary model formats.

The practice board, wall, cursor, leader-base, card, panel and join layers use retained captures. The old stage, card-session, dialog and join dispatchers are comparison-only. Native card setup resets the draw priority and clears only bit 5 of the card state byte. The campaign starter records its three cards before advancing the slide; the native build does not open a card render target.

## Trade and duel setup (modes 8, 9, 13)

The gallery bank snapshots both Trade lists, offer counts, slides, dialog state and Maple prompts before either player can resort the live rows. Custom Duel copies the centered selection and preview from the 24 built-in and up to ten saved maps. Map Edit applies the cursor cross and advances its highlights once at capture; reuse that snapshot on retry. Both map views count the terrain in one pass. The PVR graph uses one header and a six-vertex strip per nonempty row.

For modes 9 and 13, acquire a gallery bank with the deck font, then call `dotr_gallery_bank_map` for the active map selector or editor HUD. The selector draws five numbered choices, a 7×7 preview, counts and Maple controls. L/R pages through the shared choices. In the editor, L/R cycles terrain; A, X or Start copies the validated board into the selected in-memory save slot, and B exits without copying. These are not VMU writes. Reuse the bank on packet retries; activate its palettes before replay and release it after the last sampling ticket.

With Deck Edit enabled, the gallery renderer also accepts Map Edit (13). It reserves the 15 Compact stage and terrain slots without leader assets. Phase 3 waits for both the board and windows. Each frame captures the base, editor cross and rotating piece, then the walls and marks. The left preview uses player one's colors. Its render ticket must complete before the HUD samples it. Replay keeps the board, window and preview leases until display retirement.

Custom Duel (9) uses the same renderer with Deck Edit enabled. It freezes the two player panels, menu choices, pending settings, Ready and exit state before reading portraits. Each player can preview three decks. A matching resident portrait needs no read; otherwise the frame borrows a verified 8 KiB pair from `DECKFACE.PVR` until final replay retirement. The Map Edit return reopens mode 9 without resetting the selections. The opponent policy below is unchanged.

Trade (8) uses the Deck Edit renderer for both five-row panels, independent card details, Ready, confirmation and exit. Each side retains its own artwork, including when both players inspect different variants of the same card. Inventory totals refresh on entry and after exchange. Rebuild `DECKFONT.PVR` together with the resident text records: the combined labels use 92 cells in the same 32 KiB texture.

Trade and Custom Duel capture the VMU message from duel window 3. The gallery submits the popup above both panels and below fades, using the existing card text and frame packages. PAL4 bank 34 avoids the two window banks, digits, buttons and deck text. A changed message cannot replace a surface pinned by an older frame. The separate numbered Save/Load picker still owns its own screen. Actual VMU writes, entry into an ordinary duel and visual comparison with both controllers need end-to-end verification.

### Custom Duel opponent selection — planned, not implemented

If a second controller is connected and has a valid save on its VMU, load that save for two-player play. Otherwise default to Deck Master K and let the player cycle through the available Deck Masters. VMU error codes never determine which other opponents are available.

For the public release, K is always available. Unlock S after finishing the Lancastrian campaign, T after finishing the Yorkist campaign, and I after finishing both. Both completions leave all four available.

## Slot machine (mode 15)

With Deck Edit selected, mode 15 uses the gallery renderer. `ShSlot_Act` handles the X/Y/B reel stops. Preparation calls `dotr_slot_capture` once per draw for reel positions, clipped cards, lamps, rewards and flares. A late read or a packet retry must reuse that snapshot. The ordered UI draws the reels, frame and regular or fever award. The lamp blend and reel shading still need a visual comparison.

Build `UI/SLOT.PVR` with `cook_deck_slot.py` from the original NTSC-U ISO or TEXETC.MRG. The five VQ views take 153,600 bytes. Load them directly into VRAM and check each digest before use. Visible cards share verified 18,432-byte rows from `DATA/PICTURE.VQ` across up to three banks. Only unreferenced rows can be replaced. Drain unfinished transfers and retire all sampled banks before releasing textures.

## Full battle stages

For a retained board, duel state 2 waits for `battle_enter` before switching music or starting combat. Poll the Compact field, then call `dotr_battle_fields_publish` once ready. It checks slots 7–19 against the original ring and stage tables without unloading the 17 board and terrain slots. State 7 waits for `battle_leave` before applying results. Release the last render and replay views before closing the field; close restores the board's previous visibility. Mode close drains a partial entry too.

These callbacks are a pair. The abbreviated tutorial owner does not install them. Full combat still needs a presenter; an unhandled full battle on a retained board refuses the destructive legacy merge. `check_model_startup.sh` runs the actual duel entry and return states for all ten fields with controlled renderer, combat and sound endpoints. It checks that retries never repeat the music switch, unit entry, result or camera restore.

`dotr_battle_capture_stage` runs the original light, sound and animation updates once. Consume each placement immediately, including the water parts' temporary animation frames. Keep mirror and shadow requests in sequence. Replaying a submitted frame must not repeat this callback. Compact models use their admitted clip mask and frame counts for speed, frame, and maximum-frame access, without installing dummy MOT pointers.

For Sea, regenerate the resident data: the reflection plane at 0x292310 needs all four corners. The scene's mirror request carries a reflected camera, water mask, visible actors with alpha overrides, ring, sky light, and five ordered samples of one image. The first four samples move; the last is fixed. Copy the request during capture. Never advance the ripple history or RNG on replay. `check_stage_capture.sh` compares the sequence with the original draw using controlled view and packet endpoints. The render target and its sampling lifetime are still presenter responsibilities.

## Campaign map

`dotr_campaign_capture_map` visits the ground, castles, route markers and ship in the original order. Copy the optional XYZ and rotation values during each visit. The game still advances travel, requests the departure effect, records arrival and updates the leader. Capture once per game tick; a visitor failure is fatal to that capture. Replay retained data, never the state update.

## Remaining boundaries

`dotr_scene_capture_battle` and `dotr_scene_capture_map` take a slot-indexed array of leased Compact models. They build opaque, cutout and ordered spans, reusing prepared state for consecutive markers and scaled arena pieces. Water motion is sampled per instance. Supply the battle shadow and mirror writer via `special`; unsupported draws fail without publishing the partial spans. These helpers don't install a world or load the assets.

- **Files:** model, motion, texture and camera reads enter the queue by name and file-relative offset. Sound reads transfer exact bytes to the caller with no game-owned bounce sector. Original mapped names resolve to a canonical path; `Mnnn.GRP` reads stay inside the selected `SEGRP.MRG` member. The legacy sector lookup remains for callers that supply a tagged sector number. Exact AFS reads bypass basename aliases.
- **Game presentation:** the original battle, model, menu, campaign, message, GS upload and palette packet paths are comparison-only. Native unit capture requires a visitor. The campaign map and full battle still need complete presenters.
- **Native providers with historical names:** `g.c` uses the SH4ZAM vector provider, `sd.c` enters native sound initialization, and `sd_queue.c` reads to the caller through the sound queue.
- **Shared overlay dependencies:** `objlib.c`, `exprim.c`, `rhbase.c`, `rhtext.c` and `sdk/dreamcast/game_packets.c` retain the shared ordering, depth, texture flush and packet builders. Replace these alongside their overlay consumers. An object reference alone does not establish live frame usage.

## Checks

`KOS_BASE=<SDK> sh dreamcast/tests/check_scene_models.sh <NTSC-U ELF>` runs both game visitors through the scene adapter with controlled model and packet endpoints. It checks pose reuse, water sampling, special requests, stale/missing slots and failure before span publication. This is not a pixel test.

Run `sh dreamcast/tests/check_stage_capture.sh <NTSC-U ELF>` to compare all ten battle stage layouts and their draw-time changes with controlled model and sound endpoints. `KOS_BASE=<SDK> sh dreamcast/tests/check_model_frame.sh` checks the live animation APIs and frame advance on retained and original slots.

Run `sh dreamcast/tests/check_duel_setup.sh <NTSC-U ELF>` for the 49 cursor positions, both saved profiles, map confirmation, editor controls and Trade state. Pass the SH compiler, KOS tree and generated headers after the ELF to `sh dreamcast/tests/check_builddeck.sh` for the retained gallery bank and PVR packet checks, including all 34 map selections, five editable slots and ten terrain types.

`python3 dreamcast/tests/check_viewer_transition.py <NTSC-U ELF>` checks the Map Edit push, readiness and pop. `python3 dreamcast/tests/check_deck_world.py <KOS> <headers> <deck-assets>` checks three-bank replay, preview placement and delayed retirement with controlled game and device endpoints.

Run `python3 -B dreamcast/tests/check_model_spans.py <NTSC-U ISO>` for the 297 scene/leader and 683 monster members. Run `sh dreamcast/tests/check_model_startup.sh <NTSC-U ELF> sh-elf-gcc '' <NTSC-U ISO>` for the real merged pair, load requests and motion callbacks under SH simulation.

Run `sh dreamcast/tests/check_campaign_map.sh <NTSC-U ELF>` to compare native and original model order, transforms and travel state over five destinations. It uses controlled math, effect and leader endpoints, not a rendered frame.

Run `sh dreamcast/tests/check_slot_mode.sh <NTSC-U ELF>` to compare the native and legacy spin, stop and payout traces and test card clipping across a complete symbol scroll. Append `<SH compiler> <DATA directory>` to the deck-world check to exercise the reel sheets and card-row lifetime with TEXETC.MRG and PICTURE.VQ. `sh dreamcast/tests/check_card_node.sh` exercises native card projection.

Run `sh dreamcast/tests/check_face_slots.sh` for both native and original face controls. The texture fixture (`sh dreamcast/tests/run_effect_helper.sh textures`) checks malformed, repeated and shared-pack reads. The core platform check verifies that native capture symbols survive without the retired packet entry points.

In the import audit's `units.json`, `inspect` tracks the original device-name checks. `packet_imports` and `packet_definitions` also flag intermediate writers and their callers, including objects without a device import. Count the union, not the sum.

Run `sh dreamcast/tests/check_core_platform.sh` with the selected KOS tree and SH toolchain, and `sh dreamcast/tests/run_effect_helper.sh display-request` for presentation. `sh dreamcast/tests/check_duel_ai.sh` exercises AI behavior. `sh dreamcast/tests/check_file_request_kind.sh` checks legacy and exact named queue admission, including index wrap, a colliding basename, and refusal without publication.

Run `python3 dreamcast/tests/audit_core_imports.py --all-core <compile-report.json>` to account for every non-overlay C file under `src/`, including the renderer, shared effects and SDK. It saves the deliberately excluded retail sources separately from the per-object import list. Without `--all-core`, it checks the ten game-logic directories. Neither mode proves final-link reachability or audits inline register accesses, packed layouts, generated data, or the platform libraries outside `src/`. Compilation is not gameplay or hardware parity.
