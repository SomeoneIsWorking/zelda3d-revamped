---
id: 0140
title: The way back to the title screen was the guide button, a click started a game, and adding a texture pack later was hidden
status: investigating
symptom: "the title screen names an unclear button for the way back; a click on a game starts it at once; a game set up without its texture pack gives no hint how to add one"
state_items: []
tags: menu,pad,textures
created: 2026-12-29
updated: 2026-12-29
---

# Leaving a game, and adding a texture pack later

- The pad's guide button shut the game down. Steam, openSU and the system use it for menus of their own, and its picture on
  the title screen looks like no button. It does nothing now. A pad goes back through the options, as touch does: View,
  System, "Choose another game". The keyboard keeps F10 and its hint.
- A game set up without a texture pack takes one in when the games folder is chosen again (System, "Games folder"),
  which nothing said. Its options on the title screen now have "Texture pack: None yet: choose its folder" under Picture, the
  same screen.
- A click or tap on the selected game started it, and one game is always selected. A click selects now, and Play in the
  hint line, A or Enter starts.
- The prompts stayed the pad's until a key was pressed, whatever the mouse did and with no pad connected. They start as
  the pad's only when one is connected, and turn to the keyboard's on a click or once the pointer moves. A pad's press
  turns them back.

To be shown: `inputtest picker`, `inputtest menu-pad`, `inputtest touch-picker`; a game without a pack given one from that row.
