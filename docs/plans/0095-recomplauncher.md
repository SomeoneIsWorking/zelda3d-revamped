---
id: 0095
title: "Listed on RecompLauncher"
status: planned
created: 2026-12-22
---

# Listed on RecompLauncher

Asked for 2026-12-22 (relayed by the coordinator): the app is to be listed on RecompLauncher, fit it
as its guide asks, and be compared with the listed ports of the same two games. For the next
release, after the setup is in the app (plan 0030), whose packages change with it. The rules are
the `port-release` skill's, section RecompLauncher; the website is the coordinator's.

## What it needs
- `recomplauncher.json` at the top of the repository, where Quiver Launcher reads it (it also shows the README
  as the page of the game, so its opening is written for players), and copied into every download, valid against the launcher's schema: a pack of two
  `games`, each with its own dump as a required input (`check.ids`: the title), its `args` and `saves`.
- A start straight into one game, and the dump the launcher hands over taken as the player's.
- Everything written goes under `RECOMPLAUNCHER_DATA` when it is set, caches in its `cache`.
- When that folder holds no saves yet and the player has some from the app on its own, it starts from a copy of them:
  never over a save that is there, never half a copy (made aside, then moved in), the originals untouched.
- `RECOMPLAUNCHER_MODE=bigpicture` starts full screen; `RECOMPLAUNCHER_PAD` picks the first pictures of
  buttons.
- The main options under `settings`, their ids and order kept for good.
- The AppImage tested unpacked, started by its `AppRun` with `APPIMAGE` unset.

## What the others offer
HD texture packs (ours too, the player's own), custom player models, a jump button, a field-of-view
control, a Wii U style HUD, a multiplayer randomizer. None but the first is ours and none is
decided; each is in [ideas](../ideas.md).
