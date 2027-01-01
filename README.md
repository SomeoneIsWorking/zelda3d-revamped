# Zelda 3D: Revamped

Play The Legend of Zelda: Ocarina of Time 3D and Majora's Mask 3D as PC games: one window, one
screen, a gamepad or keyboard and mouse, at 60 fps. You bring your own copies of the games; the app
sets everything else up.

## Get started

You need your own dump of one or both games: the USA versions, decrypted, as `.3ds` or `.cci` files.
Your computer needs a graphics card with Vulkan (on a Mac, Apple silicon is enough).

1. Download the app from [the latest release](https://github.com/SomeoneIsWorking/zelda3d-revamped/releases/latest).
   - **Windows** 10 or 11, 64-bit: `zelda3d-revamped-windows-x86_64.zip`. Unzip it and start
     `zelda3d-revamped.exe`.
   - **Linux**, 64-bit x86: `zelda3d-revamped-x86_64.AppImage`. Allow it to run (`chmod +x`) and
     start it. It needs FUSE, which most desktops have.
   - **macOS 26 or later**, Apple silicon: `zelda3d-revamped-macos-arm64.zip`. Unzip it and open
     `zelda3d-revamped.app`. Apple has not checked the app (it is not notarized), so macOS refuses it the first
     time: then open System Settings, Privacy & Security, scroll down to Security and choose Open Anyway.
   - **Android 10 or later**, 64-bit ARM: `zelda3d-revamped-arm64.apk`. Open it on the phone or tablet and allow the browser or
     file app to install it. The games are played by touch or with a gamepad. A newer version is installed the same way,
     over the old one.
2. The title screen shows a box with question marks for a game it has no dump of. Press A or Enter on it, or click
   it, and choose the folder that holds your dumps; folders inside it are looked through too. One game is enough. To check a dump first, compare its CRC32, taken of the whole
   decrypted `.3ds` or `.cci` file:
   - Ocarina of Time 3D (USA): `2AC8AA30`
   - Majora's Mask 3D (USA) (Rev 1): `391E9FBE`

   A trimmed or otherwise different file of the same edition has another CRC32 and still works.

   Two other USA editions do not work, and the app says so: Ocarina of Time 3D (USA) (Rev 1), `A689A053`, and
   Majora's Mask 3D (USA) without a revision, `C6BFC23E`. Dumps from other regions do not work either.
3. Pick a game. The first time, the app sets it up.

A newer version of the app is announced on its title screen; Options, System, Updates installs it. The check can be
turned off there.

To start a game directly from a launcher such as Playnite, add `--play mm3d` for Majora's Mask or `--play oot3d` for Ocarina of
Time to the app's command line. Quitting the game then closes the app.

The download holds no game data and no one else's mods. A texture pack is optional: put your own in
the same folder as your dumps, or a folder inside it, as downloaded or unpacked. If you add it later, choose the folder
again in the options.

## Showcase

Captured from the app with each game's 4K texture pack.

| Ocarina of Time 3D | Majora's Mask 3D |
|---|---|
| ![Link in Kokiri Forest, the items on the screen's buttons](docs/screenshots/oot3d-kokiri-forest.webp) | ![Link in South Clock Town, the items on the screen's buttons](docs/screenshots/mm3d-clock-town.webp) |
| ![The Items page: the inventory, the chosen item and the buttons it can go on](docs/screenshots/oot3d-items.webp) | ![The Masks page: the masks, the chosen one and the buttons it can go on](docs/screenshots/mm3d-masks.webp) |
| ![The Songs page: each song's notes, and the chosen one on a staff](docs/screenshots/oot3d-songs.webp) | ![The Map page: Termina with the town's own map in its corner](docs/screenshots/mm3d-map.webp) |

*In play, and the pause menus: one set of tabs in both games. The files shown have everything unlocked.*

![The title picker: a glowing, turning ocarina for the chosen game, Majora's mask in grey beside it](docs/screenshots/title-picker.webp)

*The title picker shows each game's own item.*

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
- **Ocarina by voice.** With the ocarina out, hum or whistle a song Link has learned and it plays, in any
  key. "Ocarina: hum or whistle songs" under Controls, off by default; the sound is never kept or sent.
- **Songs from the song list.** On the ocarina's song list, A or a click on the song shown plays it.
- **Cutscene skip.** Start ends a skippable cutscene in the frame it is pressed, landing where
  watching it to the end would: the same flags, items, time and music.
- **Scene skip.** Start in a scene the game holds Link in (a chest's opening, a door, a switch's
  look at what it opens) runs the rest of it inside one frame: the item held up with its text,
  or Link through the door, free.
- **Stepped stairs.** Painted ramps become stone steps with curb walls, or painted 3D steps where
  the texture is themed, in three sizes; the collision follows the steps.
- **One screen.** The game on a single screen, with the touch screen's map in the HUD.
- **One set of pause menus** in both games: items, gear, songs and map as tabs on one screen, for a pad, the
  keyboard or the mouse; quest items in Ocarina of Time 3D, masks and the notebook in Majora's Mask 3D.
  **Pause menu style** makes them the turning room of four pages the Nintendo 64 games had.
- **More item buttons.** Eleven slots on a pad, eight on the keyboard, the D-pad with an item on each arm among them; a song can have
  a button too, and Link plays it for you.
- **Fast-forward.** Two, three or four times the speed for the slow parts, with T, LB and the left stick's click, or a button on the
  touch screen.
- **PC controls.** Keyboard, mouse and gamepads, with the buttons of the one in use shown; the mouse turns the
  camera and aims, both sticks aim, and the right stick turns the camera.
- **Quick Text and autosave** after each scene change, each optional.
- **Title picker.** Both games side by side; each game's options on X. Go back to it from a game at any time.
- **Setup from your own dumps.** The app builds each game's set from your own dumps; a texture pack is optional.

## Your files

Your games' dumps are read where they are, on any drive; nothing is copied from them but what a set needs
(about 200 MB a game). Settings, saves and the sets are in `%APPDATA%\z3d` on Windows and in
`~/.local/share/z3d` on Linux and macOS.

"Saves and settings" in the options (X on the title screen, System) keeps them in a folder of your choice, and moves
what is there.

To keep everything beside the program instead (portable, or on another drive), make an empty folder named `user`
next to `zelda3d-revamped.exe` before the first start. If you have played already, copy the contents of
`%APPDATA%\z3d` into it and your saves and games come along. The Linux folder package does the same; an AppImage
and the macOS app cannot.

## How it works

The app is built on the core of the Azahar emulator and adds this project's own patches to the games.
Setting a game up builds its modded files on your computer from your own dump.

Built with AI assistance (Claude and other LLMs).
