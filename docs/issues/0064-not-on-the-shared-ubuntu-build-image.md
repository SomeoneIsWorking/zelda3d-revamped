---
id: 64
title: The AppImage build is not on the shared Ubuntu 22.04 build image
status: investigating
created: 2026-12-19
---

# The AppImage build is not on the shared Ubuntu 22.04 build image

The release skill wants every Ubuntu AppImage build in `SomeoneIsWorking/ubuntu-build-image` (22.04).
This project still builds on its own 24.04 images (`packaging/Containerfile`, `Containerfile.desktop`).

## Fix

`packaging/Containerfile` builds on the shared image and adds only what this project alone needs (SDL3 and its font and
image libraries). The core and the app compile with libc++, as they already did for macOS and Windows, so GCC 14's
libstdc++ is not needed; the package carries libc++. The floor is glibc 2.35, and the test container
(`Containerfile.desktop`) is 22.04 too. Found needed when the AppImage catalog tried the app on 22.04 (issue 0117).
