---
id: single-screen-menu-mockups
title: Single-screen menu mockups
status: done
created: 2026-12-03
---

# Single-screen menu mockups

User, 2026-12-03 (Fedora desktop): they like the mockups and want the same for other screens,
such as the inventory and the songs view.

User, 2026-12-03 (Fedora desktop): make several versions, one from the mockups and one swapping
between the game's own screens.

User, 2026-12-03 (Fedora desktop), on the menu mockups: approved, with one addition: every
existing button mapping must be visible wherever buttons are assigned, such as songs and the
inventory.

User, 2026-12-03 (Fedora desktop), on the mockups with every slot shown: approved.
The mockups are the approved design.

User, 2026-12-03 (Fedora desktop), while the header was built from the game's category plates:
the mockup's own graphics may be used; the game's are not required.
The mockup's own pieces (its rounded tabs, panels, slot cells and button glyphs) may be drawn as our
art (menu_art.py) instead of the game's plates.

User, 2026-12-03 (Fedora desktop), on the header built from the game's plates squeezed into the
title bar (shots menu4/menu5): this is a PC game with no 3DS limitations, and those shots were not
good enough. The single-screen menus are the
mockups as drawn, at the PC's resolution: the mockup's own art, layout and sizes, not the 3DS
screens' parts fitted into 400x240.

## Versions
Each menu gets both, picked by an option as the notebook's Pages and its single-screen design are:
- **Mockup**: designed as a single-screen game would design it (below), drawn by the game with its
  font and icons, our own layout.
- **Game screens**: the game's own top and touch screens shown one at a time at full size, a
  button swapping between them (the notebook's Pages, patch/mm3d/notebook_screen.cpp).

## Mockup design
Mockups in `mockups/` (placeholder art and note sequences; the layout is the design):
`items.png`, `masks.png`, `songs.png`, and the notebook's `notebook-events.png`,
`notebook-schedule.png` (docs/plans/mm3d-notebook-quest-ui.md).

- One tabbed pause menu: a header with the tabs Items, Masks, Songs, Map, Notebook (L and R),
  the day and the clock; a footer of button prompts.
- Items: the 24 slots as a 6x4 grid at the left with their counts; the right half the selected
  item's icon, name, ammo and description.
- Masks: the same grid of 24 masks, the transformation masks in the top row; the right half the
  mask's description.
- Songs: the twelve songs as a list with their notes as button icons, unlearned ones "???"; the
  right half the song on a staff, where it was learned and what it does.
- Every screen that assigns shows all eleven slots with what each holds (the user's request
  above): Y, B, RB and the D-pad's four, then LB with A, B, X, Y (docs/plans/pc-controls-hud.md),
  each its button's glyph under its item; the slots holding the cursor's item outlined. Pressing a
  slot's button (or key 1 to 8) assigns the cursor's item to it, as the item screen does today.
- Footer prompts: a slot Assign, A Play (Songs), B Close.

## State
- 2026-12-03: mockups approved; neither version built.
- 2026-12-03: step 2's pictures and text found (decomp docs/ui.md "Making layouts"): the patch
  makes the game's own layouts by name (`ItemIconButton`, `ItemIcon`, `QuestPlate`) and draws
  them anywhere; an item icon by its frame, a text by a message into a made layout's text pane.
  Item and mask names with descriptions are messages 0x1700 + item, song names 0x4E39 to 0x4E46
  (decomp docs/message.md). Button glyphs in a label still need messages of our own.

- 2026-12-03: the option is one for every menu, Pause menus: Game screens (the notebook's Pages,
  the default) or Single screen (the notebook as the Notebook tab, which replaced Journal). Step 1 begun: with Single screen,
  the Items and Masks screens' title bar shows the header's five tabs (`patch/mm3d/pause_menu.cpp`)
  in place of its title, beside the game's day and clock: the game's `QuestCategoryPlate` made
  once for each tab with our own messages (`menu_text.toml`, numbered from 0x7000 into every
  language's message file at install), the selected tab filled and the others framed (run menu5).
  R on Items opens Masks and the header lights Masks (pic6).
- 2026-12-03, the mockup's art: a picture element's texture and coordinates can be rewritten
  (decomp docs/ui.md "Elements"), but the category plate's material tints what it samples, so our
  colours would not survive it. Next: a layout whose picture draws its sheet's own colours (an
  item icon's, a button's), pointed at our art in an empty cell of a common sheet
  (`menu_popup_parts00`, already in the HUD table); then L and R across all five tabs, the footer,
  the slot panel and the notebook's header.
- 2026-12-04: the Items and Masks tabs drawn as the mockup with Single screen (runs atlas43,
  atlas44 for Game screens): our art in one atlas (`tools/z3dmods/menu_atlas.py`: the chrome, tabs,
  cells, cursor, rule, slot bar and ring, the footer's pills and the clock's digits, at the pack's
  scale) drawn on `ItemIcon` pictures (`menu_canvas.cpp`); the grid of six by four with the game's
  icons and counts, the cursor's item large with its name and description (each item's message split
  in two at install, `[[split]]` in `menu_text.toml`), the eleven slots under it with the chosen
  item's slots ringed, the day and clock, the hint and the footer's prompts (`item_menu.cpp`,
  `pause_menu.cpp`). The app's slot rings draw only with Game screens (hud.toml's `option`). Texts
  take a colour index of their own per ink (decomp docs/ui.md "Elements": the renderer keeps one
  colour an index); descriptions are `Telop` texts, 128 glyphs. Next: the button column's cursor,
  the quiver's line, L and R across all five tabs, Songs, the Notebook and Map tabs, the mouse.
