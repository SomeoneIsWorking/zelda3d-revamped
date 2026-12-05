---
id: 0033
title: A song list button
status: done
created: 2026-12-04
updated: 2026-12-05
---

# A song list button

User, 2026-12-04 (Fedora desktop): "instead of binding songs to buttons, we can keep that but also
bind a song list button that shows songs then we can pick and play one or just play directly from
the song menu you made".

## Design
- Songs stay assignable to slots as today.
- A slot can also hold the song list: pressing it in play opens the song list; the player picks a
  song there and plays it.
- A song can also be played straight from the pause menu's Songs tab (A, Play).

## State
- 2026-12-04: built. The Songs tab's last row is the Song List: a slot pressed on it holds the list
  (a white note on the HUD). In play that slot opens the Gear screen with the Songs tab on it, in
  either Pause menus layout (`song_menu.cpp` `openSongList`); A on a learned song closes it and
  plays the song (`slot_items.cpp` `playRequested`). The app draws no slot overlay over a screen
  that draws its slots itself (`slots_drawn` in the slot link).
- Shown on the Ally: `song3` (A on the Song of Healing in the tab: the menu closes, the ocarina
  comes out and the song plays to its effect), `list1` (the Song List put on Y, Y in play opening
  the list, A playing the Song of Healing), `list2` (the same with Game screens: the tab without
  the app's slot rings; the Items screen keeping them).
- The earlier "slot press does nothing in runs" was the test's own spot: the boot recipe's poke of
  every event flag makes the game turn its item buttons off (`buttonStatus` 0xFF, HUD visibility
  12) after a scripted scene, so the game's own ocarina button did nothing there either. From plain
  play the ocarina's slot takes the ocarina out (`slot9`).
