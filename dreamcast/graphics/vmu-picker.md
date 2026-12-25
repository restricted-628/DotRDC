# Ordinary Dreamcast Save and Load

Native builds default to three Save/Continue files per VMU. The original
`DOTR-SAVE` remains slot 1. The other files are `DOTR-SAVE-02` and
`DOTR-SAVE-03`. Use `--no-vmu-file-picker` for single-file comparisons.
With the picker, stage the compile directory's `files/UI/CARDTEXT.PVR`,
not the old input. The build accepts the checked VMU card-text directory
or regenerates the same pack from the original CARDTEXT and NTSC-U ELF.

Campaign Save goes straight from Yes to the three files on controller A's
first VMU (A1, otherwise A2). B closes the list. Removing the selected VMU
does not redirect an open list to another device. Title Continue keeps the
device selector for existing saves on other ports. Neither writes nor restores a
record until the matching progress screen is displayed. The existing
save-codec selection is unchanged. The picker prepares one VMS per choice,
using the capture record for compressed output once encoding finishes.
Overwrite keeps the original record for revalidation. The VMU must have
space for the entire new file before the old one can be retired.

The Dreamcast native UI build cooks its Saving animation from the
owner-authored [save spiral texture](assets/save-spiral.pvr) in this tree.
It is embedded in the executable in both picker profiles; no separate
disc asset or local override is needed.

Campaign Save captures the last displayed map and HUD once, before drawing
the prompt. The dimmed snapshot uses a 640×512 RGB565 stride texture (640 KiB)
until the modal retires. If allocation fails, only the backdrop is omitted.
The picker borrows palette entries 0–15. The display invalidates world
palette reuse before presenting the modal, even if it never gets a ticket.
After the modal retires, the campaign restores bank 0 before the first draw.
Consecutive campaign frames reuse the stone colors; sparks use a separate
range starting at entry 174.

Run `KOS_BASE=... sh dreamcast/tests/check_campaign_card_palette.sh <compile-dir> [sh-elf-gcc]`
with the generated stone texture plan. This checks the handoff with controlled
device and scene endpoints. A composed game run and physical VMU validation
are still required.
