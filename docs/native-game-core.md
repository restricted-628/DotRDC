# Dreamcast game core

The KOS CRT owns reset, stack and constructors. The Dreamcast build excludes the EE startup and Metrowerks runtime, rather than relying on dead stripping. Game startup validates the remaining configuration defaults; it does not set a Sony movie device. The native player selects its own paths. The CDVD-named compatibility switch still selects legacy file aliases; it does not select a PS2 drive.

The native game flip presents the PVR bank. Frame pacing and AI use elapsed KOS microseconds: the original NTSC-U deadlines and VBlank/callback order are retained without wrapping a simulated 16-bit counter. At frame end only expired effect groups lose their texture request bits; this housekeeping neither submits GS uploads nor retires a renderer's leases. The debug menu's old fixed-address texture viewer refuses the command on Dreamcast. It does not have a native replacement.

## Remaining boundaries

- **Files:** exact named KOS reads use a typed path directly in the ordinary queue. Model and sound callers still use the legacy basename and tagged-sector interface in `src/system/szfile.c`. Migrate those callers without changing queue, cancel or callback ownership.
- **Game presentation:** battle, duel menus, campaign UI, faces, slots and text still have object-level ordering-table, VIF or GS imports. Separate game state updates from these producers at their callers; do not count an unused function as a live frame path.
- **Saves:** ordinary Save/Continue have native VMU paths, but `src/campaign/tkmc.c` also compiles old memory-card command sequences. Verify alternate callers before removing them.
- **Sound:** follow `SDRPC_*` and `SDFS_ReadToEE` to the selected provider. A historical name backed by native code is not evidence of IOP execution; an archived object alone does not establish a live route.

## Checks

Run `sh dreamcast/tests/check_core_platform.sh` with the selected KOS tree and SH toolchain, and `sh dreamcast/tests/run_effect_helper.sh display-request` for presentation. `sh dreamcast/tests/check_duel_ai.sh` exercises AI behavior. `sh dreamcast/tests/check_file_request_kind.sh` checks legacy and exact named queue admission, including index wrap, a colliding basename, and refusal without publication.

`python3 dreamcast/tests/audit_core_imports.py <compile-report.json>` recompiles the ten game-logic directories, excluding the two retail startup files, using the report's per-source flags. Its JSON lists candidate imports for caller inspection. It does not cover inline register accesses, packed data layouts, the SDK, renderer, overlays or final link reachability. None of these checks establishes gameplay or hardware parity.
