---
id: 123
title: The macOS app does not update itself
status: investigating
symptom: "on a Mac, Options, System, Updates says a version is out, and A on it does nothing"
state_items: [S016]
tags: [package, macos, update]
created: 2026-12-25
updated: 2026-12-25
---

# The macOS app does not update itself

Found 2026-12-25 by trying it on a Mac: the published macOS apps of v0.13.0 and v0.14.0 find a newer version when asked, but
neither look by themselves nor install it.

## Cause

`package_mac.py` made its builder without `release=True`, so the app was a developer build, which the updater never
replaces. The page says so on the screen, but not in the log, and `package.check_updates` looked at the update keys alone,
which were right. v0.12.1's macOS app was built the same way.

## Fix

- The macOS builder is a release's, as the Linux and Windows ones are.
- `check_updates` refuses a program without a release package's words in it (`AppUpdate::build`, also in the log's first
  lines beside the version).
- The log gives the reason an update cannot be installed.

Players on a Mac download the next version once by hand; its notes say so.

Left: the download, the exchange and the restart on a Mac, with `z3dmods updatetest macos`.
