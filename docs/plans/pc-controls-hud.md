---
id: 0028
title: PC controls and our own HUD (OoT3D and MM3D)
status: in-progress
created: 2026-11-14
updated: 2026-12-05
---

# PC controls and our own HUD (OoT3D and MM3D)

User (2026-11-14): the chord plus ABXY gives more item slots; no existing binding has to be kept.
They also asked for a custom HUD with Xbox glyphs, a keyboard HUD hotswapped in (keys 1 to 8 for
items), and mouse aim.

## Layout (decided 2026-11-14)
The user: do what a PC game with Xbox controller support would do, and just make something.
Fable's design (modern verbs on fixed buttons, D-pad slots) plus the user's LB chord,
whose objection (a hidden layer) our HUD answers by drawing the chord page while LB is held.
Same layout in both games. Built: `app/src/pad_input.cpp` holds every table, and `z3d --keys`
prints the keyboard's and the mouse's.

| Pad | Job |
|---|---|
| Left stick | Move |
| Right stick | Free camera; aim in first person and aimed items (the mouse too); while Z-targeting, a flick left or right switches target (OoT3D) |
| R3 | First person; again to leave |
| L3 | Nothing |
| A | Context action (talk, open, climb, roll, put away) |
| X | Sword (hold for spin); MM form action |
| Y, B, RB | Item slots 1 to 3 (RB keeps the right thumb on aim) |
| RT | Shield; while an item is aimed, presses the slot that took it out, which fires it |
| LT | Hold to Z-target; tap to recenter |
| D-pad | Item slots 4 to 7 (Up, Right, Down, Left); a new file has the ocarina on Down |
| LB held | Chord: A, B, X, Y are item slots 8 to 11; the HUD shows them while held |
| Menu | Item screen; a slot's input there assigns the cursor's item to it, Menu again leaves |
| LB and Menu | Pause (MM3D: the Gear screen, where its options are) |
| View | The app's options over the held game; B or View again goes back |
| LB and View | Map (outside play Select); MM3D: again on the Map Screen opens the Bombers' Notebook |

| Keyboard and mouse | Job |
|---|---|
| WASD | Move |
| Mouse | Camera and aim |
| E or Space | Context action |
| Left mouse | Sword; while an item is aimed, fires it as RT does |
| Right mouse | Shield; with a weapon that aims in hand, aims it (held until let go, clicked until the next click); in a first-person view, leaves it |
| C | Shield always |
| Q or middle mouse | Target / recenter |
| F | First person |
| 1 to 8 | Item slots 1 to 8; 9 to 11, behind LB, are the pad's alone |
| R | Ocarina |
| Tab | Item screen; M map; Enter pause (outside play Enter is Start) |
| Esc | Leaves an aim or first person, the weapon still in hand; elsewhere the app's options over the held game, and Esc again goes back |

User (2026-11-24): Escape opening save and Tab opening the inventory is wrong, since in the game
those are one screen; separate the game's own inventory and save from the port's settings instead.
And no fake overlays either: everything RE based. To build:

- Built: Esc and the pad's View hold the game and open its options (`OptionsMenu`, the picker
  tile's X screen) over it; Esc, View or B go back and the same game plays on, a layout or
  resolution change remaking its screens around it (`inputtest settings`). The game's own Start
  moved to Enter (Pause in play, Start outside it); the pad's map and Select moved to LB with View.
- OoT3D's item screen and song list: the game draws the slots, not the app (no panels drawn over
  the game: the game is modded to add them). The patch builds layouts of the item screen's
  own kind: its column of stone at the top screen's right edge and, for each slot, the play HUD's
  ring (our circles matching the in-game HUD) with the slot's item and count, and its label.
  The ring and the labels are cells of the message text's prompt sheet that the texture pack draws:
  the pad's glyph or, while the keyboard is in use, the slot's key. The pad's slots keep inside the
  column (they sat too close to the border).
  The item screen's own four buttons, their items, counts and letters go off the screen and the
  cursor stays on the grid. On the song list the same column is drawn after The One Screen's top
  screen copy of it. Places come from hud.toml's `[[slot]]`s (`patch/oot3d/slot_column.cpp`,
  `tools/z3dmods/slot_places.py`; decomp `docs/pause.md`, `docs/ocarina.md`). The pad's three
  groups and the keyboard's column spread down the column's height (it was left empty), and the
  song list centres in the space left of the column (hooks.s `base_song_list_width`). The item
  screen is our inventory (a custom inventory UI that keeps the game's style, above all the
  game's own Back button): a slate panel with a rounded cell under each item,
  our pieces in the screen's own sheet, with the game's BACK, tabs, cursor and items on top
  (`patch/oot3d/inventory_screen.cpp`, `tools/z3dmods/menu_art.py`). The book shows behind it. The tabs were turned a quarter down the left edge for a while; the user, 2026-12-15, wanted them back: they run along the bottom as the game lays them, open sides on the screen's edge, moved 24 pixels right of BACK, on the gear and map screens the same (`patch/oot3d/pause_screens.cpp` overrides each screen's builder, runs the game's and then places its quads, `pause_quads.cpp`), BACK stays
  in the bottom left corner and the grid is the game's own size and place again, 42 pixel items 48 apart, its last row above the Items tab and centred left of the slot column (`item_grid.cpp` overrides the four functions that
  know the grid's place, `ItemMenu_NodePosition`, `ItemMenu_PlaceCursor`, `ItemMenu_UpdateCursor`
  and `ItemMenu_UpdateTouch`; decomp `docs/pause.md`). `Touch_InRect`
  is overridden (`pause_screens.cpp`) so a pause screen's BACK and tabs answer where they are drawn, and the app
  turns a press beside the touch screen into a touch on its edge column (`GameWindow::pressBeside`).
  The game's panel, which ended flat above BACK and the tabs (the items' border stopped short), and
  its tabs' bar are off the screen. `inputtest pause-wide` clicks a cell, BACK, the Map tab and the map's Gear tab.
