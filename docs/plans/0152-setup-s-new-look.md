---
id: 0152
title: "The title screen is the setup"
status: in-progress
created: 2026-12-29
---

# The title screen is the setup

Asked for: the setup screens' look is disliked. Decided 2026-12-30, from a drawing of it: the screen that chooses a game does
the setup too, so there is no other screen to learn, and a game that is not loaded is a turning 3D box with question marks.

## Design
- It is the first thing a new player sees, with both games on it. The box takes the place of the game's item, in the
  game's own light: it turns when it is selected and stands grey when not. Boxes are alike, so both games are named then.
- A, Enter, or a click or tap on the selected box opens the system's folder window at once (0129).
- What is found lights up. One game is enough to play it; the other's box asks for its folder the same way, and the dump
  known already is kept with it. If that one's folder may hold its mods too, it stays as the mods folder.
- A folder without the dump, and a dump that is another edition, are answered in words under the game, and A then asks
  for another folder. A long answer moves the items up and makes them smaller.
- Setting a game up shows its stages under the turning item.
- The dumps that work with their CRC32, the games folder and the place of the saves are rows of the options' System.
- setup-ui gives the folder window, its own list where the system has none, and the place of the data, not a screen. A
  launcher that hands the dumps over sees no change.

## State
- Built 2026-12-30: `title_item`, `title_picker`, `folder_setup`, `options_menu`; setup-ui aa609e7 (its list opened
  at once by a port that has tried the system's window). Inputtests `title-setup` and `title-setup-tall`.
- macOS, 2026-12-30, a release build of 17624de in a hidden run with the test pad: boxes, prompts, cancel, an empty
  folder refused, an Ocarina dump taken from a folder with a space in its path, setup and the start of the game are right.
  The folder window's answer was stood in for, and Majora had no dump there.
- Left: seen on the phone and on a real Windows PC; on macOS the system's own folder window (does it open in front) and
  Majora's dump.
