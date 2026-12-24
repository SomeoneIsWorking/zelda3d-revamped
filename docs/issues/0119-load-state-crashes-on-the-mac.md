---
id: 119
title: "macOS: Debug, Load state closes the app"
status: open
symptom: "Unhandled EXC_BAD_ACCESS right after 'debug: state loaded'"
state_items: []
tags: macos,debug-menu,savestate
created: 2026-12-25
updated: 2026-12-25
---

# macOS: Debug, Load state closes the app

Found 2026-12-25 on the Mac (f93e5e0, OoT3D in its window) while a try of the slingshot was prepared. About 10 seconds after
the boot, before file select, Debug > Load state logged "state loaded", "options: closed" and "wrote 13 patch options", and the
app fell with an access fault. No stack: dynarmic's fault handler prints the address and macOS wrote no report.

The state came from a hidden run of the same app (file 1 in the Deku Tree). In hidden runs it loads and plays, many
times over. Not known: whether a state saved from the menu falls too.

## Read, not the cause

- The section replay's pointer to the emulated CPU and its journals: `System::Init` resets them, and a load goes through it.
- Watches: `Emulator::loadState` clears them.
- The app's writes after the load go through the running process's page table, not through kept pointers.

## Left

A load destroys the renderer and makes another while the options menu has the window on loan (`WindowLoan`). That happens only
with a window. The input test of the Debug menu does it on Linux.

Also seen there, in hidden runs only: the Deku Tree's vines are drawn after the first load and missing after later ones in the
same process.
