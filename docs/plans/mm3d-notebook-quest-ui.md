# MM3D: the Bombers' Notebook as a quest journal

User, 2026-12-03 (Fedora desktop), on the notebook drawn on the top screen (75fee11): "This
notebook is not good btw, we need a custom design like a quest UI in a regular single screen game".

## What is wrong today
75fee11 puts the native top screen's list and the touch screen's page side by side at 0.56 scale:
two device screens shrunk next to each other, not one screen. The rows' text is small, a dark band
sits above and below them, the page's portrait frame floats empty over its text box, and Return
and Schedule hang under the page as the touch screen's corner buttons.

## Choice (2026-12-03)
The game's art does not fit side by side at a readable size: a list row is 342 px wide and the
entry's box 306 px on the 400 px screen, so both shown at once draw at about 0.6. Asked to pick
between two full-size pages, side by side at 0.6 and a fully custom drawing, the user answered:
"Either two pages or fully custom but I want to see both so make the fully custom anyway".

Both are built, and the player picks one with an option (Bombers' Notebook: Pages or Journal):
- **Pages**: the event list fills the screen at the game's own size; a pick slides to the event's
  page, also full size (its steps, title, description and place); B goes back to the list.
  Schedule works the same way: the timetable, then the person's page.
- **Journal**: the design below, our own layout drawn by the game with its font and art.

## Design (Journal)
One screen laid out as a single-screen game's quest journal, drawn by the game from its own
notebook layouts and widgets, rearranged by name (no app panel, no piece of a screen pasted on
another; plans/single-screen-overrides.md):

- The title bar across the top as the game draws it: the book, "Event Notes" or "Schedule", the
  day and the clock.
- Left, the quest list: the events as rows filling the column from under the title bar to the
  bottom, grouped Ongoing and Completed under their headers, the cursor row highlighted, the
  scroll arrows beside it.
- Right, the selected quest's details filling the rest of the height: its title, the person's
  portrait, its description, and its steps (the entry's rows with their stamps), one under the
  other.
- The view's switch (Event Notes / Schedule) and Return as tabs or prompts along the bottom edge,
  not as corner buttons of a second screen.
- Schedule view: the people's timetable across the three days takes the left column's place, the
  selected person's details the right one.
- Everything at a scale that reads at the player's render scale; no empty bands.

Pad, keys and the mouse work as on any of our menus: the stick or D-pad moves the cursor in the
list, a click on a row or a tab acts on it.

## Work
1. RE: the notebook layouts' widget trees (`ScheduleScreen_Init`'s `UiLayout_FindWidget` names),
   what each draw and update moves, and the event data the page shows (decomp docs/ui.md).
2. Lay the widgets out in `patch/mm3d/notebook_screen.cpp` by name, replacing the side-by-side
   frames.
3. Prove it with every event known, one in progress, one completed, and the Schedule view.
