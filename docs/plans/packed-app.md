# Packed app (harness as the product)

User: packing is preferred because it allows hotswap and the like, and game-specific options
menus, and the harness itself can become an app with its own menu, shipped
as an app plus mods rather than a libretro build; for licensing, mod
compatibility layers can support mods without shipping them, while
the user's own install keeps the mods.

## What it is
A windowed app grown from `harness/`: it loads the Azahar core from our fork, runs one game, and
owns a per-game options menu (cutscene skip, quick text, layout, texture set) with hotswap of our
own patches and of texture packs.

## What ships and what does not
- Ships: the app, our MIT patches (`patch/`), and loaders that apply third-party mod formats
  (`code.bps`/`code.ips` with exheader, LayeredFS romfs, Azahar texture packs, legacy and new hash).
- Does not ship: third-party mods (The One Screen, Project Restoration, Omni Xbox UI, Henriko
  textures) and no game data. The player points the app at their own copies; the loaders check each
  one against the hashes in its set.
- The user's own install keeps all current mods: the app reads the same sets `z3dmods install` uses.

## Licensing facts
- User: the user's own projects could be GPL, but no restrictions are wanted. The app stays
  MIT, so it never links or loads Azahar's core in its own process: Azahar (GPL-2.0-or-later) runs
  as a separate program the app starts and drives over a local channel, shipped with its source.
  GPL mods (DekUI, Project Restoration) are evidence only; their code is never copied.
  Not shipping as a libretro core does not remove this.
- Third-party mods without a permissive license are never redistributed; the compatibility loaders
  avoid that by applying mods the player already has, not by bundling them.

## Open
- Hidden-window mode for tools (the current harness is already that).
- Input: real host events for the player; the tool path keeps the `input` command.
- The openSU agent is told when the app exists.