- 2026-12-04: L and R step Items, Masks, Map and the Notebook (run tabs6), taken before the
  screen's update (decomp docs/ui.md "The screen step"), so the item screens' own swap never runs;
  no wrap, the Notebook skipped until owned, and the Notebook keeps L and R for its own views.
  Songs can't be drawn over the Ocarina screen: it returns to the screen it came from unless Link
  is playing (0x5A7B90), so the Songs tab will be drawn over the Gear screen, which stays up when
  asked for and is not one of the five tabs, its input taken by the tab. The Map tab still shows
  the game's map.
- 2026-12-04: the Songs tab drawn as the mockup over the Gear screen (`song_menu.cpp`, runs songs1,
  songs2): twelve rows (the Lullaby's intro and the scarecrow's song left out), each its dot, name
  and notes as the pad's buttons (LT, RT, Y, X, A: the buttons the ocarina takes on the PC, where
  the mockup drew the N64's arrows), "???" for one not learned; the cursor's song with where it
  was learned, its notes on the staff by pitch and what it does, and the slots, a song's slot
  showing the ocarina and ringed. Up and down move the cursor, a slot's button assigns the song,
  L and R change tab. Notes are generated at install from the game's song table, names are the
  game's without the list's colours, descriptions the second page of the game's "You learned"
  messages where it has one, ours otherwise (`menu_text.toml`). Play (A) closes the tab once A is
  let go and asks for the song as a song's slot does; seen playing the Song of Healing on the Ally
  (`song3`). The last row is the Song List a slot can hold (docs/plans/song-list-button.md).
- 2026-12-04: the slot glyphs hang below their cells as drawn first; the slot bar piece reaches
  the glyph's foot, so the second row's are whole, and the ring around a slot holding the cursor's
  thing follows the cell and the glyph's bottom, one ring per glyph shape (user, Fedora desktop:
  the selection border cut the prompt and the glyphs below were cropped; the glyphs sticking out
  looked better, with the border following the glyphs' bottom side). Seen at 4x on the Ally (`cells3`).
- 2026-12-05: the Map tab (no mockup) keeps the game's map whole under the frame's header: the
  tabs with Map lit, the day and the clock, queued after the map's touch page so its corner and
  side zones stay under it (`map_screen.cpp`, `drawMenuHeader`); the dungeon items' box
  (`item_set_base_g`) moved down under the top map's title scroll. The game's own Return, place
  name and A and X prompts stay at the bottom. Seen on the Ally (`map14`, `map15`).
