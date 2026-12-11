# Dreamcast game core

The KOS CRT owns reset, stack and constructors. The Dreamcast build excludes the EE startup and Metrowerks runtime, rather than relying on dead stripping. Game startup validates the remaining configuration defaults; it does not set a Sony movie device. The native player selects its own paths. The CDVD-named compatibility switch still selects legacy file aliases; it does not select a PS2 drive.

The native game flip presents the PVR bank. Frame pacing and AI use elapsed KOS microseconds: the original NTSC-U deadlines and VBlank/callback order are retained without wrapping a simulated 16-bit counter. At frame end only expired effect groups lose their texture request bits; this housekeeping neither submits GS uploads nor retires a renderer's leases. The debug menu's old fixed-address texture viewer refuses the command on Dreamcast. It does not have a native replacement.

## Disc access

The selected Dreamcast build uses the toolchain's newlib, not the nine retail libc source files. Gameplay uses one file-backed KOS request per active read. AFS directory authentication can block during setup: for whole 2,048-byte sectors in a 32-byte-aligned buffer it calls `fs_iso9660_read_direct`. Ordinary byte prefixes use VFS. An aligned direct read that fails or comes back short is an error, not a reason to retry via another path.

Queued reads use `fs_iso9660_read_direct_async` for aligned whole sectors and the byte-range API otherwise. A game caller that must wait on the queue yields until **its own** completion; it neither drains unrelated work nor borrows another callback's result. It refuses to wait inside a file callback or while the movie owns the disc. Cancellation alone never releases the DMA destination. The sound-file existence probe opens and closes its own VFS descriptor without pumping the game queue.

The RH2 registry reads the eight original texture archives by disc-relative path (for example, `DATA/PICPACK.MRG`). Their byte ranges still come from the game. Queue-allocated buffers are 32-byte aligned for direct GD-ROM DMA; loose files with the same basename do not select the archive. Completion validates and relocates CPU-side RH2 descriptors. This is not a PVR upload. Ready-to-sample cooked textures have separate VRAM owners.

## Prepared texture and audio transfers

Sector-ready texture extents can go directly from GD-ROM to their reserved VRAM range. When the final texels are in main RAM (for example, a composed card face), the native uploader uses checked, blocking PVR DMA. The source, destination, offset and byte count must be 32-byte aligned. Transfer completion releases the source; the render ticket still governs reuse of the sampled texture.

Sound-bank metadata stays on the SH-4. The prepared Yamaha ADPCM payload goes to AICA wave RAM by asynchronous G2 DMA. A bank stays unpublished until the exact byte count completes and the request retires; a refused transfer does not fall back to a CPU copy. This is distinct from ADX music, which still needs decoding.

## Remaining boundaries

- **Files:** model, motion, texture and camera reads enter the queue by name and file-relative offset. Sound reads transfer exact bytes to the caller with no game-owned bounce sector. Original mapped names resolve to a canonical path; `Mnnn.GRP` reads stay inside the selected `SEGRP.MRG` member. The legacy sector lookup remains for callers that supply a tagged sector number. Exact AFS reads bypass basename aliases.
- **Game presentation:** battle, duel menus, campaign UI, faces, slots and text still have object-level ordering-table, VIF or GS imports. Separate game state updates from these producers at their callers; do not count an unused function as a live frame path.
- **Texture uploads:** `SzText_DoRequest_Pipe` and `SzText_Load_Pipe` still assemble GS packets. Check callers in the duel card/window, slot, face and campaign paths against their native PVR owners before removing these APIs.
- **Saves:** ordinary Save/Continue have native VMU paths, but `src/campaign/tkmc.c` also compiles old memory-card command sequences. Verify alternate callers before removing them.
- **Sound:** follow `SDRPC_*` and `SDFS_ReadToEE` to the selected provider. A historical name backed by native code is not evidence of IOP execution; an archived object alone does not establish a live route.

## Checks

Run `sh dreamcast/tests/check_core_platform.sh` with the selected KOS tree and SH toolchain, and `sh dreamcast/tests/run_effect_helper.sh display-request` for presentation. `sh dreamcast/tests/check_duel_ai.sh` exercises AI behavior. `sh dreamcast/tests/check_file_request_kind.sh` checks legacy and exact named queue admission, including index wrap, a colliding basename, and refusal without publication.

Run `python3 dreamcast/tests/audit_core_imports.py --all-core <compile-report.json>` to account for every non-overlay C file under `src/`, including the renderer, shared effects and SDK. It saves the deliberately excluded retail sources separately from the per-object import list. Without `--all-core`, it checks the ten game-logic directories. Neither mode proves final-link reachability or audits inline register accesses, packed layouts, generated data, or the platform libraries outside `src/`. Compilation is not gameplay or hardware parity.
