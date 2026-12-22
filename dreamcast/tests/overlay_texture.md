# Overlay texture descriptors

An overlay can keep a descriptor pointer or its full 32-bit address in a game
record. The native import passes that address to the resident packet writer.
It is not a GS texture number or a PVR allocation. The EE build retains the
original local declarations; the generated symbol map must still corroborate
the native import.

Run `sh dreamcast/tests/check_overlay_texture.sh /path/to/sh-elf-gcc`.
The SH-4 simulator executes the real resident `ExAssignTexture` on synthetic
descriptors and whole primitive packets. The checks cover both register words,
the mode and flag bits, count-relative destination, disabled/null no-write
paths, signed/unsigned words, a pointer, single evaluation, and untouched
neighbors. No renderer is substituted or claimed.

In the full working tree the descriptor correction cleared all 153 assignment
diagnostics in 85 overlays, leaving five additional whole objects: b152, b270,
b293, b479 and b597. Other affected overlays still have unrelated errors.

The fixture also checks the texture width and height returned to an overlay as
floats. For kinds 0–9, an invalid kind at each end, and aliased outputs it
checks the exact stored words. This adds 24 cases (241 total). The 41 calls
across 38 overlay sources now agree with the SH-4 provider. Twelve additional
objects compiled in the full working tree, and each resolved the dimension
query in a relocatable link with the actual effect library.

The same command runs 150 additional SH-4 particle checks against the
resident three-lane add and multiply routines. They exercise the recovered
word and pointer representations, including an update whose source overlaps
an earlier destination lane. Both imports resolved in separate relocatable
links for b105, b273, b637, c548 and c557. Across the three interface changes
the full working-tree count went from 268 to 290 objects, with no losses.
Neither the packet test nor a relocatable link runs an overlay in the game.

The three-lane step test adds 32 checks across every lane mask and four byte
alignments, including the equality step followed by completion. No fourth
lane is read or written. The original b244 reset passes its row in the
integer argument register, and 10.0 and 1.0 in the two float registers;
its native call explicitly names them in the resident routine's order.
All 54 overlays previously reporting a step-call error cleared that diagnostic.
Seven more compiled, bringing the full working tree to 297 objects.