- 2026-12-05: the mouse on every tab (`menu_pointer.cpp`, `pause_menu.cpp`): the stylus, spread
  over the top screen, is the tabs' own while one is up and never reaches the game's hidden pages;
  a click on a header tab opens it, one on a footer prompt presses its button (Slot's has none),
  and the Notebook takes clicks on its rows and on a person's bars. The Map tab leaves the game its
  map below the header. Seen (`nbc1`, 3x): a row picked, Set alarm clicked (the alarm set), Schedule
  clicked, Postman's Day 2 bar picked, the Items tab opened. A click on an Items or Masks cell puts
  the game's cursor there (`ItemScreen` cursorColumn and cursorRow), one on a song's row the Songs
  cursor; seen (`nbc2`). A click on a slot presses that slot's button, so it takes the cursor's
  item, mask or song as the button does (`clickedMenuSlots`, read by `slot_items.cpp`); seen
  (`nbc3`: the Hero's Bow onto the D-pad's up).
- 2026-12-05: the Items tab's ammo line under the name, as the mockup's "Quiver: 30 / 30": the
  bow and arrows count against the quiver, bombs and bombchus the bomb bag, sticks and nuts
  "Carried:" against theirs, beans their count alone; the capacity is the game's table at the
  save's level (decomp docs/hud.md "Ammo and its capacity"), the numbers in the clock's digits after
  the label's laid-out width (decomp docs/ui.md, a text quad's pen); seen (`nbc5`: 20 / 30 arrows,
  10 / 20 bombs).
- 2026-12-05: the Items tab's cursor stays on the grid: the game's Left and Right step through its
  item buttons' column one past the fifth (decomp docs/ui.md, `ItemScreen_Update`), where the tab
  drew no cursor and no item (run bcol1); with single-screen menus they wrap within the grid
  (`stepItemColumn`, hooks.s), seen (bcol3: Right on the bomb goes to the bow, Left back).
- 2026-12-05: the Masks tab as its mockup: its sixth column was out of the pad's reach (run base2:
  Right on the Mask of Truth went back to the Deku Mask), since `stepItemColumn` capped both tabs
  at the Items grid's last column; it now takes the screen's own `buttonColumn` less one, 4 on
  Items and 5 on Masks. A transformation mask (Deku to Fierce Deity, decomp `ITEM_MASK_DEKU` to
  `ITEM_MASK_FIERCE_DEITY`) shows "Transformation" under its name, and the grid has the mockup's
  "TRANSFORMATION MASKS: TOP ROW" under it. Seen (mk1, 3x): Right five times from the Deku Mask
  reaches Kafei's Mask, once more wraps to the Deku Mask, Left back to Kafei's; Fierce Deity's
  Mask with "Transformation". The same run walks every tab against its mockup: Items (Hero's Bow,
  Quiver 20 / 30), Songs (Song of Storms on the staff), the Map under the header (R from it opens
  the Notebook), the Notebook's Events and Schedule. Nothing differs from the mockups but the
  Notebook's view switch: Y in the footer, where the mockup drew Events and Schedule as tabs in
  its own header, which the five tabs' header replaced.
- 2026-12-22 (plans/0094): what MM3D's tabs could not do that the game's screens could, added:
  - A Gear tab between Masks and Songs (`gear_menu.cpp`): the game's Gear cells in four named rows
    (equipment; instruments and the pieces of heart; remains; keepsakes) with their names and
    descriptions, and the Pictograph Box's picture on A.
  - The choices a talk asks for (an item, a mask, the pictograph) and the Song of Double Time's
    hour, which the game shows on the touch screen (`choice_menu.cpp`).
  - A keyboard: the slots are its eight on 1 to 8, Q and E the tabs, the prompts its keys.
  - One rule for B, as in OoT3D (issue 0061): the pad's B was a slot's button on Items, Masks and
    Songs, so nothing the footer named closed them. A takes the cursor's entry, a slot's button
    assigns it, B closes on every tab, X plays a song.
  - Choosing where to soar is no tab: the header names the song in the tabs' place and they do not
    step, and the box of instructions, which hid the map and the question, is left out
    (`map_screen.cpp` `soaring`).
  - The Map tab has our footer too: the game's place name at its left, X zooming in or out and B, in
    place of the game's Return, A and X corner pieces. The magnifier, the arrows and A, which only
    enlarge the touch screen's local map, are left out. A dungeon's floor map stands large by the
    slider.
  - The pictograph is shown between our header and footer.

## Work
1. One pause-menu owner in the patch: the header (tabs, day, clock), the footer's prompts and the
   slot panel, shared by every tab, drawn by the game (its font, its item icons).
2. RE (decomp first): placing a new text and a new picture (an item icon, a face, a button glyph)
   anywhere on the screen; the item, mask and song names and descriptions as messages.
3. The notebook's tabs (docs/plans/mm3d-notebook-quest-ui.md), then Items, Masks, Songs.
4. Each tab's game-screens version beside it, the option picking one.
