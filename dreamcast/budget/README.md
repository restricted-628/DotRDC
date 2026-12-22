# Stock Dreamcast memory budget

Run the checker after linking the resident game. Give it the accepted KOS
source tree and the heap and operating reserve from the current budget.
For a split link, pass the SDK's `overlays.json` layout input. The optional
member check reads the fixed-linked ELFs relative to that file.

```sh
python3 -B dreamcast/budget/check.py /path/to/game.elf \
    --sdk /path/to/accepted/kos \
    --heap-bytes "${HEAP_BUDGET_BYTES}" --reserve-bytes "${MAIN_RESERVE_BYTES}" \
    --overlay-project /path/to/overlays.json --check-members
```

The command prints JSON and exits 0 for an admitted static layout. A rejected
layout exits 1 and gives a reason. Invalid ELF, project or member input can
produce a diagnostic on stderr before a JSON report. Omit the project when the
resident has no slots. Integration supplies the slot addresses, sizes, members,
heap demand and operating reserve. The default top stack charge is the pinned
KOS 64 KiB kernel/main stack. An explicit larger `--stack-bytes` is an accounting
limit for the checker. KOS still needs its own enforcement if a larger reserve
is part of the runtime design.

The checker measures initialized bytes and zero-fill from nonoverlapping
`PT_LOAD` ranges. Load span includes holes. Symbol rows and aliases contribute
no extra bytes. The physical charge before the heap runs from `0x8c000000`
to the four-byte-aligned KOS `_end`. It includes the 64 KiB below the
`0x8c010000` load address, linker alignment and NOLOAD reservations, even
ones outside the load segments. The SDK verifies each named slot against its
exact writable NOBITS section and verifies section bounds. The checker also
rejects initialized file bytes in a slot. Slot bytes are part of the
pre-heap charge. The heap budget is rounded to four bytes and must leave a
positive margin below the stock stack after the operating reserve.

Each optional member check includes BSS and holes between the slot base and
the last loaded byte. Headroom is per member in its fixed slot. It gives no
capacity back to the resident heap. Use the SDK package and verification
steps for the loader's package and identity checks.

## Phase recording contract

Integration records one ledger per executable/configuration hash. Attach the
resident budget report, overlay layout identity, measurement source and platform.
Record all byte counts as integers. Use `null` for an unknown value and state
which owner or lifetime is missing. Zero means an observed zero. The host
checker measures layout. The following records require actual runtime evidence.

| Ledger | Stock physical capacity | Charge and attribution |
| --- | ---: | --- |
| Main RAM | 16,777,216 | Charge the checker’s pre-heap extent and fixed top stack. Measure committed allocator backing including fragmentation and unused committed pages. Attribute KOS and game objects, worker stacks and TLS, arenas, DCo@ staging, gallery inputs, movie pictures, audio staging and callback queues to their backing regions. Use a separate charge for any proved disjoint physical reservation outside the heap and fixed ranges. |
| Display VRAM | 8,388,608 | Charge framebuffer(s), TA/OPB and overflow buffers, textures, movie upload targets, RTT and live transition overlap in VRAM. Count each physical region once, including scanout/readback aliases. |
| AICA sound RAM | 2,097,152 | Charge firmware and system reservations, sample banks, wave buffers and streaming halves in ARAM. A voice that borrows an existing sample does not allocate that sample again. Its references keep that region committed until retirement. |

Use the phases **boot/title**, **gallery/load**, **duel/effect swap**,
**movie enter/play/exit**, and **save/menu**. Subdivide a phase when necessary
to capture a distinct allocation or retirement boundary. For each phase and
domain record:

- `fixed_bytes` and `arena_reserved_bytes` for disjoint physical backing,
  and `live_peak_bytes` for live payload as an attribution counter. Name the
  parent owner of every arena or child allocation.
- `in_flight_peak_bytes` for committed backing whose reuse still awaits
  DMA, render, sound, loader or callback retirement. A borrowed region
  already in the charge stays there and is attributed as in flight.
- `transition`, `transition_overlap_peak_bytes` and `peak_committed_bytes`.
  Name predecessor and successor and capture a common timestamp or event
  sequence. The overlap counter describes simultaneous backing of both
  phases during the transition. The committed peak is the maximum union of
  occupied physical backing at a single measurement point. Do not add
  unrelated maxima from different instants or add attribution counters to it.
- `reserve_bytes` and `residual_bytes`, computed as physical capacity minus
  committed peak minus the explicit operating reserve. Record the event at
  the peak and identify any unresolved charge or address overlap.

Sample at initial backing creation, growth, allocation/admission, ownership
transfer and final retirement. Include transition entry, the point while old
and new owners coexist, and the last retirement. Mark old backing live until
the API actually guarantees reuse. A queued callback, DMA submission or
render ticket alone does not free a region. Reserve the entire top main
stack and report its observed depth separately. For heap-backed workers,
attribute their assigned stack extents within the heap and record each
observed depth against its own limit. For explicitly placed worker stacks,
verify each extent against slots, heap and other fixed ranges. Include KOS
as well as game allocations in the main heap measurement.

A phase is qualified only after all three ledgers have a measured positive
residual and no unresolved ownership or overlap. Static admission and phase
measurements are separate evidence.

### Native Compact and renderer cutover

Record the deck viewer, live board and 3D battle working sets in their
respective phases. Identify assets by cooked identity and record aliases
that share backing. For each asset, keep the source-slot extent and packed
disc bytes as inventory. The retail 1 MiB monster slot is an input bound.
Only actual committed native backing enters a RAM or VRAM ledger.

- In main RAM, attribute resident Compact chunks, materials, skin and
  motion data, decoded caches, pose and deformation scratch, upload
  staging, and CPU or DMA list arenas to their owners. Attribute shared
  workspaces once. Keep queued and pinned backing in the phase peak.
- In VRAM, capture framebuffer, TA, OPB, overflow and RTT reservations
  from the selected renderer configuration. Capture resident textures,
  palettes where backed by VRAM, and feedback targets as actual physical
  backing. Attribute aliases once and keep display VRAM separate from CPU
  staging. Report storage in distinct hardware pools in its own ledger.
- Record overlap when old and new models, textures, arenas or targets
  coexist during prefetch, scene transitions, effect swaps or feedback.
  Record the API, ticket or generation and retirement event for each
  in-flight owner. Check CPU/DMA list-source retirement separately from
  texture sampling completion, render-target write retirement, and scanout
  replacement. Track a framebuffer through any subsequent scanout borrow.

Before booking a legacy packet-arena saving, trace the old allocation
and its callers. The diagnostic path requests `2 * 0x180000 + 31`
bytes from the main heap at display startup. On the exact shipping link,
compare the resident ELF/map and audit selected direct, indirect and
fallback paths for GS/VIF/GIF writers, packet/ordering allocations and
legacy page backing. Confirm with allocation and retirement traces through
boot, scene entry and return, effects and error paths. Use the measured
change in committed backing for any saving. Carry an unresolved arena as
an open charge until the link and ownership evidence establish its absence.

## Host tests

```sh
DOTRDC_BUDGET_SDK=/path/to/accepted/kos \
    python3 -B -m unittest discover -s dreamcast/budget -v
```
