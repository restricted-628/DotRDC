# Ordinary save: retail inventory and Dreamcast mapping

The NTSC-U writer creates directory `/BASLUS-20515`. Its filename pointers
at 0x29b068 and the consecutive offsets at 0x29b050 in SLUS_205.15 give:

| File | Bytes | Use |
| --- | ---: | --- |
| BASLUS-20515 | 65,776 | Game reads this on ordinary load |
| icon.sys | 964 | System browser metadata |
| icon00.ico | 58,024 | Browser model |
| icon01.ico | 58,024 | Browser model |
| icon02.ico | 59,032 | Browser model |

Total: 241,820 bytes before filesystem allocation. These are first-create
contents, not the bytes rewritten each time the player saves. See
`TakuSave_make_file`, `card_icon_make`, `TakuSave_card_file_write` and
`TakuLoad_card_file_open` in src/campaign/tkmc.c. The icon writer uses the
first three consecutive differences (0, 58024, 116048, 175080); the final
sector padding of the disc archive is not another file.

The game record has a four-byte header (including checksum), one 65,440-byte
selected profile and a 332-byte campaign tail. Both player profiles exist in
RAM; an ordinary single-card write does not serialize both. The trunk alone
accounts for 854 × 76 bytes. Each card retains nine eight-byte entries plus
four bytes of per-card data. Other profile fields include five recent cards,
three decks, map edits, flags and options; the campaign tail includes the
player name. No conclusion that all unnamed fields may be discarded.

The Dreamcast ordinary-save path makes one VMS package, DOTR-SAVE.
DRS1 encodes runs matching the versioned initialization pattern without
writing their values; other words survive verbatim. Dense records can use a
raw fallback. One to 129 VMU blocks including the 128-byte header (no icons).
Replacement requires free space for the new chain as well as the old file.
Read/lookup are synchronous; writes retain the packet until VMUFS retires
the request. A corrupt package or game checksum cannot publish game state.
Custom duel and trade read separate packages from A1 and B1. Each valid
record supplies that side's profile. A trade updates each card's profile
and checksum but retains its original header fields and campaign tail.
Both originals and available space are checked before the first write;
the original on the selected card is checked again at submission. The
two writes are not atomic. If B disappears after A commits, the menu
reports a second-side error and requires a fresh load before another
trade save. Whole-card format/unformat report failure and never erase a VMU.

The SH-4 simulator fixture (`check_compact_menu.sh`) uses the real menu and
profile initializer with in-memory media. With a zero campaign tail and
initialized profile, the payload is 13 bytes (141 packaged, one block).
The fixture also checks pending, missing and unformatted media, a missing
second trade VMU, changed media before the first write, removal after
the first commit, and refusal to format. These are simulator results, not
a measurement of a played campaign or physical media.

`check_core_platform.sh` runs the real service with controlled Maple and VMUFS
requests. It checks port changes, same-port restarts, refused submission and
destruction, volume states and shutdown while the request is still active.
