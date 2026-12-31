---
id: 0183
title: The notebook's tab shows in the menu before Link has the notebook
status: investigating
symptom: "Majora's menu has a Notebook tab that does nothing when tapped"
state_items: [S001]
tags: mm3d,menus
created: 2027-01-01
updated: 2027-01-01
---

# The notebook's tab shows in the menu before Link has the notebook

Seen on the phone on 2027-01-01.

**Cause.** The header drew all six tabs always; only the press asked whether the notebook is owned.

**Fix.** The tab is drawn, and taken for a press, once the notebook is owned (`tabsShown`, `patch/mm3d/pause_menu.cpp`).
