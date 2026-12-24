---
id: 0115
title: "Android: the title picker's window blank for some seconds after a return, once"
status: open
symptom: "white window with the status bar after coming back to the title picker"
state_items: S018
tags: android,menus,rendering
created: 2026-12-24
updated: 2026-12-24
---

# Android: the title picker's window blank for some seconds after a return, once

Tablet (BKY-W09), 2026-12-24: of five returns to the title picker one, after 12 s away, was still a white
window with the status bar 3 s in (Android's starting window, by its look). The process lived, and the
picker drew at the next return. The other four, and five returns inside a game after it, showed their picture
within 3 s. How long it stayed blank was not seen. Nothing in the app's log tells it from the others.

To look at: time from the activity's start to the picker's first frame over many returns, and whether
`GameWindow::awaitSurface` or the item's textures made again hold the first frame back.
