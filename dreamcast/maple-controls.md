# Standard Maple controls

The KOS pad snapshot and the native guide use the same button names. The
game still owns legality, dialog confirmation, repeat and tutorial scripting.

### Native debug menu

On controller 1, press **L + R + D-pad Up** together on a game screen and
release. D-pad Up/Down selects a row. Left/Right changes its value.
Leader powers and Hand rules use the original side masks (off, P1, P2,
both); Conceal cards toggles the duel's hidden-card display check. Edits
take effect when the game next reads that setting. For BGM and system
SE, A plays the selected ID and Y stops music. These use the live sound system:
a preview replaces the current music, it does not restore it automatically.
X advances one game tick and reopens the panel. B resumes. Disconnecting
the controller also resumes. The panel shows mode, frame, duel step (-1
outside duels) and free PVR allocation space in KiB.

The shared-window / shared-media game build enables this panel. It uses
the original sound menu values, not the PS2 mode launcher, memory pokes or
save-editing commands. It is unavailable during movie playback.

### Gameplay

| Context | Input | Action |
| --- | --- | --- |
| Human field cursor | Release L / R | Options / graveyard |
| Human field cursor | Hold both triggers, press Start | Open surrender confirmation |
| Human field cursor | Hold both triggers, tilt stick up / down | Zoom in / out |
| Human field cursor | Hold both triggers, press X / Y | Reset view / toggle info windows |
| Human field cursor | Start alone | End turn |
| Selected movable card | L / R | Toggle stance / facing |
| Deck, trunk or trade list | Hold Start + L / R | Previous / next primary sort key |
| Deck, trunk or trade list | Hold Start + Up / Down | Previous / next secondary sort key |
| Trunk | Hold Start + X / Y | Reincarnation / password |
| Trade list, either port | Hold Start + X / Y | Previous / next group |
| Trade list, port 1 | A / X | Add / remove an offer |
| Trade list, port 2 | X / A | Add / remove an offer |
| Trade list, either port | Y / B | Card detail / back when both players are browsing |
| Card library | Hold Start + L / R | Previous / next page |
| Trunk / deck / trade list | Tap Start and release | Assign leader / cycle deck / ready |

For list shortcuts, press Start first or together with the other key.
Holding Start for 12 samples claims the modifier even if no shortcut is
chosen, so releasing help does not also confirm an action. Plain L and R
still page the lists. The board uses its own trigger-release rules.
AI and scripted lessons keep their authored commands; Start in a scripted
lesson retains the original lesson exit behavior.

The Practice, deck and trade writers use the DUELGUID Maple glyphs. The
other player's offer list is read-only. Each trade port has its own idle
timer and shortcut guide, including while the other player is ready.

The gallery frame helpers are not a complete mode-6/8 screen. Capture
once with `dotr_gallery_bank_capture` after input. For deck building, the
panel lease must contain the visible leader's PICMINI row. A missing row
returns `-ENOENT` before the flying cards advance. The Practice portrait
pairs alone do not cover general deck editing. Poll
`dotr_gallery_bank_prepare_ghosts` before opening the display scene. Append
`dotr_gallery_bank_lists` for the title, counts, sortable panels, rows and
Maple paging prompts, then detail and `dotr_gallery_bank_ghosts` before
controls. For trade draw each
side's controls before its detail/ready fade. Retry packets from that same
bank; activate before submission and retire only after render completion
and last replay. See `check_core_platform.sh` and the generated-header
variant of `check_builddeck.sh` for SH-4 controls.