- Nothing composited that the game does not draw: the item screen's column of number-key slots
  and the menus' whole touch screen (the stopgap below) give way to the game's own screens,
  extended through its code (decomp-named state), never a picture laid over them.
- OoT3D's pause screens (items, gear, map, the save prompt) span the top screen: the book behind
  them across its width, BACK in its corner, their panels in the middle
  (`patch/oot3d/top_touch_screen.cpp`, the decomp's `docs/pause.md`, `inputtest pause-wide`).
- MM3D's title and file select are the game's touch menus drawn on the top screen, as OoT3D's
  file select: PRESS START under the logo, file select's list at full size in the middle over the
  top screen's background (its title bar not drawn), clipped at the touch screen's right edge,
  Return in the screen's bottom left corner, its prompts centred over a dim across the screen.
  The Start page is a screen of its own: the file's details plate (songs, masks, hearts, day and
  time, place) over most of it and Return, Start, Copy, Erase and Options in a row along the
  bottom, laid out once after the game builds file select and slid in as the files slide off the
  screen's left edge. The game hit-tests touches where it draws and the patch spreads the stylus
  over the top screen's 400 columns, so a click anywhere is a touch at that pixel
  (`patch/mm3d/top_touch_screen.cpp`, `file_start_page.cpp`, the decomp's `docs/ui.md`,
  `inputtest files-mm3d`). Options on the Start page opens the app's options, whose categories
  hold the game's own options beside ours (docs/app.md "Options"), in place of the game's Options
  screen with its 3DS-only ones.

Menu is the item screen and not Pause as first decided: the game's Start in play is only OoT3D's
"Save your progress?" and does nothing visible in MM3D (`ctl-pad1`), while the item screen is
where slots are set. Outside play (menus, the ocarina, a text box) every host button is the 3DS
button of its name, the triggers L and R, the bumpers ZL and ZR.

Songs on slots (the user: songs can go on item slots). Built, both games.
- A learned song is assigned like an item: with the ocarina out, RB opens the song list, and a
  slot's input there takes the song on show.
- Pressing the slot plays the song through the game's own path: the ocarina comes out and the
  notes are played as the game plays them, so the game's own effects and prompts happen. MM3D's
  Song of Time ends in the game's own "Do you want to save?" (`ctl-pad2`, the same by hand in
  `ctl-mm9`); the game asks nothing before the return, and nothing is skipped.
- So MM3D's Song of Time is the one slot that must be held: half a second (`kHoldUpdates` in
  `patch/mm3d/slot_items.cpp`), the slot's ring filling in gold on the HUD meanwhile; a tap or a
  shorter hold does nothing (`ctl-hold3`). Every other song plays on the press.
- The HUD shows a note on the slot.

Not done on purpose: no item on a trigger or on R3, no radial wheel, nothing equips boots or
masks by context.

## Our own HUD
- One HUD per game drawn from the game's own state and art, with port-assets' Xbox glyphs on every
  button: the item slots, the chord's four while the chord is held, hearts, magic, rupees, the
  minimap; MM3D's clock stays the game's own. It replaces pasting the touch screen into the
  play view; full-screen menus may still show the touch screen.
- Each element sits where a console HUD puts it and occludes as little of the 3D view as possible.
- Simple shapes are vector, drawn at the output resolution (the user: icons stay from the texture
  pack; only very simple shapes such as circles are SVGs): button
  rings, panels, the D-pad's cross, glyphs, key caps and the magic bar are port-assets SVGs
  rasterized at the window's size, never a bitmap scaled up. Every icon is the texture pack's
  copy of the game's art (the game's own without a pack): items, hearts, the rupee, the key,
  the carrots, the view icons and the A button's words.

