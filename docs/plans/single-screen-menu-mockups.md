# Single-screen menu mockups

User, 2026-12-03 (Fedora desktop): the mockups are good enough that other screens
such as inventory and songs should get them too.

User, 2026-12-03 (Fedora desktop): several versions can be made, one from the mockups
and one that switches between the game's own screens.

User, 2026-12-03 (Fedora desktop), on the menu mockups: these are good, but every
existing button mapping must be visible wherever buttons are assigned
to songs and inventory.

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
  item's icon, name, ammo, description, the buttons it is on (X, Y, I, II) and a note.
- Masks: the same grid of 24 masks, the transformation masks in the top row; the right half the
  mask's description and its buttons.
- Songs: the twelve songs as a list with their notes as button icons, unlearned ones "???"; the
  right half the song on a staff, where it was learned, what it does and its buttons.
- Footer prompts: X Y I II Assign, A Use / Wear / Play, B Close.

## State
- 2026-12-03: mockups drawn; neither version built.
