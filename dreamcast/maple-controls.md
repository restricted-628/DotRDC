# Standard Maple controls

The KOS pad snapshot and the native guide use the same button names. The
game still owns legality, dialog confirmation, repeat and tutorial scripting.

| Context | Input | Action |
| --- | --- | --- |
| Human field cursor | Release L / R | Options / graveyard |
| Human field cursor | Hold both triggers, press Start | Open surrender confirmation |
| Human field cursor | Start alone | End turn |
| Selected movable card | L / R | Toggle stance / facing |
| Deck, trunk or trade list | Hold Start + L / R | Previous / next primary sort key |
| Deck, trunk or trade list | Hold Start + Up / Down | Previous / next secondary sort key |
| Trunk | Hold Start + X / Y | Reincarnation / password |
| Trade list, either port | Hold Start + X / Y | Previous / next group |
| Card library | Hold Start + L / R | Previous / next page |
| Trunk / deck / trade list | Tap Start and release | Assign leader / cycle deck / ready |

For list shortcuts, press Start first or together with the other key.
Holding Start for 12 samples claims the modifier even if no shortcut is
chosen, so releasing help does not also confirm an action. Plain L and R
still page the lists. The board uses its own trigger-release rules.
AI and scripted lessons keep their authored commands; Start in a scripted
lesson retains the original lesson exit behavior.

The Practice message writer draws inline controls from the held DUELGUID
button palette. Deck capture and prompt packets are tested separately;
the full mode-6 screen still needs to call `dotr_deck_capture_live` once
and append `dotr_deck_hints_append` after the cursor. Trade prompts and
other screens are not covered by that writer. See `check_core_platform.sh`
and the generated-header variant of `check_builddeck.sh` for SH-4 controls.
