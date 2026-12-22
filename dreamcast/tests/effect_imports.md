# Effect overlay import checks

These are source and SH-4 simulator checks, not a rendered-frame test.
The original NTSC-U executable used for the instruction checks has SHA-1
`bee9fc13d12ab2818822d905d820320fc6427f23`. No game bytes are supplied.

| Resident entry | What the overlay needs |
| --- | --- |
| `00207500` (`ExGetMyOT`) | The address of the current draw list. Keep it as a pointer in the 77 routines whose local destination is a byte pointer. Other callers store address words. |
| `00202BF0` (`SzText_LoadRequest`) | Zero or the texture entry's 32-bit data word. Convert to a pointer only in pointer-valued consumers; preserve the high address bits. |
| `0020D0E0` (`RhGeom_GetVectorScalor`) | The first three floats at offsets 0, 4 and 8 of an array or record. No fourth lane participates. |
| `001F6CE0/CF0/D00` | Monster, duel and battle blackout setters each store the low byte of the argument. The typed resident entry takes a word. |
| `00107070` (`XYZ_POS_4`) | Add a float to one lane of each of four vertices. Full-width axis zero selects X; otherwise a low halfword of one selects Y; all other axes select Z. Return zero. |
| `001A22C0` | Return a signed 32-bit integer, truncating toward zero within range and saturating at either limit. The halfword consumers narrow at the use, not at the resident entry. |

For the last entry, 65 overlay routines store each conversion result as a
halfword. The eight other routines also use its low half, via a delay-slot
store, a halfword addition/store, or a sign-extending shift pair. Treating the
whole result as 16-bit would break other consumers; overlooking the narrowing
would also change a widened local such as the flip flag in b266.

From the repository root:

- `python3 dreamcast/tests/check_effect_import_calls.py /path/to/modules`
  verifies the original module hashes and counts address-matched calls inside
  each function: 77 draw-list calls and 196 conversions in 73 routines. It
  checks call targets, not the value of a register at runtime.
- `sh dreamcast/tests/check_vector_length.sh /path/to/sh-elf-gcc` tests vector
  records, byte offsets and unchanged storage; `DOTR_LENGTH_SCOPE=resident`
  compiles the whole geometry file in the retarget worktree.
- `sh dreamcast/tests/check_runtime_division.sh /path/to/sh-elf-gcc` tests
  whole-word and halfword conversion boundaries and checks all four vertices,
  including high-half axis inputs that distinguish a 64-bit argument from a
  prematurely truncated one.
- `sh dreamcast/tests/check_overlay_texture.sh /path/to/sh-elf-gcc` also
  compares the legacy draw-list import and its named resident entry against
  the address of the fixture's actual list.

At the end of this retarget batch the full working-tree compile of 896 source
files produced 339 little-endian SH-4 objects (73 resident and 266 overlay),
up from 302 with no previously emitted object lost. 61 resident and 496
overlay files still failed. This count includes earlier working-tree edits;
it is not a clean-commit compile count. The original-call audit and the
focused 224 division, 20 numeric, 54 vector, 242 texture/draw-list and 182
particle-vector simulator cases also passed from an isolated staged export.
No game executable or disc image was produced.

The next shared interfaces to resolve are the model-color setters and the
camera look-matrix destination. The latter is an output address, even though
the old resident wrapper calls its parameter `view`. Neither is a reason to
weaken the compiler's pointer diagnostics.