### Rule (user, 2026-11-14)
On the crop layout (`mm-ov2`, tabs and item buttons circled): no; do it properly, RE based,
instead of copying patches of the bottom screen.
- No piece of the touch screen's framebuffer is drawn in the play view. The `play` layout's
  pieces in `patch/mm3d/overlay.toml`, and the mouse mapping for them, are deleted when the HUD
  below replaces them; there is no second implementation.
- The HUD is built from reverse-engineered state only: the item on each button and its icon, ammo,
  a button's enabled or dimmed state, hearts and their fill, magic, rupees and the wallet,
  the A button's action label, the minimap if shown. Each field and function is
  named in the game's decomp first (`decomp/mm3d` `docs/hud.md`, then `decomp/oot3d`), and the app
  reads the generated addresses through the core's guest memory.
- The game's own HUD pieces we replace are switched off at their owner by the patch, not masked.
- Positions are ours, a console layout; nothing has to sit where the 3DS put it.
- Stopgap: a menu (Items, Masks, Gear, the map, the notebook) still shows the game's touch screen
  whole. The proper fix is those menus drawn by us or moved by a patch; the risk is only looks.

### The buttons on the HUD
- Top right, the same in both games: the pad's diamond (A with the action's word, X the sword, Y
  and B their slots) and RB's slot beside it; one big D-pad under the hearts and
  magic, each arm holding its slot's item (asked for 2026-12-22; before it, four rings around a
  small cross). The pad is small and its icons larger
  than its arms (asked for the same day). The item screens' slot column shows the same D-pad. Seen in play and
  on the item screens of both games on the Ally, 2026-12-22 (`slots`, `slots-mm3d`). While LB is
  held the diamond shows slots 8 to 11. A slot with a song shows a note.
- The keyboard has its own layout in the same corner (the keyboard needs its own HUD): a bar
  of slots 1 to 8 under their number caps, then the sword on the left mouse button and the action
  on E with its word. On the item screen the number keys' slots stand in a column on the game's
  stone. The keyboard has no chord (the keyboard needs no chord): Shift+1 to 3 are gone.
  An element's `device` (`pad` or `keyboard`, both without it) says which layout it belongs to.
- Options: "HUD size" (0.5x to 1.5x, each element grown about the top screen's corner nearest its
  middle) and "HUD opacity" (25% to 100%), the app's own rows for a set with a HUD (options
  for the HUD's size and opacity were asked for).
- The user: always show only A, B, X and Y, and their alternates while the chord is held; then the
  layout above added RB and the D-pad.
- Counts sit on a dark plate that hangs below the ring, off the icon (the numbers covered too
  much of the icons; a bare count on the rim read "30" as "3.0").
- The rupee, the key and the hearts are the game's own art, the texture pack's copy (the 4K pack's,
  as the user asked); frames, the meter and glyphs stay vector.

### Our own item slots (user, 2026-11-14)
We need not stick to what the 3D games do: we move away from the I and II buttons and choose the
inputs ourselves. Also, no item on the right stick's click.

- Eleven slots, ours, the same in both games. The game's own item buttons are lanes the patch
  uses and the player never sees or binds.
- App to patch: one block of the patch (`tools/z3dmods/slot_link.py`, `"link"` in
  `z3d-options.json`; `app/src/slot_link`). The app writes the slots held this frame; the patch
  writes the pad table the game wants (by name, play, or a screen that assigns), and each slot's
  item, song and lane for the HUD.
- Patch (`patch/<game>/slot_items.cpp`, `patch/common/slots.hpp`): a held slot's item goes onto a
  free lane and that lane's button is pressed in the same update; the lane is given back when
  another slot needs it. OoT3D: an item in hand that loses its lane is put away by the game,
  which drops presses until Link's hands are empty, so the new slot's press waits for that
  (decomp/oot3d `docs/item_buttons.md`, "The item in hand").
- Store: a slot's inventory slot or song in the save's spare bytes (OoT3D
  `SaveContext.unused_6C`, MM3D the spare rows of the equipment's button slots). The lanes hold
  the game's own layout while an item screen is up and before a save, so the file loads the same
  without the patch.
- Assigning: in the item screen (MM3D: Items and Masks) a slot's input takes the cursor's item;
  in the ocarina's song list it takes the song on show. The left stick moves both cursors.

### Design (one owner for both games)
- f93caea drew the touch screen's play elements as cropped pieces; the user rejected it (rule
  above). Its table of layouts stays for the menus; its `play` pieces go.
- `app/src/hud` is the one HUD owner. It knows element kinds, not games: a button (ring, glyph,
  item icon, count), hearts, a magic bar, a rupee counter, a minimap frame. A game is
  data: `patch/<game>/hud.toml` places elements on the top screen's 400x240 and names what each
  reads; the install resolves those names to guest addresses from the decomp and writes them
  into `z3d-options.json` as `"hud"`, the way `"screens"` is written.
