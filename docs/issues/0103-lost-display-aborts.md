---
id: 0103
title: The app aborts when its display goes away
status: investigating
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

Two things ended the app, whichever came first:

- The core's present thread asks the surface for its size and modes, and on a dead connection the driver answers
  `VK_ERROR_OUT_OF_HOST_MEMORY`, which nothing caught. Core `97eff3b14` takes that as a lost display: it stops
  presenting and tells the frontend (`EmuWindow::OnDisplayLost`), and the app closes as if its window had been closed.
- Xlib ends the program itself, by `exit()` from whatever thread first used a dead connection. The statics went under the
  running threads: a segmentation fault. SDL and Gamescope's Vulkan layer have connections of their own, so a
  handler on the window's alone was not enough. `app/src/x11_loss.cpp` sets one for all of them, which logs it and
  ends the app at once, successfully.

`inputtest display-gone` and `display-gone-mm3d` kill Gamescope under the running game, and first its reaper, which
would kill the app itself. `display-gone-wayland` does the same with the window on Wayland,
where SDL sees the loss and asks the app to quit.

Left: on Wayland one run of two (Ally) went on for 15 s with nothing logged, until the test killed it.
