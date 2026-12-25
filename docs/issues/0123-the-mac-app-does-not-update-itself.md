---
id: 123
title: The macOS app does not update itself
status: resolved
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

## Two more, found by the first try on a Mac (2026-12-25)

With the flag in place, version 1.0.0 to 1.1.0 by `updatetest macos`:

- "macOS refuses the new version's own signature": the package held a link (`lib/libvulkan.dylib`), which the updater's
  unzip writes as a small text file, so the app's seal was broken. The package now has the Vulkan loader under that one
  name, which SDL is told, and `package_mac` refuses a bundle with a link in it.
- In a folder with letters past ASCII the new version did not start, and neither did the old one put back: the app hands the
  Vulkan loader its driver's path in `VK_DRIVER_FILES`, the updater's `open` passed that on garbled, and the new app kept
  it. The app now takes it back before it makes way (`PackageFiles::OwnVulkan`).

With both worked around, the rest was seen to work: the page looks by itself, downloads, restarts into 1.1.0, and nothing is
left beside the app.

**Seen 2026-12-25 on the Mac** at 78f570c, unaltered, in a folder named "Gry ż": 1.0.0 took itself to 1.1.0, which kept running;
nothing is left beside the app and its seal verifies. One Vulkan loader and one driver are loaded, both the package's; both the
picker and a game run, and Load state does not crash (0119).