- Art: port-assets SVGs (`gamepad-xbox360`, `keyboard`; hearts, frames and what else
  is missing are added there), installed beside the app with its fonts and rasterized at the
  window's size into one atlas (SDL3_image). The atlas is redrawn on a resize and on a device
  change; a frame only moves quads.
- The core draws it: one more `renderer_vulkan` commit next to `custom_bottom_pieces`, an RGBA
  atlas the frontend hands over and a list of quads (atlas rectangle, window rectangle, opacity)
  drawn after the screens. Tool screenshots go through the same pass, so a HUD frame is a proof.
- Item icons stay raster: the install copies each item's icon (the pack's copy where it has one)
  into the app's data by item ID; the HUD draws the icon of the item the game has on a button.
- Buttons: the HUD draws each slot from `SlotLink` and asks `PadInput::slotPrompt` and
  `verbPrompt` what presses it; `app/src/prompt_art` maps a prompt to its glyph or cap, for the
  HUD and the menus' hints alike.
- Last device: `PadInput` records whether the last press came from a pad or the keyboard; the HUD
  reads it every frame and draws that device's layout.
- The game's own HUD has to go where ours replaces it (MM3D's A button on the top
  screen, all of OoT3D's with The One Screen): a patch switch per element, found per game.

### Open
- Which guest state each element reads (button items, counts, the minimap's ownership) and the
  item icons' files: per game, into the decomps first.
- The A button's words are cut from each language's sheet (`[words]` in `hud.toml`) and shown
  in the console's system language (docs/app.md "HUD"); French has no pack copy in either
  game, so its words are the game's pixels enlarged.
- The item screens are the game's art: their BACK and Return tabs carry a circled B, which in
  an item screen is slot 2's button; Menu leaves them.

### The game's own prompts
- A text box's button prompts are cells of the game's prompt sheet, redrawn with pad glyphs
  (`sets/hud/*.json`, plans/xbox-glyphs.md). The four item-button cells (X, Y, I, II) name where
  our slots start: Y, B, RB and the D-pad. OoT3D, the Know-It-All Brothers (`ctl-text5`): "The
  RB, Y, B, and D-pad icons on the lower screen are your item slots", "Assign items you use often
  to Y or B". MM3D's item messages name the X and Y item buttons with the plain X and Y cells
  and only I and II with their own: the Hero's Bow message (`ctl-text7`, a poster in South Clock
  Town given its text) reads "Set it to X, Y, RB or D-pad on the Select Item Screen". Y, RB and
  the D-pad are slots; X is the sword.
- What a cell cannot say is said in the message data: the install rewords the prompts
  (`sets/text/`, "The games' text" below), so the sword's prompt is X and the item messages
  name the slots.
- The prompts follow the last device: the install draws the text's prompt sheet a second time
  with the app's key caps (each cell's `key` in `sets/hud/`) into the pack's `variants/keyboard/`,
  and `Hud` selects that variant in the core while the keyboard was last used.
- MM3D's touch-screen HUD sheet still labels I, II, View, Gear and Map with Project
  Restoration's shortcuts; that sheet is not drawn in play any more.

## Outline fonts
The user asked for SVG fonts too (an outline font, crisp at any resolution). Every piece of text the HUD
draws, and the game's own text (dialog, menus, item names), renders from an outline font
(TTF/OTF, SDF or MSDF) at the output resolution instead of the game's bitmap font scaled up. The
font is permissively licensed and close to the game's look; first check whether the game's text
sheets can be regenerated at the pack's scale from the outline font (texture replacement), and
draw in the app only what that cannot reach.

### The games' text (built 2026-11-14)
The path is texture replacement, in both games, with nothing drawn by the app:
- MM3D hands each sheet of `message/ltn16.gzf` to the GPU whole, a 256x256 A4 texture named by
  the hash of its bytes (decomp/mm3d `docs/formats/gzf.md`). The install writes the font file
  with its glyphs drawn from the outline font and the pack's image of each sheet at 8x.
- OoT3D copies a glyph's cell into a texture as text first uses it, so every message makes
  another texture and none can be keyed. Its text renderer has a second mode no caller uses,
  one texture of the font's characters by code, filled once; our patch turns it on for every
  renderer and gives the characters past 255 (the dash, the quotes, Œ) the control codes'
  cells (`patch/oot3d/font_atlas.cpp`, decomp/oot3d `docs/message.md`, "Drawing glyphs"). The
  texture is then a function of the font file, and the install writes both as for MM3D.
