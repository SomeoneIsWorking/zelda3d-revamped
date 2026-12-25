---
id: 119
title: "macOS: Debug, Load state closes the app"
status: resolved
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

## Cause

Found on the Mac at 34ac6af: four crashes with the menu open soon after boot, all in `SDL_DestroyTexture` called by
`MenuCanvas::dropTextures`, jumping to an address that `vmmap` had shown inside `libvulkan.1.dylib` just before the load and that is in
no region afterwards. SDL's `Cocoa_Vulkan_LoadLibrary` first looks for `vkGetInstanceProcAddr` in what is loaded already, and
takes the core's library then without a hold on it. A load destroys the core's renderer, whose library handle is the only one, and
the menu's renderer calls into an unloaded library.

## Fix

`holdVulkanLibrary` (`app/src/menu_canvas.cpp`) opens the library SDL found once more and never closes it.

Seen 2026-12-25 on the Mac at 631e3c6: the case that crashed (menu open soon after boot, at the title) loaded 8 times of 8, and twice in
one process from play; no "not held" line, no crash report. The picture after such a load was not looked at.

The vines missing after a second load are 0122.
