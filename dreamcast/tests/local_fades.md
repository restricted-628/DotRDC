# Full-screen overlay fades

Run `sh dreamcast/tests/check_local_fades.sh /path/to/sh-elf-gcc` for the two
production fade bodies, or append `module` to compile the complete b173 and
b439 translation units when their other dependencies are available. Both use
the SH-4 simulator. Only the draw-queue submission is replaced with a packet
observer; this does not render an image.

The 91 source sites belong to two families: 56 with a 337-instruction retail
routine and 35 with a 310-instruction routine. Each original module was matched
to its SHA-1 in `config/modules.tsv`; its caller targets its own routine, not a
resident export. Each family's instruction body matched across its copies. The
caller supplies the timer address and ordering-table value. The two other
values in the older declarations are assigned by the callee before use.

Each fixture covers all 256 flag bytes in four timer states and checks the
result, timer/surrounding bytes, packet count, submission order, coordinates,
colors and per-vertex alpha. Both families passed all 1,024 cases independently.
In the full worktree compile, 40 of these overlays emitted SH-4 objects; each
has a local fade symbol and no undefined reference to the alternate name.
Before the change, all 35 existing objects in this group had that undefined
reference despite containing the intended local routine. The other 51 still
have unrelated compile errors. Neither the packet test nor the symbol check
establishes overlay linking, PVR rendering or in-game presentation.