- Why not text drawn by the app: the game keeps its own layout, clipping, colours, fades and
  order under its menus for free, in every screen that prints text, and no patch has to
  publish any of it. What it costs: glyphs sit on the game's whole pixels (each glyph is
  stretched to a whole advance, under 6%, so lines keep an even rhythm), the images are 8x, so
  past 8x they are scaled up, and below 4x the core samples them without mipmaps: at 1x the
  letters are legible but rough. Without the pack's folder the game prints the same font from
  its file at 1x.
- `tools/z3dmods/text.py` owns it; a game's table is `sets/text/<game>.json` and the fonts are
  in `sets/fonts/` (docs/mods.md has the licences and the choice). The outline font is fitted
  to the game's own font: capitals as tall and on the same row, tracked until a few lines of
  prose are as long (OoT3D: Arimo at 13.08 px an em; MM3D: Jost at 14.29).
- Prompt words: a table of `edits` a language, regular expressions over a message's markup;
  English below, French and Spanish further down. OoT3D, 71 messages: the sword's B is X except in the ocarina's messages; the item
  buttons are in the slots' order (Y, B, RB, D-pad); "Tap the Items icon on the lower screen"
  is "Press Menu" (the START icon, drawn as Menu); the Know-It-All Brother's item lesson
  (0x1036) is written again for slots and names the LB chord. MM3D, 88 messages: the sword's
  and the forms' B is X except where the pad is by name (the ocarina, a cancel, a minigame's
  Quit); "Set it to X, Y, I or II on the Select Item Screen" is "Set it to Y, B, RB or D-pad on
  the Items screen".
- The touch icons name the input that does it in our layout, seen in the game first:
  - OoT3D: Gear is Menu, then RT (the item screen's R); the map is View (Select) in the
    overworld, and in a dungeon Menu, then LT, with the Circle Pad for the floor; the
    ocarina's icon is D-pad Down (a new file's ocarina slot); Navi and View are R3. The sheet's
    Ocarina, Navi, View and Map cells are drawn as those (`sets/hud/oot3d-usa.json`).
    0x1039: the minimap is at the bottom right and the D-pad box is gone (The One Screen
    strips the D-pad in play). Saving is "hold LB and press Menu". The Know-It-All Brother's
    menu answers "Your item slots", "The Action Icon", "The top-right icon".
  - MM3D: the Map Screen is View (icon 9, drawn as View); Masks is Menu, then RT; Gear is LB
    and Menu, Pause (icon 0x0E, Enter on the keyboard); the map zooms and pans by mouse, at the
    right of the split layout; the ocarina and the Pictograph Box are used from a slot; the notebook's screens are "left" and "right".
- Seen, every reworded message drawn through a sign or statue given its number (decomp
  `docs/message.md`): OoT3D `txt-oot-w1`, `txt-oot-w2`; MM3D `txt-mm-p7`, `txt-mm-w2`,
  `txt-mm-w3`, `txt-mm-w5`. Earlier: the Know-It-All Brother at 1x and 4x (`txt-oot-r1`,
  `txt-oot-r4`) and the Hero's Bow message (`txt-mm-r1`, `txt-mm-r4`), in Arimo and Jost.
