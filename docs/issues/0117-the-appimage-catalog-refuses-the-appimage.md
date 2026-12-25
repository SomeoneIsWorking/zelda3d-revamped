---
id: 117
title: The AppImage catalog refuses the AppImage
status: resolved
symptom: the catalog's test of v0.13.0 stops at ".DirIcon is missing"
state_items: []
tags: [package, linux]
created: 2026-12-25
updated: 2026-12-25
---

# The AppImage catalog refuses the AppImage

The catalog (appimage.github.io) proposed the project by itself on 2026-12-24 in its pull request 14347 and tested
v0.13.0's AppImage. Its test stops at the first fault; reading its scripts names the ones after it.

- No `.DirIcon`, the PNG file managers and the catalog show: the package had only the SVG. ImageMagick is told the format,
  which it would otherwise take from the file's ending.
- It runs on Ubuntu 22.04 (glibc 2.35), and the package needed glibc 2.38 and GCC 13's libstdc++: it could not have
  started there. It is now built on the shared 22.04 image with libc++, which comes along in `lib/` (issue 0064).
- No AppStream file, which the catalog only warns about.
- No update information either, also a warning: the app finds and installs its own signed updates.

What the test then asks: with no graphics card, no network and no game files, a named window within 30 seconds, not
empty and with no error on it.

**Seen 2026-12-25** with the catalog's own scripts in an Ubuntu 22.04 container, on the AppImage GitHub built from 19caa67: no
fatal lint, a window named "Zelda3D: Revamped" after 1 second, 48 words of text on it. v0.13.0's in the same place: `.DirIcon`
missing, and `GLIBC_2.38 not found`. The description file was there under a name the catalog does not look for, so the package now gives
it the older one, `<app id>.appdata.xml`, with a copy of the desktop entry in `usr/share/applications`: `appstreamcli validate-tree`,
which the catalog runs once it finds the file and whose faults are fatal, passes on that.

**Resolved 2026-12-25:** the catalog's own test, run again on v0.14.0, passes. Its maintainers decide on merging the entry.
