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

Each Dreamcast save is one VMS package (DOTR-SAVE, DOTR-SAVE-02 or DOTR-SAVE-03).
DRS1 encodes runs matching the initialization pattern or stores a raw record.
DRS3 groups the 854 seven-byte trunk descriptors before the owner/serial
stream, keeping random serials out of compressible runs. It replaces DRS2
for new packed records. Readers still accept DRS2's interleaved rows and DRS1.
Older executables cannot read DRS3. The VMU service wraps the chosen payload
in DRL1 (magic, little-endian 32-bit inner length, one LZ4 block) only
when the complete file saves at least one 512-byte block. One-block records
skip compression. If compression cannot fit or allocate, keep the inner format.
Older builds without DRL1 support cannot load compressed files.

With the shared media executor, one encoder and one decoder join ADX before
startup. The two 8 KiB stacks, 16,416-byte encoder state and 65,781-byte
decoder scratch cost 98,581 bytes plus metadata and alignment. Monster
motion borrows the same scratch. The picker reuses the spent capture for
LZ4 output and the spare record for DRS. On overwrite the spare holds the
original; that case and payloads larger than a record allocate DRS separately
(at most 65,781 bytes). Only the VMS package survives into the write.
The menu yields the game thread until each job retires. Load checks the VMS
CRC and exact inner length, then validates or restores inside the decoder
before the next job can reuse the scratch. No VMU I/O runs on the carrier.

Run `sh dreamcast/tests/check_block_workers.sh` for the SH-4 controlled
executor check. `sh dreamcast/tests/check_vmu_lz4.sh` exercises the standalone
profile, which allocates temporary codec state when no executor is selected.

One to 129 VMU blocks including the 128-byte header (no icons).
Replacement requires free space for the new chain as well as the old file.
The simulated single-owner collections (853 obtainable cards, one, three
or nine copies each) used 8, 21 and 61 blocks. These are examples, not
limits for traded collections. Three 61-block files leave only 17 of 200
blocks, insufficient to safely replace another 61-block file.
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