- Left as they are, after a sweep of every English message for touch, tap, lower and upper
  screen, stylus and Touch Screen: physical touches (enemies, Cuccos, the Triforce, "touched
  the bottom"), "rapidly tap A", "tap X", OoT3D's 0x0966 motion-control option text, MM3D's
  "Tap to enter a name" (0x575B, the file select's name entry, not seen).
- MM3D's "Press START" for the Bombers' Notebook (0x0050, 0x0737, 0x1796, 0x033F) is "Press
  View twice": View opens the Map Screen and View there, with the notebook owned, changes to
  the notebook (`patch/mm3d/notebook.cpp`, the screen Start opens from play; decomp
  `docs/ui.md`). Seen with the pad's View and the keyboard's M, B back to play each time
  (`gap-nbin1`).
- The chord is a prompt cell, drawn as LB: OoT3D's unused +Control Pad
  cell 0x02 (0x1036; the pad's alone); OoT3D's song list
  is cell 0x03, drawn as RB or the key R (0x10C7). Seen through a sign and a statue
  (`gap-txt1`, `gap-txt2`).
- Layout gaps the text exposed, closed: the keyboard's R is ZR by name (the song list, with the
  ocarina out), and the right and middle mouse buttons are R and L by name and on a screen that
  assigns slots (OoT3D's Gear page); seen in `gap-gaps1` (right button to Gear, middle back to
  Items, R to the song list). OoT3D's View in a dungeon opens the dungeon map on the harness
  (3DS Select, `gap-map2` to `gap-map4`) and in the window (the pad's View and M in the Deku
  Tree, `gap-gaps1`); not reproduced.
- MM3D's map zoom is the game's own X by name (the pad's X, the keyboard's 4), at the loupe the
  left stick (WASD) moves, once the region's map is owned (decomp `docs/ui.md`, "Map screen");
  the map screen's X and A prompts are keyed, so the keyboard shows 4 and E. Seen in the window
  with the pad and the keys (`map-zoom-mm3d`: Town and Field zoomed in, out again). The earlier
  "mouse only" came from files without the region's map, where the game shows no loupe.
- The chord's four slots are one cell, OoT3D's unused 0x05: the face buttons where they sit on
  the pad. The keyboard has no chord, so that cell and the chord's (0x1036) are `pad_only`: its
  sheet keeps the pad's glyphs there. The Backspace cap is its keyboard legend, a tag; four
  one-letter keys are two rows. Seen at 1x and 4x (`gap-cap1`, `gap-cap1b`, `gap-cap4`): the
  tag reads at 1x, a cell of four keys reads at 4x only.
- Saving names Pause in one cell, OoT3D's unused 0x0E: LB held over Menu on the pad, Enter on the
  keyboard (0x103B, 0x010F; `gap-pause4`), where "hold the chord and press Menu" read Shift
  and Tab on the keyboard, which do not pause. MM3D's Gear (0x0270) is Pause in the +Control
  Pad Left's cell, icon 0x0E, which no message in any language uses; seen with the pad and the
  keyboard (`txt-mm-pause1`: LB over Menu, then Enter).
- Prompts by device, seen with the same box swapped live by `device:` (`txt-oot-k3`: 0x00A4
  shows Menu, RT, A, then Tab, the right mouse button, E, then the pad's again; 0x1036 and
  0x0066 with caps; `txt-mm-k2`: 0x0078's Menu, LT, Y, B, RB, D-pad become Tab, Q, 1, 2, 3,
  4567, and back; 0x026B and 0x003E with caps). A cell names one meaning: OoT3D's plain B is
  Backspace (its slot B has its own cell), MM3D's B is slot 2, so MM3D's few "B to cancel"
  prompts show 2. A cell of four keys (WASD, 4567) is lettered in two rows, readable at 4x
  but not at 1x.
- Not done: the fonts' characters the outline font lacks
  keep the game's bitmap, enlarged (MM3D's Greek and Cyrillic sheets, the US text uses none).
  sys8.qbf is not redrawn.
- French and Spanish are reworded by tables of their own (`sets/text/<game>.fr.json`, `.es.json`;
  OoT3D's `us.qm` holds all three, languages 4 and 6; MM3D's are `message/us/usf.gmsg` and
  `uss.gmsg`): the same messages as the English table, each edit written against that
  language's words (FR: "touchez", "écran tactile", appuyez sur, écran des objets, écran de
  quête, emplacement; ES: "toca", "pantalla táctil", oprime, pantalla de objetos, casilla).
  Spanish "tocar" is also playing an instrument, so no Spanish edit is a blind match: each
  names its message. The sword's rule carries over by icon (MM3D's French and Spanish
  instrument texts 1700, 1790 to 1792 also name B to quit, by name, so they are excepted), the
  slots' order by "ou"/"et" and "o"/"y". Every edit matches (text.py refuses one that does
  not), no line is wider than the language's own widest and no box taller. Seen with the
  harness's system language (`run --language fr|es`, tools/z3dmods/system_config.py):
  OoT3D 0x103B (Pause) and 0x1036 through a sign (`txt-oot-fr`, `txt-oot-es`), MM3D 0x0270
  (Pause) and 0x0078 (Masks) through the owl statue (`txt-mm-fr`, `txt-mm-es`,
  `txt-mm-es2`), with the pad and the keyboard. The A button's word on our HUD is the
  language's own ("Voir", "Mirar"; `pol-word-*`).
- The MM3D pack has no French copies of the prompt textures; the French ones are drawn on the
  English copies where their pixels agree, every prompt cell, and from the French pixels
  enlarged where they differ, their words (`stand_in` in `sets/hud/mm3d-usa-rev1.json`), so
  French prompts are pad glyphs and key caps too (`txt-mm-fr`).

## Keyboard and mouse
- The HUD follows the last input device: a pad shows Xbox glyphs, the keyboard shows key caps.
  The switch is immediate (hotswap), with no restart.
- The menus' hints (picker, options, folder browser) follow it the same way
  (`MenuCanvas::hints`).
- The tools read the keys from the app (`z3d --keys`, `tools/z3dmods/app_keys.py`), never a copy.
- Mouse aim: in first person and aimed items (slingshot, bow, hookshot, boomerang), mouse motion
  turns the aim. Both games already aim with the gyroscope, so the app feeds mouse motion to the
  3DS gyro input first; patch code only if that cannot give 1:1 aim. Outside aiming, the mouse may
  drive the free camera.
- What the games read (decomp `docs/motion.md`, both games, the same code): the first-person look
  adds the SDK gyroscope reader's direction (the rate integrated) to the look base, times 2.1 in
  yaw and 1.46 in pitch.
