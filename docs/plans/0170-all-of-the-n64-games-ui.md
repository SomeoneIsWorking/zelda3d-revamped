---
id: 0170
title: "All of the N64 games' UI, not only the pause menu"
status: planned
created: 2026-12-31
---

# All of the N64 games' UI, not only the pause menu

Asked 2026-12-31, with the room of pages (plan 0155) seen and liked: no part of the N64 games' UI stays unported, and none of it should have to be
asked for one by one. The rules are plan 0155's: no N64 ROM needed, the user's own dumps running as the reference, the decompilations read and
not copied, pictures drawn here or taken from the 3DS games' textures, a second look over the same pages and input.

## The list
Drawn up from what the games are known to show. The first step checks it against the N64 decompilations' overlays and a run of both games, and
adds what is missing.

Pause menu, both games:
- [x] The four pages and their turns (plan 0155).
- [ ] A dungeon's map page as the N64 has it: paper, floors, the map, compass and big key; the world map with its place names.
- [ ] The save question, and its answer, on a page of the room.
- [ ] Game over: the fall into it, the save question and "Continue playing?".
- [ ] The notebook (Majora): faces down the side, the three days across, a bar for each appointment and its marks.
- [ ] Majora's plate naming the page a pointer leads to; the owl statues' warp on the map.

In play, both games:
- [ ] Hearts, magic, rupees and small keys; the B, A and C buttons with their items and the action's word; the helper's C-up.
- [ ] The dungeon and field minimaps, with their arrows.
- [ ] Timers and counters: heat and races, targets, carrots, minigame scores.
- [ ] Majora's three-day clock and its last hours; the cards between days ("Dawn of ...").
- [ ] Place names on arrival and the bosses' names.
- [ ] Message boxes: the plain, the wooden and the blue one, choices, the arrow and square at the end, items shown beside the text.
- [ ] The ocarina's staff, its notes and the song's name; learning a song.
- [ ] Shops' boxes and prices, the bottle and trade choices, the pictograph's frame (Majora).
- [ ] The first-person and scope views' frames, the Lens of Truth's.

Outside play:
- [ ] The file select: the files, new name, copy, erase, options.
- [ ] The title screen's words and "Press Start".

## To settle as it is built
- One option for all of it or two, the menus' and the play screen's: "Pause menu style" is there now, and the play screen follows other wishes (the
  D-pad and the eight slots, which the N64 games had no place for). Tabs and today's play screen stay the default.
- What the PC version added (eight slots, the notebook's Schedule, songs played from the list) keeps a place in the N64 look.
- Both games' shared parts stay in `patch/common`.

## Order
The map page, the notebook, the save question and game over, which complete the pause menu; then message boxes and the ocarina's staff; then the play
screen; then the file select and title. Each goes out as it is ready, checked beside pictures of the N64 game running.
