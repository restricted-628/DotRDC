# Split-link and offline bring-up preflight

Run this after the native resident link and fixed-member links, before staging
the first NTSC-U test disc. Use the resident ELF and GNU map from the same
link invocation and the SDK project input used by that link. Keep these inputs
and the JSON identities with the private build evidence.

```sh
python3 -B dreamcast/budget/preflight.py "$RESIDENT_ELF" \
    --map "$RESIDENT_MAP" --sdk "$KOS_BASE" --nm "$SH_ELF_NM" \
    --overlay-project "$DCO_PROJECT" --require-mmu-off \
    --heap-other-bytes "$MAIN_HEAP_OTHER_BYTES" \
    --heap-worker-stack "disc-worker:$DISC_WORKER_STACK_BYTES" \
    --reserve-bytes "$MAIN_OPERATING_RESERVE_BYTES" > split-preflight.json
```

Include one worker argument per simultaneously provisioned heap stack.
`disc-worker` illustrates the syntax. The link owner supplies actual workers,
paths and sizes. If phase configurations differ, run the preflight with each
admitted coexistence set and retain the highest charge. The command fails on
the existing resident/member gates, inconsistent map boundaries, an unsafe
startup clear, or insufficient planned main-heap margin. KOS clears
`[__bss_start, _end)` once during startup. Both the base and size of each DCo@
slot must agree in the program's sections, the project, and the map. The wide
clear can include holes and NOLOAD storage. Its byte count describes work at
startup and is already inside the resident address charge.

For the game candidate, `--require-mmu-off` verifies the explicit game
init flags in initialized ELF data and both KOS MMU hooks in the
startup-cleared BSS. The receipt records the flag word and
`mmu_off_at_startup`. Historical layout controls can omit this option.
The static startup check does not replace NTSC-U runtime evidence.

## Main heap and stack evidence

The command charges heap stack payloads separately from the rest of the
heap plan. **Heap other** includes the legacy packet arena until it is proven
absent, retained game/audio/graphics state, KOS objects, TCBs/TLS, allocator
headers/alignment/fragmentation, and any heap-backed child arenas. Attribute
stacks already included in those arenas to their parent or take them out of
the parent charge before listing them on the command line. The stack given to
`thd_create_ex()` can be caller-backed. A stack already in resident BSS is
charged by the linked image. In this SDK, the default dynamic thread stack
request is 32,768 bytes with 8-byte alignment. Idle and reaper use resident
512-byte arrays. The stock main/kernel stack is a fixed 64 KiB at the top
of main RAM.

On the integrated image collect, for every live main, worker and fiber
stack, owner and phase, backing (top, resident, heap or parent arena),
base, extent, measured peak depth, and ownership retirement event. For an
explicitly placed stack, check its half-open interval against the slots,
other backing and admitted heap extent. For heap stacks, account for
effective size and overhead through worker exit and reap. Include reserve
and remaining margin for each stack; do not infer depth from configured size.
Capture the allocation high-water at the overlapping phases listed in the
[phase recording contract](README.md#phase-recording-contract). This command's
positive residual is a static planning result. Worker high-water and
VBlank/Maple runtime gates appear as unverified in its output.

## NTSC-U VBlank and Maple bring-up

Record the exact checked video mode, cable, interlace/field mode and scanout
size separately from the authored 640×448 view. First qualify NTSC-U on the
selected integrated configuration. Each additional cable or scanout mode
needs its own result. The baseline diagnostic bridge expects 640×480 RGB565,
and its logical NTSC HBlank model uses monotonic time. Those are comparison
facts for the old path. The selected native mode comes from Integration
and Graphics. VBlank and logical game steps have distinct identities.

1. Verify the final startup reaches KOS with IRQ and Maple services enabled
   before taking a title or game frame. KOS enables interrupts before its
   optional Maple scan wait. KOS Maple's VBlank handler queues controller
   work and its DMA completion publishes results asynchronously. Let the
   driver own that sequence. A VBlank alone does not guarantee a new reply.
2. Keep the game's acquisition semantics: attachment/status, capture a
   completed snapshot, then commit frame buttons/edges once at the main frame
   boundary. In the baseline `Main_LoopProc()`, `SzPad_Status()` precedes
   game update/draw, and `Main_VSync()` calls `SzPad_VSync()` before
   `SzPad_Act()` commits the frame. The adapter copies descriptor and completed
   snapshot under a short IRQ exclusion. It owns no borrowed Maple pointer
   after restoring IRQs. Use KOS for VBlank and pad acquisition; preserve
   application cadence independently of display/TA completion.
3. In the coordinated guest trace, record monotonic timestamp, VBlank ordinal,
   video field, game frame ID, port, attach generation (or observed detach),
   Maple snapshot sequence, and the final held/pressed/repeat masks. Exercise
   no controller, attach without a completed reply, press/hold/release,
   digital-only and analog devices, hot detach/reconnect, and two independent
   ports. Show an absent/unready controller stays neutral, reconnect clears
   stale state, repeated snapshots do not manufacture new press edges, and
   the game can advance with neutral input. Use the existing
   `tests/pad_source.c` / `tests/present_game.c` cases as semantic controls.
4. Qualify cold offline disc boot, missing disc, missing content and recovery
   through the integrated entry point. Record the first visible native frame,
   useful error and return/continuation state, and lease/transfer retirement
   across failure. The boot path must function without dcload or another
   debug transport. Keep legacy hardware syscalls out of the selected native
   path and avoid IRQ-masked waits used as timing fixes. An absent controller
   or disc must not hold the application in an unbounded bring-up loop.

The first integrated guest remains dependent on the split link and Graphics
mode/integration contract. This checklist is a preflight, with runtime
evidence attached only after executing the named integrated image.