- Built, 2026-11-14 (`app/src/mouse_aim`, docs/app.md "Mouse aim"): the mouse is captured while
  the view is first person and follows the gyroscope, and released when it ends; a count is
  0.05 degrees of view on both axes. The app's motion device gives the core every HID sample
  itself (no frame-time scaling), the reader's dead zone, zero drift, averaging and
  accelerometer revise are off for it with the bias 0, pitch turns the 3DS around its x and yaw
  around world up, and the look's limits do not wind up. No patch code was needed.
- Built, 2026-11-14 (docs/app.md "Mouse camera"): in the rest of play the mouse turns the
  camera, 0.05 degrees a count, through a yaw and pitch delta in the link block (`look`).
  OoT3D's `free_camera.cpp` adds it to its orbit; MM3D's `mouse_camera.cpp` makes the game's
  C-stick test read as moved and turns `Camera_Follow`'s eye around its look-at point (the
  decomp's `docs/camera.md`).
- Built: "Mouse sensitivity" in each game's options (0.25x to 4x of 0.05 degrees a count, the
  aim and the camera), and the left mouse button and RT firing an aimed item through its own
  slot; the games' R never fired it (docs/app.md "Mouse aim").
- Built, 2026-12-22 (`app/src/stick_aim`, docs/app.md "Stick aim"): both sticks turn the aim with
  the mouse, through the same gyroscope samples, 120 degrees a second at a full push and slowly
  near the centre. With OoT3D's motion aiming off the right stick turns the look through the
  game's own circle pad (issue 0099).

