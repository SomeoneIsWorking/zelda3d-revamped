---
id: 0162
title: A texture pack copied into the textures folder breaks the menus and cannot be turned off
status: resolved
symptom: with a texture pack copied by hand into user/Azahar/load/textures the menus' boxes and buttons are blurred and scrambled, and the pack stays on with the option "Texture pack" off
state_items: S012
tags: [textures, setup, menu, hud, mm3d, oot3d]
created: 2026-12-30
updated: 2026-12-30
---

# A texture pack copied into the textures folder breaks the menus and cannot be turned off

Reported on GitHub (issue 7) for MM3D on Windows, still in v0.16.0, with a version of Henriko's pack that the app does not
know (2.0.0c; it finds 3.0b), copied into the core's folder.

## Cause

The core reads one `pack.json` in the game's textures folder for how every texture is named, the app's own images too. The
setup had named those for a set without a pack, by pixels; the copied `pack.json` names by bytes, so none of them was found
and the small stand-ins in the game's files showed. The option turns only the files under `pack/` on and off (0135), and
the copied ones lie beside it. The setup leaves alone what it did not place, so setting up again changed nothing.

## Fix

A set with such files beside its own is out of date (`setup::copiedPackChanged`), and the setup takes them in
(`app/setup/install/copied_pack.hpp`): the files move to `user/copied-textures/<title id>/`, the pack is placed under `pack/copied/`,
which the option covers as it does a chosen one, and the app's images are named as it names textures and take the place of its copies. The menus are
drawn from the game's own art, as nothing is known of an unknown pack's. The files leave the textures folder only once the set is
made. A copied pack comes before one the app finds; once its
folder there is deleted the title screen offers the setup again, which gives it up.

Seen 2026-12-30 in MM3D on Linux with a made-up pack (the known pack's names, each a plain colour, `use_new_hash`): the reported look
before; after, the menus sharp, the world in the pack's colour, and the game's own with the option off; a further setup keeps it.
Seen the same way in Ocarina with a pack copied over a set made with the known one, whose `pack.json` is the same.
Not seen: the reporter's own pack, and Windows.

Known limit: `flip_png_files` in `pack.json` is the core's for all images, so a pack that turns it off would show the app's images
upside down. Neither known pack does.
