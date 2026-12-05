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

Before making this the stock path, reserve the card palette's bank 0 across
campaign Save or restore any overlapping campaign CLUT after the modal
retires, before drawing the resumed scene. A composed game run and physical
VMU validation are still required.
