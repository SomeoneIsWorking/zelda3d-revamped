---
id: 0102
title: "The Mac app needs macOS 26, and nothing said so"
status: investigating
symptom: "on a Mac older than macOS 26 the app does not start"
state_items: S016
tags: macos,packaging
created: 2026-12-23
updated: 2026-12-23
---

# The Mac app needs macOS 26, and nothing said so

Found 2026-12-23 by reading v0.9.0's zip on Linux (`llvm-otool -l`): the app's program and 30 of its libraries are built
for macOS 26.0, the core for 13.4 and MoltenVK for 12.0. They are Homebrew's, which builds for the system it is
installed on, and the workflow's runner is `macos-26` for its Xcode, whose libc++ has `std::jthread`. Neither
Info.plist nor the README named a system, so an older Mac shows a loader's error in place of a reason. No file
links Homebrew by its path: each finds its libraries in the app.

Done: packaging (`tools/z3dmods/package_mac.py`, `_state_system`) refuses a file that links a library from outside the
app, writes the system the files need in Info.plist, and refuses a README that names another. The README says
macOS 26.

Left: a run of the workflow's `macos` job with the check. To run on an older macOS, the libraries built for it
(Homebrew's bottles of an older system, or from source) and the app with a deployment target.
