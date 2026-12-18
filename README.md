# Zelda 3D: Revamped

The Legend of Zelda: Ocarina of Time 3D and Majora's Mask 3D on one desktop app, `z3d`, built on
Azahar's core. It runs both games from your own dumps at 60 fps over their original 30 fps logic,
on one screen, with a press-Start cutscene skip, stepped 3D stairs and PC controls. A title picker
shows both games running side by side; pick one and it plays on without a reload.

Linux and macOS (Apple silicon) are released; Windows is in progress; Android is not built yet.

## Showcase

Captured from the app with each game's 4K texture pack.

![Ocarina of Time 3D: Link running in Kokiri Forest, original 30 fps beside 60 fps interpolation, half speed](docs/screenshots/oot3d-interpolation.webp)

*Kokiri Forest at half speed: the original (left) changes every other frame; the revamped side
(right) changes every frame, halfway between.*

![Majora's Mask 3D: Link running in South Clock Town, original 30 fps beside 60 fps interpolation, half speed](docs/screenshots/mm3d-interpolation.webp)

*South Clock Town at half speed, original left, interpolated right.*

![Ocarina of Time 3D: Link climbing Kakariko's stone stairs, drawn as steps](docs/screenshots/oot3d-kakariko-stairs.webp)
![Majora's Mask 3D: Link climbing the steps beside the clock tower](docs/screenshots/mm3d-clock-town-stairs.webp)

*Stepped stairs: the games' flat painted ramps drawn and walked as real steps.*

## Revamped Features

- **60 fps.** Each in-between frame is the game's own draw code run again with the camera,
  characters, limbs, fades and animated textures blended halfway, inside a sandbox that undoes its
  writes; the logic keeps its original rate. Scene changes, doors and cutscene shots are never
  blended across. "Frame interpolation" in each game's options, on by default.
- **Cutscene skip.** Start ends a skippable cutscene in the frame it is pressed, landing where
  watching it to the end would: the same flags, items, time and music.
- **Scene skip.** Start in a scene the game holds Link in (a chest's opening, a door, a switch's
  look at what it opens) runs the rest of it inside one frame: the item held up with its text,
  or Link through the door, free.
- **Stepped stairs.** Painted ramps become stone steps with curb walls, or painted 3D steps where
  the texture is themed, in three sizes; the collision follows the steps.
- **One screen.** The game on a single screen with its touch-screen items and map in the HUD.
- **PC controls.** Keyboard, mouse and gamepads, with Xbox button glyphs; the mouse turns the camera
  and aims; a right-stick free camera in Ocarina of Time 3D.
- **Quick Text and autosave** after each scene change, each optional.
- **Title picker.** Both games running live side by side; each game's options on X.
- **Setup from your own dumps.** The app builds each game's set from your own dumps, downloading
  the base mods it uses from their authors' releases; a texture pack is optional.

## Download

[The latest release](https://github.com/SomeoneIsWorking/zelda3d-revamped/releases/latest) has
the app for Linux as one file, `zelda3d-revamped-x86_64.AppImage`; for Windows as
`zelda3d-revamped-windows-x86_64.zip` (start `zelda3d-revamped.exe` in it); and for macOS on Apple
silicon as `zelda3d-revamped-macos-arm64.zip` (`zelda3d-revamped.app`): the app, the z3d patches and
the setup that builds each game from your own dumps. No game data and no third-party mod is in it: the setup downloads the base mods
from their authors' releases, and a texture pack you add yourself is optional.

Built with AI assistance (Claude and other LLMs).
