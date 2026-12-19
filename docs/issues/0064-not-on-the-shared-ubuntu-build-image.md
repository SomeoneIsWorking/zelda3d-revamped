---
id: 64
title: The AppImage build is not on the shared Ubuntu 22.04 build image
status: open
created: 2026-12-19
---

# The AppImage build is not on the shared Ubuntu 22.04 build image

The release skill wants every Ubuntu AppImage build in `SomeoneIsWorking/ubuntu-build-image` (22.04).
This project still builds on its own 24.04 images (`packaging/Containerfile`, `Containerfile.desktop`).

## Blocker

The Azahar core and the app build against GCC 14's libstdc++, which 22.04 lacks. Moving means porting the
core to libc++ (the shared image's library), moving clang-22 and CMake 4.3 onto the shared image,
building SDL3, SDL3_ttf and SDL3_image into a project prefix, and lowering the glibc floor from 2.39 to
2.35, including the 24.04 desktop test container.
