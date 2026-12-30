---
id: 0132
title: Button prompts from a sheet of our own, picked by overrides
status: in-progress
created: 2026-12-25
---

# Button prompts from a sheet of our own, picked by overrides

2026-12-25 (the user, on a picture of the prompt sheet): thin leftovers of the old art show beside many redrawn
prompts. The prompts need not be put into the game's textures at all, nor be drawn by the app over the picture:
the game's own code can be made to draw ours, by overrides.

## Today
The setup repaints the prompt cells of the game's sheets (`message/parts.ctxb`, the ocarina's, file select's and
name entry's) on the texture pack's copy, one image a device, and the app swaps the whole texture as the device
changes. The pack's artists drew some cells past their edges, so the old art's rim stayed.

## Design
- One sheet of ours in the game's files with every prompt once a device: pad, keyboard, touch, and dimmed where the
  game has a dimmed one, on nothing else. The setup writes it; no texture of the game's is repainted for a prompt.
- The patch picks the cell by the device in use (the slot link's `device`), so no texture is swapped.
- The game's functions that show a prompt are overridden to use it: the message text's icons, the staff's notes, the
  ocarina page's five letters and the song list's small ones, BACK's letter on file select, its options and the name
  entry. Ours that draw from the game's sheet (`MenuCanvas::icon`, the slots, the ocarina's buttons) take theirs from it.
- MM3D the same, after it.
- What is not a prompt (the inventory's cells, the counts' digits) stays an edit of its texture.

## Progress
- OoT3D: the sheet is `sets/hud/oot3d-prompts.json`, drawn by `app/setup/imaging/prompt_sheet.cpp` and picked by
  `patch/oot3d/prompts.cpp`; overridden: `Sprite_SetQuad`, `MessageElement_Update` and `MessageBox_Init`
  (`message_prompts.cpp`), `OcarinaScreen_PlaceSongNotes` and `OcarinaScreen_Draw` (`ocarina_letters.cpp`),
  `FileChoose_Draw`, `Dialog_Draw` and `GameState_Destroy` (`back_prompt.cpp`). BACK's B is part of its art, so ours
  covers it, a filled button on every device. The game's sheets are edited for no prompt any more.
- The setup writes the sheet into the game's files (`rom:/prompts/sheet.ctxb`, 32 pixels a prompt), so the prompts show
  with custom textures off; the same sheet at 128 pixels a prompt is the custom texture for it.
- MM3D still has its prompts repainted: the setup clears the rim round each cell it repaints
  (`app/setup/imaging/hud.cpp clearOverhang`).
- 2026-12-31: the messages of both games take icon codes of ours, from 0x40 (0x40 what aims, 0x41 what shoots; 0163),
  so a text can show a picture the 3DS game has no code for. OoT3D: a sprite and a series of our own an icon
  (`message_prompts.cpp`). MM3D: `MessageIcon_Cell` overridden (`patch/mm3d/message_icons.cpp`), whose cells are the
  clear ones of the game's sheet, five left. For a sheet of our own there the quad's texture is the place: 0x5FDEC4
  writes the sheet's texture and size into each icon's quad (decomp `docs/message.md`).
