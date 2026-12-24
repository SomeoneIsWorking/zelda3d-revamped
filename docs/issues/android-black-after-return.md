---
id: 0111
title: "Android: black picture or a crash after leaving the app and coming back"
status: resolved
symptom: black screen after switching to another app and back; crash after the folder picker; crash as a game boots after a return
state_items: S018
tags: android,rendering,menus
created: 2026-12-24
updated: 2026-12-24
---

# Android: black picture or a crash after leaving the app and coming back

Reported 2026-12-24 from a phone (Honor VKJ-NX9): OoT3D stayed black after a switch to another app and
back. The same day the app crashed there twice: as the system's folder picker returned, and as a game
booted. A tablet (BKY-W09) showed the black picture on every return and the crash after the picker.

## Causes

1. SDL gives `SDL_EVENT_WILL_ENTER_BACKGROUND` and `SDL_EVENT_DID_ENTER_FOREGROUND` to event watches
   alone (`SDL_SendAppEvent`); they are never in the queue. `GameWindow` looked for them there, so the core
   never let go of the old window and never learned of the new one: the game ran on and presented to
   nothing, and a game booted later made its Vulkan surface on a window already freed.
2. As the app comes back SDL's Vulkan renderer makes its device again and frees what every texture held
   (`VULKAN_HandleDeviceLost`), and says so with `SDL_EVENT_RENDER_DEVICE_RESET`. Nothing listened, and the
   next menu frame drew with the dead textures.
3. While the surface was gone SDL's Vulkan renderer failed to make its swapchain and freed its upload
   buffers but kept the current one, which the next clean-up used (`VULKAN_DestroyAll`): a crash inside SDL.

## Fix

- `GameWindow` has an event watch. It holds its own reference to the `ANativeWindow` until it has the next
  one, and does not go back to its loop while the app is away.
- `GameWindow::awaitSurface` runs before a menu canvas or a game is made on the window.
- `MenuCanvas`, `TitleItem` and the shared setup screen make their textures again
  (`SurfaceChange::RendererRemade`).
- SDL f33563f25 (pinned by android-port ecbe405) forgets the freed upload buffer.

## Seen

Tablet, 2026-12-24, the package with all three: 5 of 5 returns inside OoT3D (at file select, 4 to 20 s away)
show the picture again within seconds in the same process; before, 3 of 3 stayed black. The system's picker
returns without a crash. Once, in the title picker, the window was still blank 3 s after a return and
drew on the next one: not explained, not seen again.
