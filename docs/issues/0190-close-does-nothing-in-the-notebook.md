---
id: 0190
title: Close does not close the menu while the notebook is open
status: resolved
symptom: "Majora's Mask: with the Bombers' Notebook up in the menu, the Close button leaves the menu open"
state_items: [S001]
tags: mm3d,menus
created: 2027-01-01
updated: 2027-01-01
---

# Close does not close the menu while the notebook is open

Reported on 2027-01-01; the device and the input are not said. Close works on the menu's other pages.

**Seen.** With "Pause menu style" on Nintendo 64 the notebook opened from Quest Status says "(B) Close", and the pad's B goes back to Quest
Status with the menu still up. A click on the same prompt, and Menu, close the menu. With Tabs all three close it, from Events and from
Schedule, with an empty notebook and with appointments in it. Not tried: the notebook the game opens by itself to show news.

**Cause.** `leaveForRoom` (`patch/mm3d/pause_menu.cpp`) took a B that was on the pad before the tick's clicks and Menu were turned into one,
and opened Quest Status with it.

**Fix.** The N64 style's notebook has no way back of its own any more: its B is the notebook's, which closes the menu, whatever pressed it.

Checked by `z3dmods inputtest notebook-close-mm3d` and `notebook-close-room-mm3d`.