## Status
- Slots, pad, keyboard and HUD: built in both games. Seen with a real pad's and real key events
  in a window at 1280x720 and 854x480 (`z3dmods inputtest slots`, `slots-small`, `slots-mm3d`,
  `slots-mm3d-small`; files made on the harness by the game's own save): Menu opens the item
  screen; Y, RB, D-Right and LB+A take the cursor's items and the panel shows them; each is used
  in play from its slot and the count falls; LB held shows slots 8 to 11; key 1 uses slot 1 with
  caps on the HUD; D-Down brings the ocarina, RB its song list, D-Up takes the song; from play
  D-Up plays it (OoT3D: "You played the Sun's Song"; MM3D: the Song of Time, the return to the
  first day).
- Saves: a file saved with slots set loads without the patch with the game's own buttons
  (OoT3D `ctl-save3`; MM3D `ctl-mmsave2`, `ctl-mmload`).
- Menu hints: `inputtest picker`, `options`, `options-oot3d` show pad glyphs, then caps after a
  key, and back.
- MM3D's map, ocarina and Gear verbs press Project Restoration's own shortcuts (ZR with
  Select, A and Start; `kGames` in `pad_input.cpp`), seen with real keys and a pad (`inputtest
  verbs-mm3d`).
- MM3D's Masks screen with a pad (`inputtest masks-mm3d`): a click on the Masks tab, the stick
  to the Bunny Hood, D-Left takes it; in play D-Left puts it on and takes it off; R3 enters
  first person and leaves it. `slots-mm3d` uses four slots in a row, which fills the game's
  four item buttons (I, II, X, Y), so the X and Y lanes run there.
- Mouse camera: built in both games. On the harness (`mouse:<dx>,<dy>`) 400 counts right turn
  OoT3D's free camera by 3640 binary angles for 3641 and back, 200 up by 1820
  (`mm-q-oot-mouse2`); MM3D's camera at South Clock Town's owl statue by 3626 and 3642 for 3641,
  200 up by 1789 for 1820 (`mm-q-mouse8`, at moving with the eye). In a window with real mouse
  motion: `inputtest camera`, `camera-mm3d` (each move changes the picture, and the app counts the
  travel the camera took). A Master Quest file (`inputtest camera-mq`, the
  mirrored Deku Tree): right turns the view right as in `camera`. At 2x sensitivity half the
  travel gives `camera`'s and `aim`'s frames (`camera-fast`, `aim-fast`; the log counts 800 by
  300 for `aim`'s 1600 by 600).
- An item's count is green at the game's capacity for it (`ammo_full` in `hud.toml`: its upgrade's
  capacity at the save's level, the game's fixed ones for OoT3D's bombchus and beans, MM3D's keg and beans).
  Seen: OoT3D's sticks 20 green at their 20, the slingshot's 20 white in a 30 bag (`inputtest
  slots`); its bow 30 green in a 30 quiver and 29 white, bombchus 17 white and 50 green, beans 7
  white and 15 green, the game's own rule for both (`hud-carrots`, counts and counts-full); MM3D's bombs 20 green in a 20 bag, the bow's 20 white in a 30 quiver (`slots-mm3d`), the
  keg's 1, 30 ice arrows and 20 beans green, 5 light arrows white (`hudfull1`).
- Small keys in both games: above the rupees in a dungeon, nothing before the first key (the game
  keeps -1 there, a counter's `none`). MM3D's are by dungeon, each dungeon's scenes an element;
  seen in Woodfall Temple (3) and Inverted Stone Tower (2), none in Snowhead, and OoT3D's Forest
  Temple with none, then 2 (`mmkeys6`, `ootkeys8`).
- The minimap at the top screen's bottom right in both games, each game's own: OoT3D's where The One
  Screen puts it, MM3D's moved there by the patch from the touch screen's draw queue to the top
  screen's (`patch/mm3d/minimap.cpp`), the map's drawn extent fitted to one 76x64 box in every
  scene, shown, like the game's, once the scene's map is owned
  (Tingle's). Seen in South Clock Town, Termina Field and Woodfall Temple (`mmmap7`, `mmmap3`)
  and in the window (`map-zoom-mm3d`, `play-minimap`), the Map screen's own map unchanged.
- The third wallet, written to the file (`SaveData.upgrades`' wallet bits 2, rupees 500):
  a red gem and a green 500, 499 and 200 in white, as the game's own touch screen draws them
  (`mm-wallet3`, `mm-wallet3-both`); wallet bits 3 read the same.
- MM3D's View: the touch screen's icon for the look in the same places as OoT3D's, the eye,
  and the camera in first person (`mmview`: eye, first, keys; `mmview2`), from the state
  `MainScreen_UpdateButtons` shows its cell by (decomp/mm3d `docs/hud.md`, "The view icon"). The
  game's pictograph box icon there is left out: R3 and F press ZL, which looks. After the shared
  HUD changes for OoT3D's mount and View, `inputtest slots-mm3d` and South Clock Town (`mmreg`)
  read as before.
- MM3D's clock stays the game's own, drawn with the 4K pack's art (the user pointed out the 4K pack has one); the
  decomp names its widgets (`PlayHud.gameTimerGroup`) should it ever need to go.
- OoT3D mounted: the HUD stays up on Epona (the game's visibility mode there is 12, not play's
  50), six carrots sit beside the hearts, whole for each boost left, and X shows the bow the game
  puts on its B button with the arrows left (`hud-carrots`: riding-rested, riding-boosted, riding-keys, on-foot).
  The game's own B button there is switched off at its owners (`base_b_ring`, `base_b_item` in
  `patch/oot3d/hooks.s`; decomp/oot3d `docs/hud.md`, "Mounted"): no ring, glyph, icon or count
  at the bottom right, the minimap's markers as before (`hud-mounted`: riding, riding-boosted).
  The minimap stays at its on-foot place: The One Screen's lift for that ring is switched off
  in its payload (`base_minimap`; `hud-minimap`: riding, on-foot).
- OoT3D minigames: the game's B button is gone there too and X shows the item the game lends
  with the shots left (`lent` in `hud.toml`). Seen in the Market's shooting gallery: the
  slingshot with 15, 13 after two shots, pad and keyboard (`hud-gallery`). Bowling, fishing and
  horseback archery follow the same table from the code, not run.
- A slot's item is dim when the game takes none: on one of the game's buttons by that button's
  status, on none while the game has all its item buttons disabled (`status_lanes` in
  `hud.toml`). Seen in OoT3D: dim on Epona and in Link's house, bright in Hyrule Field on foot
  (`hud-mounted`: house, riding, on-foot). In MM3D the same with its Y, X, I and II: the bow
  and the ocarina, on none of the game's buttons, dim in the Trading Post (entrance 0x6200,
  statuses 1 to 4 read 0xFF) on the pad's and the keyboard's HUD and bright in South Clock Town
  (`mmdim5`; before the table, bright in the shop: `mmdim4`).
- OoT3D's View: the touch screen's icon for the look, left of the pad's diamond with R3's glyph
  and beside the mouse's sword with F's cap, from the state the game picks its cell by: the
  camera in Link's house, the eye in Kokiri Forest, the camera in first person, Navi while she
  calls, dim on Epona (`hud-view`, `hud-minimap` riding). The pack's sheet draws the camera's
  VIEW and BACK cells alike and without their words, so first person shows the same camera.
- Mouse aim: built and measured in both games, in first person and with the bow (MM3D) and the
  Slingshot (OoT3D): a mouse delta turns the view by 0.05 degrees a count within 0.03 degrees
  (`aim-mm5`, `aim-oot3`), and in a window the F key, real mouse motion and leaving the look
  (`inputtest aim`, `aim-mm3d`). Not run: the hookshot, boomerang and OoT3D's bow.
- Stick aim: both sticks in both games, plain look and item aimed, even from present to present
  (`inputtest aim-stick`, `aim-stick-mm3d`; numbers in issue 0099).
- Outline fonts: the HUD's own lettering is port-assets' outline typeface at the window's size;
  the games' text is drawn from Arimo and Jost through the texture pack ("The games' text").
