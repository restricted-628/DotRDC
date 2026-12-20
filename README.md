# DotRDC
A port of the PS2 game "Yu-Gi-Oh! Duelists of the Roses" to the Dreamcast

## Original Dreamcast port (November 2026)

This branch preserves the first implementation for comparison with
[`codex/dreamcast-source`](https://github.com/restricted-628/DotRDC/tree/codex/dreamcast-source).
It is a source snapshot, not a merge of the two ports.

- [Native game](native/Makefile): start at [main.c](native/src/main.c) and
  [resident.c](native/src/resident.c) for the game loop and scene changes.
- [Renderer](native/src/renderer.c): [Stonehenge](native/src/renderer/campaign_video.inc),
  [Practice Duel](native/src/renderer/practice_video.inc),
  [texture transfers](native/src/renderer/texture_io.inc) and
  [render passes](native/src/renderer/render_passes.inc).
- [Title prototype](dreamcast/README.md): the earlier milestone. The native
  build also uses its title audio and sound effects.
- [Preparation tools](native/tools), [shared parsers](tools) and [tests](native/tests).

The native Makefile expects a matching KOS Experimental environment,
SH4ZAM and SH4DER, and a local checkout of
[dotr-decomp at c2096825](https://github.com/kira-502/dotr-decomp/tree/c20968253eb58f46d85cb59c9ce6047bf54dfeba)
at `work/dotr-decomp` or `DECOMP`. See [the upstream license](native/LICENSE.upstream-CC0).
Supply your own extracted game data, executable and texture archives via
`DISC`, `SLUS`, `TEXEVE` and `TEXETC`. Generated inputs, SDK checkouts,
disc images and game assets are not included.

The runtime sources are unchanged. One test, `practice_material_oracle.py`,
now reads the extracted game directory from the `DISC` environment variable
instead of a machine-specific path.
