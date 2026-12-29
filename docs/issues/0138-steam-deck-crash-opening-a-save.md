---
id: 0138
title: The app closes on a Steam Deck when a save is opened from the in-game menu
status: resolved
symptom: "v0.14.1 on a Steam Deck crashes as a save is opened from the menu in the game"
state_items: []
tags: crash,steam-deck,linux
created: 2026-12-29
updated: 2026-12-29
---

# The app closes on a Steam Deck when a save is opened from the in-game menu

Reported by a player on RecompLauncher (238223), v0.14.1.

The log ends as Esc's options open: `wp_linux_drm_syncobj_manager_v1: error 0: surface already exists`, then the
Wayland connection closed by the server. So it is any opening of that menu, not only a save's. The driver was Mesa
26.1.

Cause: while the menu is up the core hands the window to it, and gave back its swapchain but kept its Vulkan
surface. Mesa 26.1 keeps the window's explicit sync object with that surface (26.3, on the PC and the Ally, keeps it with
the swapchain, so nothing happens there); the menu's renderer makes a second surface on
the same window, asks for a second sync object, and the compositor ends the connection. It takes a native Wayland
window and a compositor with explicit sync whose clients talk to the driver itself: the message is KWin's own words, so it was
KDE, the Deck's Desktop Mode. In Game Mode Gamescope's Vulkan layer stands in between.

Fix: the core gives its surface back with the swapchain (`PresentWindow::ReleaseSwapchain`) and makes both again with
the game's next frame.

Shown on the Ally, 2026-12-29, on a hidden KWin with Mesa 26.0.3's driver and Esc's options opened twice in OoT3D: v0.14.1
ends at the first opening with the report's own lines; the app with the fix opens and closes both times, and gives back
each sync object before the next is asked for. Guarded here by `inputtest state-loads-wayland`, which the newer driver
passes either way.

Not it: 0119 (the Mac's Load state crash).
