# Resident duel AI on SH-4

Run `sh dreamcast/tests/check_duel_ai.sh /path/to/sh-elf-gcc`. The sibling
SH-4 linker, nm, and GDB with simulator support are required. Output is
kept in a new ignored build directory on every run.

All 22 resident controller and planning C files compile with GCC 16.2.
The script links the objects together with `ld -r` and saves the unresolved
imports. In particular, the original alternate spellings for input-queue
conversion and three fusion-tree routines now bind to their resident C
definitions. Their identities come from `config/linker_syms.txt` and
`config/symbol_addrs.txt`, not runtime PS2 addresses.

The separate simulator executable tests task lookup and record writes,
unit counting, orthogonal and diagonal movement permissions, trap response
selection, Mai's invader-card lookup, and the default-controller forwarding
used by duelist 16. It calls real game routines against controlled inputs.
It does not run whole opponent turns or test the strategy of all duelists.

At this checkpoint the full retarget worktree produces 249 of 896 target
objects (66 resident/SDK, 183 overlays); 647 C units are still rejected.
The AI relocatable is not a final game link: it has 136 external symbol
dependencies, including 33 legacy linker aliases. These need their actual
providers and compatible target calling conventions. No full game ELF, new
CDI, Flycast gameplay run or original-game comparison was claimed there.

The next link pass binds the remaining AI alternate call names to their
resident definitions, including Joey's signed target-search result. The
AI-only relocatable has 99 external symbols after binding (136 before).
Linking board, map, unit, turn state and rule utilities supplies 62 of those
99 original imports; those providers also bring dependencies of their own.
The script preserves both import lists.

The second SH-4 simulator fixture runs 274 checks: Jasper's Exodia and trap
summon choices against actual board/leader records, invalid slot handling,
both sides' 22-unit masks, effect-owner inversion and side selection, and
Joey's complete 16-argument search handoff and returned result. The last
uses a controlled search provider; the board tests use the real map and
unit lookup. Neither executable claims a whole duel.
