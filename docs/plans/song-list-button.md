---
id: 0033
title: A song list button
status: done
created: 2026-12-04
updated: 2026-12-05
---

# A song list button

User, 2026-12-04 (Fedora desktop): besides binding songs to buttons, a song list button that
shows the songs to pick and play one, or to play straight from our song menu.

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
- 2027-01-02: the ocarina itself is the row after the Song List, and the last one in Ocarina of Time 3D's tab
  ([issue 0197](../issues/0197-the-ocarina-cannot-be-put-back-on-a-button.md)).
