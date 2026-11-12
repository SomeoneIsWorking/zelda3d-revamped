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
- Azahar is GPL-2.0-or-later. An app that links or loads the core and is distributed is a combined
  work under the GPL: we ship its full source, and our MIT code stays compatible with that.
  Not shipping as a libretro core does not remove this.
- Third-party mods without a permissive license are never redistributed; the compatibility loaders
  avoid that by applying mods the player already has, not by bundling them.

## Open
- Hidden-window mode for tools (the current harness is already that).
- Input: real host events for the player; the tool path keeps the `input` command.
- The openSU agent is told when the app exists.
