# Ordinary Dreamcast Save and Load

The ordinary VMU file picker is a validation profile, not the default game
path. Build with `dreamcast/compile_c.py --vmu-file-picker` alongside the
existing KOS and native-scene selections. For `--native-assets` use the
verified VMU card-text directory produced by `tools/cook_vmu_card_text.py`.
Stage that exact `UI/CARDTEXT.PVR` with the executable. The old pack and the
VMU pack have separate build-time digest checks and cannot be interchanged.

Save and title Continue share the picker. Neither writes nor restores a
record until the matching progress screen is displayed. The existing
save-codec selection is unchanged.

The Dreamcast native UI build cooks its Saving animation from the
owner-authored [save spiral texture](assets/save-spiral.pvr) in this tree.
It is embedded in the executable in both picker profiles; no separate
disc asset or local override is needed.

The picker borrows palette entries 0–15. The display invalidates world
palette reuse before presenting the modal, even if it never gets a ticket.
After the modal retires, the campaign restores bank 0 before the first draw.
Consecutive campaign frames reuse the stone colors; sparks use a separate
range starting at entry 174.

Run `KOS_BASE=... sh dreamcast/tests/check_campaign_card_palette.sh <compile-dir> [sh-elf-gcc]`
with the generated stone texture plan. This checks the handoff with controlled
device and scene endpoints. A composed game run and physical VMU validation
are still required.
