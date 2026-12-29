---
id: 0143
title: "Auto resolution follows the screen on Android too"
status: planned
created: 2026-12-29
---

# Auto resolution follows the screen on Android too

The rule for all the ports, 2026-12-29: the resolution setting has Auto, its default, and Auto follows the window's real
pixels as they change. A game drawn in whole multiples of its own size takes the smallest one that covers the window; a
choice the player made stays.

On a computer it is so already: Auto is the default, and `FramebufferLayout::GetScalingRatio` takes the smallest multiple that
covers the picture, from the window's pixels, each frame. On Android Auto is a fixed 4x (`AppFiles.java`'s
`--resolution`).

- Android's Auto follows the screen. Measured on the phone first: more pixels than 4x there cost speed (0139), so what a
  slower device does is settled with the numbers. For the release after the next.
