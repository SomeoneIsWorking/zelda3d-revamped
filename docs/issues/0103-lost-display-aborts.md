---
id: 0103
title: The app aborts when its display goes away
status: open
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

A tool's session now ends the app before Gamescope (`input_test.Session`), so test runs should leave no
such report. Left: the app should end cleanly when its display is lost.
