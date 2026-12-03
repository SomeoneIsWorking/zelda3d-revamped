# MM3D: the Bombers' Notebook as a quest journal

User, 2026-12-03 (Fedora desktop), on the notebook drawn on the top screen (75fee11): "This
notebook is not good btw, we need a custom design like a quest UI in a regular single screen game".

User, 2026-12-03 (Fedora desktop), on Journal (db6d104): "Hmm this isn't what I had in mind, you
are more focused on using the game's designs instead of thinking, if this was a single screen
game, how it would be designed".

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

## Done
- 2026-12-03, Pages (`patch/mm3d/notebook_screen.cpp`, option `notebook_layout`, the default):
  the top page (Event Notes' list or Schedule's table) at the top screen's own place and size
  under the title bar, or the touch page (the entry) at full size in the screen's middle without
  the bar. X turns the page; B on the touch page turns back; A on an event opens its person's
  entry in Schedule on the touch page; a click on the top page turns to the touch page, whose
  buttons take clicks. The pad is filtered in our override of `ScheduleScreen_Update` (its
  vtable entry), after Play_Update has read it (decomp docs/ui.md). Seen (pages2, pages3): the
  list scrolled, X and B, "The couple's vow" opened by A, B back to the table and the list, a
  click turning to the entry and Return closing the notebook.
- 2026-12-03, Journal (`patch/mm3d/notebook_journal.cpp`): two columns under the title bar.
  Event Notes: the list at 0.62 in the left column, its rows' plates, cursor and heading drawn at
  0.8 of their width with the seal, title and NEW moved in to match (the plates stay: the titles
  are dark ink that does not read on the backdrop), the arrows and the scroll bar beside them;
  the event's page at 0.635 in the right column, its steps' line raised to just under the title
  bar, the box under it, Return and Schedule along the bottom. Schedule: the days' table at 0.5
  in the left column, the person's page in the right one with its box let down and its buttons
  along the bottom. Widgets are moved by name from where the game keeps them (a group the game
  animates is moved by its pane) and put back for Pages. A click on a row selects it
  (`ScheduleScreen_ListShow`, decomp docs/ui.md), a click on the cursor's row opens it as A
  does; Return and Schedule take clicks where the game hit-tests them. Seen (jr15): the list
  scrolled, a row clicked and opened ("A mature decision"), B back, Pages and its Schedule
  restored, Journal's Schedule, Return.

## Journal: open
- Empty space under the columns: below the list (the game has seven row places) and, in
  Schedule, below the table (0.5 to fit its width). The table's rows could be spread down the
  column (each row set moved, its content kept at size), with its cursor overlays placed to match.
- The event's text is "???" in every test so far: the people met are not in the save ranges
  filled for the test (decomp docs/save.md), so a known entry is seen only through Schedule.
