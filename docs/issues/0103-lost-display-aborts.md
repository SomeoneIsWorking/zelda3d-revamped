---
id: 0103
title: The app aborts when its display goes away
status: resolved
symptom: "vk::OutOfHostMemoryError getSurfacePresentModesKHR, terminate called, SIGABRT"
state_items: []
tags: [core, vulkan, shutdown]
created: 2026-12-23
updated: 2026-12-23
---

# The app aborts when its display goes away

Ally, 2026-12-23, twice: a script ended Gamescope under the running app, once in each game. The core made
its swapchain again, `Swapchain::SetPresentMode` got `vk::OutOfHostMemoryError` from
`getSurfacePresentModesKHR` on a connection that was gone, and nothing caught it: SIGABRT and a crash
report. `SetPresentMode` catches only `vk::SurfaceLostKHRError`.

The games had run at full speed until then. A player meets this only when the desktop or Gamescope itself
dies under the app.

A tool's session ends the app before Gamescope (`input_test.Session`), so test runs leave no such report.

## Cause and fix

On X11 two things ended the app badly, whichever came first; on Wayland two more could hang it:

- The core's present thread asks the surface for its size and modes, and on a dead connection the driver answers
  `VK_ERROR_OUT_OF_HOST_MEMORY`, which nothing caught. Core `97eff3b14` takes that as a lost display: it stops
  presenting and tells the frontend (`EmuWindow::OnDisplayLost`), and the app closes as if its window had been closed.
- Xlib ends the program itself, by `exit()` from whatever thread first used a dead connection. The statics went under the
  running threads: a segmentation fault. SDL and Gamescope's Vulkan layer have connections of their own, so a
  handler on the window's alone was not enough. The app sets one for all of them, which logs it and ends the
  app at once, successfully.
- On Wayland the driver waited without end for the dead compositor to hand back an image, and the closing app for the
  present thread. Core `d68527a48` waits a second for an image, then drops the frame.
- On Wayland libdecor, SDL's window borders, can loop for ever on a dead connection, so SDL's request to quit
  never reaches the app. A thread watches the connection's other end and ends the app three seconds after it goes.

The X11 handler and the Wayland watch are `app/src/display_loss.hpp`.

Seen 2026-12-23 on the Ally: `inputtest display-gone` and `display-gone-mm3d` kill Gamescope under the running game,
and first its reaper, which would kill the app itself; the app says so and ends. With the window on Wayland
(`display-gone-wayland`) one run in about three had hung; after the last two fixes twenty of twenty ended.
