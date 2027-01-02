# z3d app

The user asked for an app, not a libretro harness: it runs Azahar's core (the libretro core is
not required) without Qt, and everything draws through Vulkan.

## What it owns
`app/` builds `z3d`, a frontend of Azahar's core linked in directly (no Qt, no libretro), Vulkan
only. It links the core's shared library, so it is GPL-2.0-or-later as linked. Two modes:

- Windowed (`z3dmods play [game]`): an SDL3 window on the player's session, sound, keyboard,
  gamepads and the mouse as the touch screen. Without a game it opens the title picker
  (`plans/title-stage.md`): each game's item from the player's dump, the Ocarina of Time and
  Majora's Mask, the selected game's turning over its title, the other's still, grey and unnamed;
  left/right on the pad or keyboard, or a click on its side, select, and a click on a game does no more; A, Start or a click on
  Play in the hint line picks it and the game loads. X opens the selected
  game's options. F10, or "Choose another game" in a game's options (System), shuts it down and returns to the
  picker. Closing the window quits, and so do "Quit" at the end of the options' System tab, and Esc or B on the picker (0165). While a game plays, the log has a `pacing` line every 10 s
  (`Player`, the fields of the `pacing` command below).
- `--hidden` (the tools): the window is never mapped, there is no sound and no pacing, and custom
  textures load before the frame that needs them (asynchronous loading falls behind an unpaced run); the game
  runs frame by frame from stdin lines, one reply line each (`ok [value]` or `err <reason>`):

| Command | Does |
|---|---|
| `run <frames>` | runs frames with the held pad and keeps the last one for `shot` |
| `input <hex>` / `stick <x> <y>` / `cstick <x> <y>` | held buttons (bits in `Settings::NativeButton` order), circle pad and C-stick (signed 16-bit, y down); the app's own pages over a game read the buttons too |
| `device <pad\|keyboard\|touch>` | which device the held input stands for; the HUD's prompts follow it |
| `gyro <x> <y> <z>` | the 3DS turning from now on, degrees a second of the game's time on the core's axes (x left along the D-pad, y out of the touch screen, z up along the D-pad) |
| `mouse <dx> <dy>` | the mouse moved by that many counts (x right, y down) for the aim or the camera, as a window's mouse motion does; an error while the mouse is the stylus |
| `r <va> <size>` / `w <va> <hex>` | guest memory of the running process: code, `.data`, `.bss`, heap; `w` drops translated code, so code writes take effect |
| `savestate <file>` / `loadstate <file>` | the core's own states |
| `shot <file>` | the last frame of the last `run` as PNG, in the set's layout at the render scale |
| `watch <va> <size>` / `hits` / `unwatch` | guest CPU writes to a range, `address:size:value:pc:lr` |
| `interp off\|census\|probe\|on\|leakcheck\|report` | frame interpolation (docs/plans/replay-interpolation.md): census reports the draw section's pages, SVCs (number, site and the caller's return address), GX requests and host time each tick; probe also replays it at t = 1 and compares its memory and its command list's requests and PICA lists with the real run's; on replays it at t = 0.5 with the tracks blended and shows the in-between on the vblank before the tick's frame; leakcheck is on with the rasterizer cache's state (surfaces with their contents read back, dirty regions, cached pages, texture cubes) and FCRAM and VRAM compared before and after each replay, reported as `leak_checked`, `leaking` and the leaks by kind (`src/replay_leak_check`) |
| `pace on\|off` / `pacing` | frames in real time (the core's frame limit) or as fast as they run (the tools' default); the emulated vblanks, the game's frame submissions (its logic ticks) and the presents to the window (`flips`, and those that showed an in-between) a second of real time since the last `pacing`, ticks a vblank and a flip, how many flips came more than 1.5 (`late_flips`) and 2 vblanks (`very_late_flips`) after the one before and the longest wait, the same as the window system took the images (`late_shown` …), and real time over emulated time. Each very late flip is a line in `z3d_core.log` that says what the time went to |
| `touch <x> <y>` / `touch off` | the stylus held at a pixel of the 320x240 touch screen, or lifted; past its edges (below 0 too) is beside, above or below the page in a wider or taller picture |
| `option <id> <value>` | sets a game option and writes the patch's block (Options below) |
| `patch on` / `patch off` / `textures on` / `textures off` | swaps the running game's mods (Hotswap below) |

Flags (`src/app_config.hpp`): `--user`, then either `--rom` with `--textures` and `--options <json>`, or `--kit <folder>`,
`--font <ttf>` and `--assets <folder>` for the picker (never `--hidden`), which `--roms` and `--mods` tell the player's folders;
with neither it is a package's app and finds those beside itself (`src/package_files`); `--title`, `--app-id`, `--resolution`, `--hidden`,
`--dump-textures` (the core writes every texture without a replacement as PNG under
`<user>/Azahar/dump/textures/<title id>/`; `z3dmods run ... --harness --dump-textures`),
`--record <dir>` (the window's play: every present's top screen, in-betweens included, as
`<dir>/<index>.png`, written on threads of their own by `src/frame_recorder`; `z3dmods inputtest
interp-textures` and `interp-textures-mm3d` record File 1's scene loading with the window's
asynchronous custom textures, at render scale 1 so the writes keep up; at a higher scale the frames pile up, and
ending the app waits for them until the signal's grace is over. The HUD is drawn at the window's size, so in a picture
smaller than the window it is larger than a player sees it),
`--microphone <file>` (the tests' microphone: raw mono 32-bit float sound at 48000 Hz),
`--window <width>x<height>` (a hidden window's size in pixels, to see a picture shape: `2560x1080`, `1024x768`,
`632x1364`; without it the window is the top screen's 400x240 at the render scale).
`tools/z3dmods/app.py` derives a game's from its set. `play.py` passes the picker the checkout's kit
(`build/kit`), dumps and downloads, and the font `app/fonts/OpenSans-Bold.ttf` (Open Sans Bold under the
SIL Open Font License 1.1).

Setup (`app/setup/`, [plans/setup-in-app.md](plans/setup-in-app.md)):
- `SetInstall` (`src/set_install`) asks for a game's set when the options manifest is missing from the
  user folder, or when its `"inputs"` is not the kit's (a set made by another package,
  plans/packed-app.md), and makes it on a thread of its own. Until a wanted set is made the picker
  keeps that game on default options and does not read its manifest, which an older package may have
  written in another format. The picker shows the setup's stage under the game's turning item until it
  ends, then boots the game; when it fails the reason stands there, and A asks for another folder when
  the dump was refused, else tries again. A window closed
  meanwhile ends the setup at its next piece of work, the last set as it was.
- `--set-up <game>` with `--kit` and `--user` makes the set without a window, a line a stage
  (`z3dmods install`).
- The picker is the first run too (plan 0152). A game whose dump is not known is a turning box with question
  marks (`TitleItem`'s other constructor), and A or a click on it asks for the player's one folder, of dumps and
  texture packs alike (plan 0131), in the system's own folder window (`FolderSetup`, `src/folder_setup`; plan
  0129). Where the system has none, setup-ui's list opens
  instead: the folders of one place as rows with its files listed under them; Up
  and Down pick a row, A or Enter opens it, B or Backspace goes to the parent, X, Start or Space takes the folder shown, a
  click opens a row, Y or Escape gives up. A name too long for its line loses its middle. A folder
  without the dump is refused under the game. One that has it is taken beside the dumps known already, and the
  picker opens again with the game's own item. `setup::PlayerFiles` keeps the
  answers in `<user>/folders.json`.
- The options' System page "Dumps that work" lists each game's edition with the CRC32 of its
  whole decrypted dump, for the player to compare; the app never computes it, and judges a dump by its title
  and its code's SHA-256 (`setup/install/dump`), so a trimmed file plays too. The CRC32s are `dumps` in
  `sets/<game>.json`; the README and `recomplauncher.json` repeat them, and a package is refused when either
  differs (`tools/z3dmods/launcher_file.py`).
- On Android it is the system's folder picker instead (`src/chosen_folders`), and the
  folder is known by a `content://chosen/` path that only the setup's `player_storage` and the core
  open. There a texture pack counts only as an archive file; one the
  player has already unpacked into a folder need not work.
- A computer can hand an Android device its dumps with nothing to tap (plan 0130): `android_port.py set-up --serial <s>
  --package <id> --apk <apk> --file <name>.3ds=<dump>` for each, with `--start --seconds 600`. At its start the app
  moves the dumps of games it has none of into `<user>/dumps` (`src/handed_dumps_android`), sets those games up by itself, and
  only then removes `handed/`, on which the tool closes it. What went wrong is told to the tool, and shown on the picker. A dump folder the player chose is left alone.
- On Android the options' Auto resolution is 4x, the launch's `--resolution` (`AppFiles.java`).
- The options' rows scroll to keep the selected one above the footer. Display ends with
  "Fullscreen" (`WindowMode`, `<user>/window.json`, on unless the player turned it off), the
  same switch F11 and Alt+Enter flip anywhere in the window.
- The options' System category, "Games folder", asks for the folder again: given up it stays, and another choice makes
  the sets again and opens the picker again on the library. The row shows the folder set now under the rows, which
  `<tools> folders --user <user> --kept roms|mods` prints. "Saves and settings", where the place is the player's to
  choose, moves them (`setup_ui::DataPlace`) with the app starting itself again. A game without a dump has the
  options that are no game's own: Fullscreen and System.
- The options' System category, "Updates", opened from the picker alone (`AppUpdate`, `src/app_update`, on
  the shared `self-update`): its first row says what is known of a newer version and what A does (check, update,
  restart), the text under the rows what is new in it, and the second row turns the check at the start off
  (`<user>/updates.json`; at most one a day). The picker says at its top when a version is out. An update asked
  for restarts the app when it is ready while the page is open; else the row offers it. Only a package replaces
  itself (`Z3D_RELEASE_BUILD`), and one a launcher started has no such row. `main` begins with
  `self_update::startup()` and ends with `finish()`; a new version is kept once the window has read its events
  60 times (`GameWindow::pump`), else the old one comes back. The player's data is never part of a
  package, also when it is `user/` in the package's folder.

Where the player's data is (`players_data`, `restart`; `setup_ui::DataPlace`): `user/` beside the program, the
folder the player chose, or their data folder. They choose on the screen that asks for the dumps (its button,
Tab, Y), in the same folder window; the choice is recorded, the app starts itself again and moves the data before it opens anything. A
chosen folder that is not there is asked about in a message box.

Windowed input (`pad_input`, plans/pc-controls-hud.md for the layout): the patch tells the app
which table the game wants through the slot link (`slot_link`, `"link"` in `z3d-options.json`,
laid out by `tools/z3dmods/slot_link.py`), and `PadInput` reads the host through it:
- By name (menus, the ocarina, text, a game without a patch): a pad's buttons are the 3DS
  buttons of the same names, LT and RT are L and R, LB and RB are ZL and ZR, the right stick the
  C-stick; the keys are `name` in `z3d --keys` (R is ZR, the ocarina's song list) and `note`, the ocarina's five
  notes on 1 to 5 from the lowest (its `away` is what puts the ocarina away). Our OoT3D patch gives the
  ocarina the pad's A and B exchanged, so `PadInput` exchanges the keys' there first (`ocarinaSwaps`); the
  right and middle mouse buttons are R and L, as the shield's and the target's are in play.
- Play: verbs on fixed buttons, each pressing the 3DS buttons the bound game reads for it
  (`kGames`), and the eleven item slots, which go to the patch as bits of the link's `held`, not
  as 3DS buttons. LB (Shift on the keyboard) is the chord: held, A, B, X and Y are slots 8 to 11
  and Menu is Pause.
- Assign (a game's own item screen, an item, mask or song taken on the
  single-screen menus): the play table with the left mouse button left as the stylus (the right one is still
  the shield's R, OoT3D's next item-screen page); Menu and Backspace leave the screen
  (`GameVerbs::leave`).
- Menu (the single-screen menus with nothing taken, MM3D's map, notebook and Gear screens): a pad's buttons by name, as in By name;
  the keys are `pause` in `z3d --keys`: Q and E the tabs, Space confirms, Backspace, Tab or M goes
  back, Enter saves in OoT3D and closes in MM3D, X is the tab's second action, the arrows and WASD
  move, 1 to 8 put the cursor's item or song on their slots. The mouse is the
  stylus. The menus show the keyboard's eight slots (1 to 8) and, with the pad, the chord's four
  as well.
The left mouse button on the bottom screen is the stylus where it shows. `z3d --keys` prints
every key and mouse binding, a `<table>\t<name>\t<key>` line each; the tools read their keys
from it (`tools/z3dmods/app_keys.py`). In the window F10 returns to the picker, F5
reads the patch again, F6 takes it out or puts it back, F7 switches the textures, F11 or
Alt+Enter switches fullscreen.
T, LB with the left stick's click, or on touch the "2x" button switches fast-forward (`FastForward`,
docs/plans/0192-fast-forward.md) on and off in a game: the core's frame limit goes to the option's speed, the sound is
stretched so that it keeps its pitch, and the in-betweens stop, as the game's own ticks then fill the screen. The speed shows
at the top while it is on. It holds only while `Player::run` runs, so the app's screens over a game are not in it, and it goes
on after them. An area's load lifts the limit on its own (`liftPacing`).
Esc or the pad's View (without LB) in a game holds it for its options (`OptionsMenu` on the menu
canvas, the picker's X screen); Esc or View go back, as B or X does from its categories, and the
same game plays on. `main.cpp`'s
`play` owns the game's screens, HUD and helpers around the running emulator and makes them again
when an option changes the resolution or textures. `Player::run` starts only once no key
or button the game reads is still held from the screen before, so the key that closed a screen
never reaches the game. Enter is the game's Start (Pause in play), LB with View its Select (the
map in play); Alt with a key is the window's alone.
B on the keyboard in a game holds it for a bug report (`BugReportScreen`): the shared RmlUi form
(`shared/bug-report`'s `bug_report::Form`, on `RmlHost`: RmlUi's own SDL_Renderer and SDL platform
backends on the menu canvas's renderer) shows the picture as it was with a one-line summary and
what the player did. The keyboard is the form's alone (Backspace edits; Escape cancels;
Ctrl+Enter saves); a pad's Start saves and its B cancels (`PadInput::padMenu`). The state is
written on a worker while the form is up and attached when it saves. The report is a `lucent::bug_report` folder under
`<user>/bug-reports/<stamp>-<summary>/`: `report.json` and `README.md` (the words, the run's facts:
game, title id, set inputs, patch and textures on or off, every option, frames run, window and
frame sizes, platform), `screens.png`, `state.state` (the emulator's state at that frame, which
the harness's `loadstate:` takes by path) and the core's `z3d_core.log`. A cancelled report leaves
nothing; a draft left by a crash is pruned at the next report. The game plays on from the same
frame. The input test `report` checks both ways.
`PadInput::lastDevice()` is the device a button or key was last pressed on; the HUD's prompts
and the menus' hints follow it.

Mouse aim (`mouse_aim`, plans/pc-controls-hud.md): while the game's view is first person and
follows the gyroscope (the first-person look, an aimed bow or Slingshot; both `PLAYER_LOOK_*`
flags of the decomp's `docs/motion.md`), `MouseAim` asks the window for the mouse
(`GameWindow::captureMouse`: SDL's relative mode, the pointer hidden and held, the stylus
lifted) and turns the 3DS by its motion, so a count turns the view 0.05 degrees
(`kDegreesPerCount`) times the game's "Mouse sensitivity" (`PadInput::mouseScale`, Options) on
both axes; when the look ends, the game shuts down or the window is
hidden, the mouse is the stylus again. How it is exact:
- The core asks our motion device for every HID gyroscope sample
  (`Input::MotionDevice::TakeGyroscopeSample`, Core 7) and takes it as it is; `PadInput`'s device
  answers with `PadState::gyro` plus its `GyroSource`, which is the `MouseAim` of the running game.
- Once a frame `MouseAim` reads the game through the addresses the install writes into
  `z3d-options.json` as `"aim"` (`patch/<game>/aim.toml`, the decomp's names) and keeps the SDK
  reader integrating samples as they are: zero play, zero drift and the accelerometer's revise
  off, the drift radius negative (no averaging of like samples), the bias 0 and the calibration
  scale 1. The app writes these through `gMotionState.reader` rather than a patch: our device
  exists only in the app, so it holds with the patch out, after a `loadstate` and a hotswap,
  and standalone Azahar with a real gyroscope keeps the game's own filters.
- Mouse counts become degrees the 3DS still has to turn: view degrees divided by the game's own
  `yawScale` and `pitchScale` (2.1 and 1.46). Each HID sample turns it around one axis only, the one with more to turn, its
  x (pitch) or world up (yaw, from the pitch fed so far; read back from the reader's matrix
  whenever no sample has turned it for 32 samples), 6 degrees at most, in whole units of the
  gyroscope with the remainder carried: nothing is lost or doubled, and a mouse faster than 600
  degrees of the 3DS a second is finished over the next samples.
- At a limit of the look (the view is held while the 3DS turns on) motion further past it is
  dropped, and once the game has read every sample the 3DS comes back to the limit, so the way
  back starts at once.
- An item aimed (`stateFlags1` has the decomp's `PLAYER_STATE1_ITEM_AIMED`, read through
  `"aim"`'s `state_flags` and `item_aimed`; clear in the plain look) makes `PadInput` send the
  left mouse button and RT to what took the item out, whose own button fires it (OoT3D on the
  press, MM3D's bow when let go): the slot pressed last, or the sword button when it was pressed after
  any slot (Deku Link's bubble, Zora Link's fins; `z3dmods inputtest bubble-mm3d`, `fins-mm3d`). The games' R does not fire
  (`pol-fire-oot2`, `pol-fire-mm2`). In the plain look and the rest of play the left button is
  the sword. Seen in a window with real mouse clicks (`z3dmods inputtest fire`, `fire-mm3d`):
  the sword swings, slot 1 aims the Slingshot or the bow, two clicks take the count from 20 to
  18, E puts it away and the click swings the sword again.
- An item in hand is taken up and put down by mouse (0163). `"aim"`'s `held_action`, `aims_first`, `aims_last` and
  `aims_too` tell `MouseAim` that Link holds one that aims; `PadInput::readRightMouse` then makes the right button press
  its slot for 0.1 s, and the action button as it is let go after more than 0.25 s; a shorter click leaves the aim up. In
  any first-person view the right button and Esc press the action button, which leaves it with the item in hand, once: a
  view that stays (a gallery's) gives Esc its options again. C, and the right button while targeting, are the shield.
  Ocarina's boomerang (`aims_too`) is aimed while its slot is held: the app holds it, and the left button lets it go.
- At 2x sensitivity (`z3dmods inputtest aim-fast`, `camera-fast`) half of `aim`'s and
  `camera`'s travel shows their frames.
- In Master Quest the game mirrors the 3DS's yaw as it mirrors the world, so right stays right on
  the screen; the limits are read with the same sign (`"aim"`'s `mirrored`).
- The game reads the 3DS early in a tick and moves the look later in it. Only a view that stays
  behind the 3DS for more than three shown frames is held at a limit (`kLookLag`): judged at once,
  a steady turn was taken for one and dropped every other tick.
- Not covered: a look that starts without the first-person draw.

Seen: on the harness (`mouse:<dx>,<dy>`), MM3D at South Clock Town's owl statue (`aim-mm5`) and
OoT3D inside the Deku Tree (`aim-oot3`), first person and with the bow or Slingshot aimed: 400
counts right turn `focus.rot` 19.995 and 19.990 degrees for 20, 800 left 39.974 to 39.985 for
40, 300 down 14.996 for 15, 600 either way while pitched 15 degrees up or down 29.965 to 29.998
for 30 with the pitch within 0.005, and a diagonal of 437 by 211 counts 21.846 and 10.547 for
21.85 and 10.55; `focus.rot` counts in steps of 0.0055 degrees and cuts. 2000 counts down stop
at the limit, 76.9 degrees, and 100 up after a pause come back 4.999. In a window with real
mouse motion (`z3dmods inputtest aim`, `aim-mm3d`): the first-person key logs "mouse aim: camera
took 0 by 0 counts", the same four moves show the same views as the harness frames, and leaving
first person logs "mouse camera: aim took 1600 by 600 counts", the travel the test sent.

The ocarina by voice (`ocarina_listener`, docs/plans/0105-ocarina-by-voice.md): with "Ocarina: hum or
whistle songs" on (`ocarina_microphone`, both games, off by default) the app opens the system's
default microphone while the patch says the ocarina takes notes (the link block's
`learned_songs`), and closes it when it no longer does. The sound is dropped once heard and is
kept nowhere. A learned song that is hummed, whistled or played on an instrument, in any key, goes
to the patch as `heard_song`, which plays it note by note, so the game recognises it itself.
MM3D's Song of Time has to be hit more closely, as it ends the three days without a question. A
silent run opens no microphone. `z3dmods inputtest hum` and `hum-mm3d` hum Epona's Song from a
file; `app/tests/hear_song_check.py` tries the recogniser alone.

Stick aim (`stick_aim`, `MouseAim::turnBySticks`): in the same look both of the pad's sticks turn
the 3DS too, added to each other and to the mouse. A stick turns the view up to 120 degrees a
second with the square of its push past a dead zone of 0.12, the same on both axes (5 degrees a
second at 0.31 of the way, 37 at 0.61); the mouse sensitivity is not in it. How it is even:
- The game takes the 3DS's turn once a tick and a tick holds three HID samples or four, so a rate
  per sample would be uneven by a quarter. Each time the reader's history index moves (`"aim"`'s
  `history_index`: the game has just read) the turn for the frames since is handed over whole.
- The game's circle pad is centred meanwhile (`CirclePadUse::Aimed`): off centre it takes a new
  base for the look every tick and drops what the 3DS turned, the mouse's motion with it.
- "First person and aiming" (`first_person_invert`, both games, Controls, Camera) turns X, Y or both
  around for the sticks and for a finger's drag, which is the touch player's right stick; the free
  camera's own options do the same for it. The mouse keeps its way in both, as a pad's gyroscope
  that a launcher turns into a mouse comes through it, and the gyroscope has "Gyro: invert up and
  down".
- Where the gyroscope is out of the look (the MM3D states of `look_by_pad`; the patches hold both
  games' Motion Controls on) the game's circle pad reads the stronger of the two sticks on each axis
  (`CirclePadUse::Both`), so the right stick aims at the game's own rate.
- Under a menu, and outside the look, both sticks are the game's: the right one is the camera, and
  OoT3D's target flicks are as they were.
`z3dmods inputtest aim-stick` and `aim-stick-mm3d` turn the look and an aimed item by each stick with
every present recorded, and fail when the view does not turn, turns unevenly or the item in hand
shakes against it (`steps.txt` has each present's step). `aim-turns` and `aim-turns-mm3d` turn an aimed
item fast with the mouse, up, down and round, and fail on any present that shows the item or the arm
otherwise than the presents beside it (`odd.txt`).

Gyro aim (`gyro_aim`, `gyro_turn`; "Gyro aiming", "Gyro sensitivity" and "Gyro: invert up and down" under
Controls, Gyro, on by default at 1x): in the same look the view also turns by the angle the pad was turned,
added to the mouse and the sticks. Not in the rest of play, under a menu or a text, nor where the game's own motion
aiming is off (OoT3D).
- `GyroAim` holds the gyroscopes. It switches the motion sensors of every pad that has them on while a game plays
  (`MouseAim`'s life) with the option on, and off otherwise. The pad last pressed aims. A phone or
  tablet (Android) aims by its own gyroscope while the hands are on the screen, or on a pad that has none; its axes are
  turned with the display (`onScreen`).
- `GyroTurn` multiplies each sample by the time since the one before on the sensor's own clock
  (`sensor_timestamp`), so how late or in what clumps the loop reads the events changes nothing. A gap over
  0.1 seconds counts as none. `MouseAim` hands the sum to the 3DS each time the game has just read it, as the
  sticks' turn, so that every tick gets its own; the look's limits hold as for the mouse.
- Up and down are the pad's pitch. Left and right are its turn about the way up, which the accelerometer gives, so
  a pad turns the view the same lying flat, leant or upright, and tilting a leant one turns it too ("player space").
- Lying still for a second (no axis reading more than 0.6 degrees a second apart, none past 4) sets the bias
  that is taken off every sample; it is learnt during play, before anything is aimed. Under 0.5 degrees a second is a
  still hand, over 1.5 counts whole. Nothing else is filtered, so nothing lags.
- Steam: with Steam Input on (always in the Steam Deck's Game Mode) the app sees Steam's virtual pad, which may have no
  gyroscope. Set the gyroscope to "Mouse" or "Joystick" in the game's Steam controller settings: the mouse and stick aim
  above take it. With Steam Input off, SDL reads the Deck's and other pads' gyroscopes itself.
- `z3dmods inputtest aim-gyro` and `aim-gyro-mm3d` do it with a virtual pad that has motion sensors and a bias: six
  seconds still leave the view where it was; 20 degrees right held flat, 20 right leant by 45 and 15 down each show
  the view the mouse's same angle shows, and turning back shows the first again (`views.txt`: pixels apart); a pan is
  even from present to present (`steps.txt`).

Mouse camera (`mouse_aim`, plans/pc-controls-hud.md): in the rest of play (the pad table in
`Play` mode, a patch whose link block has `look`) the mouse is held the same way and its motion,
0.05 degrees a count times the sensitivity with the remainder carried, is added to the link block's `look` (right,
down, binary angles; `SlotLink::look`, clamped to int16). The patch takes it once a frame and
writes 0 (`patch/common/mouse_look.hpp`): OoT3D's free camera (`free_camera.cpp`) adds it to
its orbit's yaw and pitch in that tick, nothing eased, mirrored in Master Quest, wherever the game
runs Link's follow camera (`Camera_Normal1`, `Normal2`, `Jump1`, `Unique1`), C-stick or not; MM3D turns the game's own
C-stick camera (`mouse_camera.cpp`, the decomp's `docs/camera.md`). A turn no camera takes
within a frame is dropped. The log names each change of the mouse's job, "mouse <job>: <old job>
took <x> by <y> counts" (aim, camera or stylus). In the item screens and menus the mouse is the
stylus.

SIGTERM and SIGINT (`term_signal`): the window's loop gets SDL's quit event and ends as when
the window is closed. A loop that cannot take it is ended with the process three seconds later:
with its compositor gone the picker's present waits in the driver for a swapchain image
(`vkAcquireNextImage`, no timeout and no way to cancel), where it used to stay until `kill -9`.
Seen (`scratch/ctl/sigterm.py picker`: Gamescope killed, then SIGTERM): the log reads "signal 15:
the window's loop did not end, ending the process" and the process is gone.

The picker and its menus do not read the 3DS pad: `PadInput::menu()` (`MenuPad`) is the host's
buttons by their names on an Xbox pad (A, B, X, Y, Start, the D-pad and the left stick) and the
keys that stand for them (`menu` in `z3d --keys`), taken before any game's table, so a menu
button is the same whichever game was played last. Their hint lines are drawn by
`MenuCanvas::hints` from `PadInput::menuPrompt` and `GameWindow::menuPrompt` with
`prompt_art`'s glyphs and caps, the set of the last device; the picker needs `--assets` for them.

## Options
Each game has its own options, opened with X on its picker tile or Esc in play (`options_menu`):
drawn like the single-screen pause menus (their panel, tabs and cursor from
`tools/z3dmods/menu_atlas.py`, in the game's text typeface: `"font"` in the library, `--menu-font` for
a direct launch, a file beside `--font`). The categories are the header's tabs (Gameplay, Controls,
Display, Sound, and System when the picker has the tools, which holds the row that asks for the folders
again, Setup above), the chosen one's rows are under them. Options that belong together are a
submenu, a row that opens their page: an `[[option]]`'s `group`, or the app's own (`game_options.cpp`);
one alone in its group is listed itself. LB and RB, or Q and E, change the tab; Up and
Down pick a row, A, Left or Right change it (A or Right opens a submenu); B or X goes back a page,
and from a tab leaves. The mouse picks a tab or a row, and
changes the row the cursor is on.
`GameOptions` owns the options; each has the category it is listed under:

- The patch's switches come from the manifest the install writes beside the set,
  `load/mods/<title id>/z3d-options.json` (`tools/z3dmods/options.py`, from
  `patch/<game>/options.toml`): the guest address of the patch's options block and each switch's
  id, label, category and default, one byte each in order; one with `choices` holds the index of
  one of its labels. `--options` and the library's `"options"` name it relative to the user folder.
- MM3D's own options are such switches: L-Targeting, Free camera, First-person camera, Swimming and
  Volume, each byte the game's own value. The game keeps them in the loaded file (decomp
  docs/ui.md "Options"); the patch holds the file's at the player's choices every play frame and
  applies the volume as the game's Options screen does, and holds the Circle Pad Pro in use and
  motion on, which the port needs and the menu leaves out (`patch/mm3d/common_options.cpp`).
- An `[[option]]` with `pad` instead of `field` is the app's: `mouse_scale`, with `scales` (its
  choices, "0.25x" to "4x"), multiplies the mouse's degrees a count for the aim and the camera;
  `gyro_aim`, `gyro_scale` (view degrees per degree turned) and `gyro_invert` are the gyroscope's.
- An `[[option]]` with `app` is an app switch read by the owner it names:
  `frame_interpolation` ("Frame interpolation", OoT3D, on by default) has `Player` turn the
  game's in-betweens on (`FrameInterpolation::Mode::On`, docs/plans/replay-interpolation.md) for
  as long as it plays, and off when it returns to the picker. The tools are not affected: a
  `--hidden` run turns interpolation on only with `interp on`. `ocarina_microphone` is
  `OcarinaListener`'s (above).
- An `[[option]]` with `layers` picks Off or one of its folders of replacement game files beside
  the set's `romfs/` (`load/mods/<title id>/<folder>/`, each written by the install), by label;
  `default` names the label it starts on. The picked folder goes in the core's
  `Settings::values.romfs_layers` and the core stacks it over `romfs/` when the game loads (both
  games' `stair_steps`: stone or painted stepped stairs in three sizes). The manifest leaves the option out
  unless the install wrote all its folders. Standalone Azahar never loads a layer.
- An `[[option]]` with `hidden = true` keeps its switch and its code but is offered to nobody: the
  options do not list it, and a value stored before it was hidden is ignored (`GameOptions`).
  `--option` still sets it for a run. Both games' `menu_layout` ("Pause menus") is hidden, on
  "Single screen"; taking the line out offers the games' own pause screens again.
- The options are those a PC game would have: display, sound, controls, language, extras and saves. The emulator's own
  (recompiler, accuracy, sync, caches, threads) are the app's to choose (`core_settings`), never rows; a machine that seems
  to need one is a fault to fix. The rule for all the ports, 2026-12-29.
- The app's own rows follow, under Display: the resolution (`GameSetup::resolution`, the
  core's `resolution_factor`: Auto is the launch's `--resolution`, which a shown window leaves out
  so the core scales the top screen's drawn size over 400x240, rounded up; 1x to 10x are fixed;
  the rasterizer cache rebuilds its surfaces on the next frame), the HUD's size and opacity when the set has a
  HUD (`GameOptions::hudLook`, read by `Hud` every frame: size grows each element about the top
  screen's corner nearest its middle, so each corner's group stays put; opacity multiplies every
  quad's), and the texture pack when the set has one.
- "Fast-forward speed" (`fast_forward`, under Gameplay, both games, `GameOptions::fastForward`): Off, 2x (the default), 3x or
  4x. Off takes the action and its touch button away.
- "Picture shape" (`picture_shape`, in Display's picture submenu, `GameOptions::fillsScreen`) is "Fill the screen" or
  "Original (5:3)", offered when the set's patch can draw other shapes (its manifest's `"link"` has `view`).
  `ScreenView` (`src/screen_view`) tells the patch the window's shape and what cutouts cover, and shows the
  picture in the shape the patch says it drew ([plans/0114](plans/0114-picture-as-wide-as-the-screen.md)).
- OoT3D's "3D grass" (`grass`, Display, World) shows our lawn or the game's own grass cards. The setup moves the cards
  into a mesh entry of their own in each room (`grass::withCardsApart`), and the patch draws that or the lawn's marker
  (`patch/oot3d/lawn_grass.cpp`), so it changes at once. MM3D has no added grass.
- "Button icons" (`ButtonIcons`, `src/button_icons`), under Controls: Automatic, Xbox or PlayStation, one choice for
  both games, kept in `<user>/button_icons.json`. Automatic follows the pad last pressed (SDL's PS3, PS4 and PS5
  kinds are PlayStation, every other pad is Xbox); Steam's own pad always says Xbox, which the choice is for.
  `PadInput::inUse` gives the device and the pad's art to everything that draws a prompt. It changes in play at once.
- "Language" (`Language`, `src/language`) heads System, on the picker and over a game: English, Français or Español for
  both games, kept in `<user>/language.json`. Until it is chosen it is the first of the computer's languages the games
  have, else English. The console reports it to a game (`Emulator`, the core's CFG module in memory; the player's NAND is
  not written); a game asks only as it boots, so a game under way boots again ("The same play over a boot"). A `--hidden` run keeps the console's own
  (`--language`). Our menus' texts follow it (`patch/<game>/menu_text.toml`); the app's own screens are English.
- Choices are kept per game in `<user>/options/<rom name>.json`. The tools (`--hidden`) keep none
  and run every game on its defaults; a run changes one with the `option` command
  (`option:<id>,<value>` step), or before boot with `--option <id>=<value>`
  (`z3dmods run ... --harness --option stair_steps=0`), which is the only way for one that takes
  effect at boot (a layer, the textures). There is no screen layout to choose: the window shows the top screen alone ("One screen" below).
- At boot the app applies layout and textures through `applyGameSettings` and writes the block once
  the game is loaded; `loadstate` writes it again, since a state carries the block of the run that
  made it. A state also carries the game files that run had open: a layer stays as it was when
  the state was made, and a state from before an install that changed those files stops the game
  on its next scene load.
- Over a running game (Esc) the patch's switches are written into its block when the menu
  closes and take effect on the next frame; the resolution and textures make the game's
  screens again; a layer or the language boots the game again, at the same place.

### The same play over a boot

What a game reads only as it boots (the language, a layer's files) changes in play all the same, with nothing to
restart (`kept_play`, `play` and `bootAndPlay` in `main.cpp`):

1. The menu closes on a changed boot option. The app asks the patch to keep the play (`Keep`, one of the link's
   `debug_ask`), again every 20 frames until it can. It cannot in what the Debug menu refuses too (a cutscene, a text
   box, a scene change), nor in a boss's room, OoT3D's collapsing castle, a running timer or while the card is written:
   a boot there would start the fight or the count over, so the game plays on in the old language until Link is free.
2. The patch (`patch/<game>/kept_play.cpp`) hands over the file as a save now would write it (`kept_file`, `kept_size`)
   and where Link stands with what only the scene remembers (`kept_place`). The player's card is not written.
3. The app boots the game out of sight, silent and unpaced (`UnseenBoot`). From the title the patch is given both back
   (`Return`), loads the file as file select does and starts Link at that place. It takes about two seconds on a PC; the
   last picture stays meanwhile, then the scene fades in from a moment of black.

On the title or file select there is no play to keep, and the game only boots again. What a scene holds beyond its
flags is as on entering it: broken pots stand again, enemies are back. `inputtest boot-options` and
`boot-options-mm3d` change both options in play.

Adding a switch: an `[[option]]` with its category, and its group when others belong with it, in `patch/<game>/options.toml`, then read `options().<field>` from
the generated `options.hpp` in the feature; the menu, the manifest and the stored file follow.

## Debug
The options' last category, Debug, is in every build (`debug_tools`, `options_menu`):

- **Warp** opens a page of areas (Overworld, Towns, Dungeons, Boss rooms, Interiors) and each a
  page of places; A on a place closes the menu and the game takes Link there by its own scene
  change, as a door does: the patch writes the play state's next entrance and starts the
  transition (OoT3D `nextEntranceIndex`, MM3D `nextEntrance`; the harness's `warp:` does the
  same). The places are `patch/<game>/debug.toml`, each an entrance index named by the place;
  the install checks every one against the game's own entrance table in the player's code.bin
  (OoT3D `gEntranceTable`, the scene by its decomp `SCENE_` name; MM3D `gSceneEntranceTable`,
  the scene by the game's own name, "Z2_00KEIKOKU", decomp docs/save.md "Entrances") and refuses
  the install when one leads elsewhere (`tools/z3dmods/debug_places.py`). They go in the
  manifest's "debug".
- **Refill** fills the hearts, magic and wallet to what the file holds (the wallet's capacity from
  the game's upgrade table).
- **Time**, Left and Right among the times in `debug.toml` (OoT3D 6:00, 12:00, 18:00, 0:00; MM3D
  those on each of the three days), A sets it: the patch writes the clock (and MM3D's day), the
  night flag and, in OoT3D, `skyboxTime`, which the sky and the scene's lights follow and a scene
  entered again keeps, then enters the scene again by the same scene change.
- **Save state** and **Load state**: one emulator state a game, `<user>/states/<rom name>.state`,
  with a sidecar saying when and the set's inputs digest (`set_inputs.py`); one made by another
  install of the set is not loaded (see "Options" on what a state carries). The core refuses a
  state made by a core of another revision, and a core built without its git revision
  (`UNKNOWN`) refuses every state.
- The patch asks nothing of the game but in plain play. Each play update it writes in the link
  block (`debug_state`) whether it can: a loaded file, no cutscene, no scene change, no text box
  or screen over the HUD, Link up and not held by a door, a chest or the game's own cutscene mode
  (MM3D: the main touch screen up too). The menu reads it when A is pressed and, when not, says
  why under the rows ("Not now: the scene is changing") and asks nothing; an ask that finds the
  game out of plain play anyway is dropped by the patch, not kept (`patch/<game>/debug_tools.cpp`,
  link fields `debug_ask`, `debug_value`). So no warp starts from the title, file select, a
  cutscene, a fade, a text box, the pause screens, a door or a death, where writing the entrance
  would race the game's own change or leave a cutscene's state behind.
- Not offered: Child and adult. The game's own age change swaps the equipment, the C buttons'
  items and Link's model with it (the N64's `Inventory_SwapAgeEquipment`, not yet named in our
  decomp), which writing the age alone leaves wrong; the Temple of Time warp is the way there.
- The tools reach the same through the REPL, and load a file from the title by the game's own
  file select code: `debug file <0..2>`, `debug state`, `debug warp <entrance>`, `debug refill`,
  `debug time <clock> <day>` (hex; the harness's `debug(...)`).

## Achievements

`patch/<game>/achievements.toml` is a game's one list (docs/plans/0109-achievements.md); `games.py` checks it and
resolves its conditions into the manifest's "achievements". `Achievements` reads them once a frame:

- Nothing is watched outside play (`playing`): the title, the file select, the attract scenes.
- One is earned when all of its `when` turns true in play. What already holds when play starts, or right after
  the Debug menu gave something or loaded a state, is kept as had earlier (`at` 0); it can still be earned later.
- One earned after the Debug menu was used is casual, until the app starts again. Earning it without replaces that.
- `AchievementBook` holds the lists of the games the app can play now and keeps what was earned in
  `<user>/achievements/<game>.json`, for all of a game's files together. The lists are the kit's.
- The HUD tells of one earned for five seconds: its title and the game's own art for it (`art`, an icon of the set).
- openSU shows them itself: started with `OPENSU_ACHIEVEMENTS_FILE`, the app writes the whole list there at the start
  and at each one earned (`unlocked` 0 for one had earlier), with the set's icons as pictures, and draws no notice.
- RecompLauncher is told by its own library, `RecompLauncher` around the pinned RecompAchievements: each one earned by
  its id, each had earlier as such, a file loaded, casual play. Started by it, the app draws no notice either; started
  without it, every call does nothing. `z3dmods achievements <out>` writes the list it takes, both games in one, since
  its catalogue has one entry for the app; the list says `events` and `3ds`. Its `number`s never change and are never used again.

The options' System category holds their page, on the picker and over a game: each one's art and title, faded until it
is earned, when it was earned, and what the selected one asks for. Left and right go six rows on.

An ending's own are read from its scene and cutscene (`PlayState.sceneNum` with the save context's cutscene or scene
layer), since neither game saves after it.

`z3dmods achievementtest <game>` proves the list: in play it writes each one's conditions false, then true, has the
game save, and loads that file in a second run with nothing earned; then it starts the ending as the last boss does.
Both runs talk to `stand_in_launcher.py`, which listens as RecompLauncher does.

## Started by a launcher
RecompLauncher installs a release, asks for the player's dumps and starts the app; the tracked
`recomplauncher.json` tells it how, and lies at the top of every download and in the AppImage
(`tools/z3dmods/launcher_file.py`). On Linux it runs the unpacked AppImage's `AppRun`, without `APPIMAGE`.

- `--play <oot3d|mm3d>` goes straight into that game, without the picker; its set is made first, on
  the picker's screen, when it is missing; with no dump known the picker asks first. Leaving the game ends the app.
  `--title <oot3d|mm3d>` alone does the same: openSU lists the two games by the entry's `X-OpenSU-Games`
  (`tools/z3dmods/shortcut.py`) and starts each that way.
- `--oot3d <file>` and `--mm3d <file>` hand over a dump, wherever it lies. It is checked against its set
  and kept in `folders.json` ("dumps"), so each game knows the other's. A flag and its value may be one argument
  (`--oot3d=<file>`), which is how the launcher leaves out what the player did not pick.
- `--prepare` makes the set of each dump handed over, without a window: `progress <0..1> <text>`
  lines, `wrong-input <game> <why>` for a wrong dump, `progress 1 Already built` when there is
  nothing to do. Another `--mods` folder than the last makes the sets again.
- `RECOMPLAUNCHER_DATA` is the user folder of a package's app, before `user/` beside it and the player's
  data folder, and nothing is written outside it; the core's shaders go in its `cache/`. Mods are
  unpacked in its `unpacked/`. The options are kept as `options/<game>.json` there, not under the
  dump's name, since the launcher writes the same file.
- A game with no save in that folder starts from a copy of the one in the app's ordinary user
  folder, `user/` beside the program first (`src/saves_copy`). It is done before anything else runs, `--set-up` and
  `--prepare` too. The copy is made whole beside its place, then renamed; a save that is there is never
  touched, nor are the originals. When it fails the app ends with status 4 and plays nothing: a new save would keep
  the player's own out.
- `RECOMPLAUNCHER_MODE=bigpicture` opens full screen, whatever `window.json` says, without changing it.
- `RECOMPLAUNCHER_PAD` is not read: the pad itself says whose pictures the prompts start with ("Button icons").
- Status 3 is a dump that is not the one a set is made from. The launcher has words for 3 and 4.
- The ids and order in `recomplauncher.json` (`games`, `inputs`, `saves`, `settings`) stay as they are for good: installs, saves
  and picks follow them. A new one goes at the end, a setting at the end of its game's. A setting writes a choice's number, so an
  option's choices only grow at the end too; the package is refused when they differ.

## Hotswap
`ModSwap` changes a running game's mods without a reboot, between two frames:

- The patch: `patch on` writes the set's `code.ips` as it is on disk now, so a patch rebuilt by
  `z3dmods install` replaces the running one; `patch off` puts the game's own code back. It
  builds the code image the way the core's loader does (the loader's unpatched code, the set's
  `code.bin` included, padded to the process image, then the core's own IPS reader), writes only
  the bytes either patch changes below the patch's own pages, writes those pages whole (they
  start at the options block, and their `.bss` starts over), and clears the CPU's translated
  code. The options are applied again afterwards.
- The textures: `textures on|off`, F7 and the option "Texture pack" turn the player's pack on and off (the core's
  `custom_texture_pack`: the files under `pack/` in the game's textures folder); the app's own images, beside it, are always
  used. A pack copied into that folder by hand is taken in by the next setup, which the title screen then offers
  (`app/setup/install/copied_pack.hpp`, issue 0162). The core's cache is dropped and refilled from the next frame. The core lists a pack's files once, so a pack changed on disk
  still needs a reboot.
- In the window: F5 reads the patch again, F6 takes it out or puts it back, F7 turns the textures
  off or on. Run steps: `patch:<on|off>`, `textures:<on|off>`.
- A patch that keeps state in the game's own data is swapped as it stands. The item slots'
  block counts the patch's updates (`beat`); one that has not moved for 30 frames is dead to
  `SlotLink`: no slots on the HUD and the pad by name (`ctl-hold3`: the ocarina leaves the
  D-pad's ring with `patch:off` and is back with `patch:on`).
- Not swapped: the code under the patch (`code.bin`, `exheader.bin`), `romfs/` and its layers, which the game
  reads as it loads.

Seen on the chord patch before the slots (`mm-swap1`, South Clock Town's owl statue): `patch
off` and 0x317000 reads the game's own instruction; `patch on` and the hook is back and the
statue still saves.
In the window
(`z3dmods inputtest hotswap`, real F7, F6 and F5 keys): the log names each swap ("patch out: 4112
bytes written", "patch in") and the Lost Woods cutscene plays on through them.

## One screen
The window shows the top screen alone, in every game (`game_screens`; plans/single-screen-overrides.md).
Every screen of a game is drawn by the game on the top screen through the patch's overrides; the
app composites nothing of the touch screen. The core's custom layout puts the touch screen in a
rectangle of the top screen, drawn fully transparent (`custom_second_layer_opacity` 0), only so
touches land there: a click on the top screen touches the touch-screen pixel under it, and a click
beside the rectangle in its rows its nearest column (`screenTouch`).

A mode is that rectangle (`touch`, none for no touches) and whether our HUD is up (`hud`). A game
without a table keeps `kCentredTouch`: the touch screen's 320x240 under the top screen's middle,
where OoT3D's touch pass is drawn. A game's table, `patch/<game>/screens.toml`, names a mode for
each of its touch screens (and one for while its HUD visibility hides that screen); MM3D's:

- `play` (the main touch screen): no touches, under our own HUD (`hud = true`; "HUD" below);
- `top_only` (the game blanks the touch screen, or its HUD visibility hides the main one: an
  area's title card, a cutscene): no touches;
- `touch_menus` (outside play: boot, the title, file select; Items, Masks, Gear, the map, the
  Bombers' Notebook), where the patch has the game draw those touch menus across
  the top screen (`patch/mm3d/top_touch_screen.cpp`, `file_start_page.cpp`, `item_screens.cpp`,
  `gear_screen.cpp`, `map_screen.cpp`, `notebook_screen.cpp`). Its `touch`
  rectangle is the whole top screen: the game hit-tests touches where it draws them and the patch
  spreads the stylus's 320 columns back over the top screen's 400.

The install writes the table into `z3d-options.json` as `"screens"`, with the address of the
game's pointer to the touch screen that is up, the table of play's screens and the HUD visibility
word (from the decomp, `tools/z3dmods/games.py`). `GameScreens` reads the game after every frame
and hands the mode to `GameWindow::showScreen`, which writes the core's custom layout
(`placeScreens`) and maps the mouse through it.

## HUD
`hud` is the play HUD's one owner, for every game (plans/pc-controls-hud.md). It knows element
kinds, not games: `hearts` (a row of hearts filled by a health value), `meter` (a bar filled by a
value), `counter` (a piece of the game's art and a number) and `button` (a round glass frame, the
item's icon and count, and the pad's glyph). A game is `patch/<game>/hud.toml`: each element's
kind, its rectangle on the top screen's 400x240 and the guest memory it reads, written as a sum
of the decomp's names (`at = ["gCommonData", "CommonData.save", ...]`); the install resolves the
sums and writes them into `z3d-options.json` as `"hud"`. A value can sit behind a guest pointer
(`through`) or be a bit field (`mask`, then `shift`), and an element is drawn only while its
`when` conditions hold (a value in `least` to `most`, or `equals` one value or any of a list, or not `differs`).
Elements with `assign = true` are drawn while a screen that assigns slots is up, unless the patch
draws the slots itself there (`slots_drawn` in the slot link: MM3D's single-screen tabs and the
song list a slot opens).

Art comes from two places. Frames, the meter and the pad's glyphs are port-assets' SVGs
(`--assets <port-assets copy>`: `sets/hud`, `sets/gamepad-xbox360`, `sets/gamepad-playstation`, the key typeface), which
`hud_atlas` rasterizes at the size they are drawn at in the window, once per window size.
Item icons, the rupee, the key and the hearts are the game's own art, the texture pack's copy
when it has one: the install cuts them into `<mods>/z3d-hud-icons/` (`hud_icons.py`), an item's
icon as `<item id>.png` by the game's table of a frame per item (`[icons]` in `hud.toml`; where
the game has no table an item's frame is its id, OoT3D) and a named piece as `<name>.png` by its
rectangle in the HUD's sheet (`[art]`), and the A button's words as
`word_<language>_<action number>.png`, each a cell of the game's word sheet in each system
language the title offers (`[words]`, the CFG module's language number; the pack's copy where it
has one, so French is the game's own pixels enlarged). The manifest's `"words"` lists those
languages; `Hud` shows the console's (`Emulator::systemLanguage`), or the first for another one.
Seen on the harness with `--language` (`pol-word-oot-fr`, `-es`: "Voir" and "Mirar" in Link's
house; `pol-word-mm-fr2`, `pol-word-mm-es`: the same at South Clock Town's owl statue, "Check"
in English, `pol-word-mm-en`). At startup `Hud` reads
every piece the elements name (the SVGs, and every file of the installed folder) and refuses to
start with the file's name when one is missing or unreadable; an item without an icon is an empty
button. Everything lands in one RGBA atlas, and `Hud` gives the
core that image and a list of quads every frame (`Settings::values.overlay_image`,
`overlay_quads`). It reads the game after every frame through `Emulator::read`, and draws only
while the game's mode is play's (`hud = true` in `screens.toml`), or, for a game without
a table of its screens, while every condition of `hud.toml`'s `show` holds.

Lettering is port-assets' outline typeface sized by its capitals' height, with a dark outline,
cut to its ink and placed by its baseline. A number is one piece of lettering. An item's count
sits on a solid dark plate that hangs off the ring's bottom, centred: it starts where the icon
ends, so it covers none of the icon, and the ring's rim never shows between its digits
(`hud-mmcount3`, `hud-mmcount5`: 5, 30 and 100), green once it is as many as the game holds of
the item (`ammo_full`: the capacity of its upgrade at the save's level, read from the game's
`gUpgradeMasks`, `gUpgradeShifts` and `gUpgradeCapacities`, or a fixed `most`). `hearts` picks one of the game's five hearts (empty,
a quarter, half, three quarters, full) by the N64's thresholds. The same kind draws OoT3D's
carrots: a row of a fixed `full` (six), each the whole or the spent carrot of the game's sheet
by the boosts left, beside the hearts while the game's own status layout is the mounted one
(decomp/oot3d `docs/hud.md`, "Mounted"; `hud-carrots`: six on Epona, four whole and two spent
after two boosts, none on foot). A `counter` can read one entry
of an array (`index`), pick its art by a `tier` (MM3D's wallet picks the gem) and turn green at
a `limit` (the game's table by tier, `gUpgradeCapacities` in both games).

A `prompt` with `looks` is the game's icon for a verb with the verb's glyph at its corner: the
first look whose `when` holds is drawn, dim while `dim` reads nonzero. OoT3D's View is one (R3,
F): Navi while she calls, the camera in first person and where the scene has two fixed cameras,
else the eye, dim while the game takes no press (decomp/oot3d `docs/hud.md`, "The view icon";
`hud-view`). MM3D's is one too: the camera in first person and in the pictograph box's view,
else the eye (decomp/mm3d `docs/hud.md`, "The view icon"; `mmview`); while Tatl calls it is the
fairy of her prompt, and the button answers her (`patch/mm3d/tatl_call.cpp`; the same doc,
"Tatl's call"), her prompt over the hearts being hidden. A value `of = "player"`
is read off the player actor.

The buttons are the same in both games: the pad's diamond and RB's ring beside Y top right,
a big D-pad under the hearts and magic with a slot on each arm (a `panel`, and buttons without a
`frame`). A shows the game's own word for its action under it (`label`, the action's
number: OoT3D's `gTopHud.doAction`, MM3D's `PlayState.aButtonDoAction`; MM3D's patch hides the
game's own A button, `patch/mm3d/base_hud.cpp`), X the sword (the item the game has on its B
button, with its count where it has one: the bow and its arrows while Link rides; in a minigame
the item the game lends with the shots left, `lent` in `hud.toml`, first entry whose `when`
holds, by OoT3D's `TopHud.bButtonMode`; `hud-gallery`: the slingshot with 15, then 13), and Y, B, RB and the D-pad's
four arms their slots' items from `SlotLink`, a note for a slot with a song (an item dim while the game takes none: by the status of the
game's button it is on, or, on none, while the game has every item button of `status_lanes`
disabled; `hud-mounted`: dim on Epona and in Link's house), and a gold arc over
the rim of a slot that plays only once held (`charge`). While the chord is held
the diamond shows slots 8 to 11. A ring whose two pages draw differently turns over like a card
when the chord is pressed or let go: the ring, its icon, its count and A's word squash to no
height and back over 10 frames shown (167 ms), the page swapping at the middle, while its prompt
stays whole so it reads throughout; a ring whose pages look alike does not move. The turn steps
by `GameWindow::framesShown`, toward the chord's state, so a quick re-press turns back from
where it is; the input never waits on it. Seen on the harness in both games at 2x and 4x, press,
release and a 3-frame re-press (`txt-flip-oot2b`, `txt-flip-oot4b`, `txt-flip-mm2b`,
`txt-flip-mm4b`: X with the sword and A with Check turn, empty Y and B stay). Each ring's prompt is what `PadInput::slotPrompt` or
`verbPrompt` says presses it, drawn by `prompt_art`: the pad's glyph, or with the keyboard last
used the key's cap (the mouse's button for the sword). While a screen assigns slots (`PadMode::
Assign`) all eleven stand down the right edge under the title bar, ringed as in play. The keyboard has no chord: it has a layout of its
own (an element's `device`), its number keys 1 to 8 slots 1 to 8, and the four slots behind LB are
the pad's alone. The game's own text prompts follow the same
device. OoT3D's patch picks them itself from the prompt sheet (`patch/oot3d/prompts.hpp`, `sets/hud/oot3d-prompts.json`,
plan 0132): each prompt has four cells, the Xbox pad's, the keyboard's, touch's and the PlayStation pad's, and the link's
`pad_art` tells which pad's. For MM3D, each frame `Hud` selects the texture pack's `keyboard`, `touch` or `playstation`
variant, or none for an Xbox pad, where the setup put the text's prompt sheet with those (`app/setup/imaging/hud.hpp`).

### Touch
A finger makes Touch the last device (`HostDevice::Touch`), a pad, key or mouse button takes it
back; there is no setting. The first touch only brings the controls up. `touch_controls` keeps the
contacts (Lucent's `touch::Router`: each belongs to what it began on until it lifts) and lets them
all go at a switch of device, a pause, a menu and when the window loses focus. SDL makes no mouse
events of fingers and no fingers of the mouse, so a touch acts once; menus get a finger as a tap from
`GameWindow` itself.
- In play an element with `device = "touch"` is a button drawn and pressed at its `touch` place
  (`touch_places`): from a side of the safe area and a row of the top screen, in
  density-independent points, a group shrinking as a whole where it has too little room. It shows the
  slot's item, the action's word or its `mark` (port-assets `touch-controls`); an empty slot is not
  there. The left half's free area is a stick about the point the thumb lands on; a drag on the
  right half's turns the camera or the aim. Target and shield are held.
- While text is up a tap anywhere is A and the left side still steers a choice. Elsewhere the whole
  window is the stylus. Outside play (`outside = true`: titles, cutscenes) confirm, back and skip
  stand there for five seconds after a touch.
- A text's answers are buttons of the app's while touch is used, and the text box draws its text without them
  and without their cursor (`patch/*/text_answer.cpp`; issue 0204).
- Menus' footers and tabs are pressed themselves and name no button; the texture pack's `touch`
  variant draws the games' own prompts without pad letters.
- On a screen that assigns slots, a tap on a slot puts the selected item there. On MM3D's own Items
  and Masks screens a tap on a cell moves the cursor to it (`patch/mm3d/item_menu.cpp`), where the
  game's own would lift the item.
- The ocarina's screen is the app's in both games (`ocarina_screen`, docs/plans/0189-the-ocarinas-screen-is-ours.md):
  five note buttons (on the instrument's picture, on the ocarina's holes as they lie on a pad; under the thumbs on touch while a text is up), what puts the ocarina away, the song
  list, the picture of the instrument in hand at the foot and, over it while notes are played freely, a staff of the
  last ones. The picture is the one the game's own page had, put together by the setup (`[[picture]]` and `instrument` in
  `patch/<game>/hud.toml`, `hud_icons.cpp`): each form's own in MM3D, the one painting there is in OoT3D. A lesson has the
  game's text box at the foot, with the game's staff in it, and the buttons go above it or beside it. The list opens with R, RB or its
  button: A, a click or a tap plays a song, B goes
  back to the notes. The left mouse button presses what a finger would (`GameWindow::setPointerPresses`), and the game
  gets nothing of what is held while the list is up. The game stays on its page that takes notes; the patch draws
  nothing of it, gives it no touches, and tells the app through the link block whether the ocarina is away, played
  freely, asked for a song or only heard (`ocarina`), the notes sounding, the learned songs and where the song table is;
  the app asks for a song played (`heard_song`). On touch every note is a plain one in
  its colour, here and on both Songs pages, for no button plays it (`patch/common/note_colours.hpp`).

Seen in a window with real pad and key events at 1280x720 and 854x480 (`z3dmods inputtest
slots`, `slots-small`, `slots-mm3d`, `slots-mm3d-small`; crops by `scratch/ctl/crops.py`): the
rings fill as slots are assigned in the item screen, counts fall as the items are used, LB held
moves slots 8 to 11 onto the diamond, a key turns every glyph into its cap, and the song's note
sits on D-Up. Earlier, on the diamond alone (`hud-ootlook3`, `hud-mmlook3`): the pack's hearts
with a quarter heart, the pack's rupee, "Check" under A, MM3D's blue gem and a green 200 with
the second wallet (`hud-mmart3`), OoT3D's key counter in the Forest Temple and the pause screen
hiding the HUD (`mm-oothud3`).
Live state, both games at scale 3, items given to the file and then equipped in the game's own
item screen (`hud-ootlive3`: Slingshot and bombs in Kokiri Forest; `hud-mmlive3`: bow and bombs
at South Clock Town's owl statue): the buttons show them; a seed or arrow fired reads 29 of 30
and a bomb 19 of 20; the blast leaves two and a half hearts; the HUD is the same after the scene
change into a shop; buying there (Deku Seeds, Deku Nuts, 30 rupees) takes the counter from 50
to 20. The words under A are the game's art: Return while aiming, Drop with a bomb held, Grab
beside it, and at the counter Speak (MM3D) and Talk (OoT3D, `hud-ootcount3`). MM3D's own A ring
is gone and its clock stays. OoT3D's plates: `hud-ootcount3`.
With `heart_2.png` taken out of the installed folder the app does not start and logs "HUD art
is missing or unreadable: <the file>; install the game's set again" (`hud-mm-refuse`).
Not seen: real keys in a window on this layout. Our HUD stays up through a shop's text in both
games.

## Core
`SomeoneIsWorking/azahar`, branch `z3d-harness`, pinned in `tools/z3dmods/app.py`
(`AZAHAR_REVISION`): upstream tag 2126.2 (the player's standalone version) plus our commits.

1. `core`: a write observer on `MemorySystem`, called for writes that land on watchpoint pages (the
   pages the GDB stub already uses, which have no host pointer, so JIT writes reach the slow path).
2. `cmake`: `AZAHAR_CORE_PACKAGE` (`src/core_package/`), which installs the core as one shared
   library, `libazahar_core.so` (the four core libraries and their static externals, built
   position-independent), its headers and those its public headers include, and a CMake package
   with the core's compile definitions: `find_package(AzaharCore CONFIG)`.
3. `rasterizer_cache`: `ValidateSurface` looks its surface up again after a custom texture upload.
   With `async_custom_loading` off (the tools) the upload runs inside it and replaces the surface,
   which can move the surface storage; the held reference then crashed the app (SIGSEGV in
   `boost::icl` under `ValidateSurface`), at boot or after a `loadstate`, on a set with a texture
   pack.
4. `renderer_vulkan`: a screenshot whose buffer the driver will not import as host memory is
   taken through the staging copy. `TryRenderScreenshotWithHostMemory` let that refusal throw
   (`vk::Device::allocateMemoryUnique: ErrorInvalidExternalHandle`), which ended a tool run now
   and then; radv refuses pages the kernel cannot pin, file-backed ones every time.
5. `renderer_vulkan`: `Settings::values.custom_bottom_pieces` (`Settings::ScreenPiece`): with the
   custom layout, the bottom screen is drawn as these pieces (a source rectangle of the screen at
   a destination rectangle of the window, corner radius, opacity) instead of whole. The present
   shaders compute each rectangle's coverage, which also carries the second layer's opacity.
6. `renderer_vulkan`: `Settings::values.overlay_image` (RGBA, uploaded when its generation
   changes) and `overlay_quads` (a rectangle of the image at a rectangle of the window), drawn
   after the screens as the present shaders' fourth texture. Tool screenshots include them.

7. `hid`: `Input::MotionDevice::TakeGyroscopeSample`. A motion device that overrides it is
   asked once per HID gyroscope sample and its rate is taken as it is, rounded to the HID's unit;
   every other device is read as before, its rate stretched by the host's last frame time
   (which made a tool's unpaced run feed a tenth of the rate, unevenly).
8. `custom_textures`: `Settings::values.custom_texture_variant`. A pack's files under
   `variants/<name>/` are a second set of replacements, by the same names and hashes, used over
   the pack's own while `<name>` is selected. A change drops only the cached textures some
   variant replaces (`RasterizerCache::UnregisterVariantSurfaces`); their next use uploads the
   selected image. `Settings::values.custom_texture_pack` turns the files under `pack/` on and off,
   dropping every cached surface; a selected variant comes before them, the others after.
9. `renderer_vulkan`: the lawn (`video_core/lawn.h`, `RasterizerInterface::SetLawn`, `LawnPass`).
   An accelerated draw that loads its first attribute from the scene's marker array is drawn once a
   tuft: its pipeline adds an instance binding (`LAWN_BINDING`, inputs 16 and 17) and gives the
   fixed attributes' binding stride 0, its vertex shader (`PicaVSConfigState::lawn`) places the
   position input on the tuft, sways and bends it (`lawn_clock`, `lawn_trail` in the VS uniforms)
   and multiplies the colour output by the tuft's. Cells around the eye are drawn in runs, fewer
   of the marker's blades the farther the cell. A device without 18 vertex inputs draws no lawn.
   At its end the pass logs `[perf] lawn blades` and `[perf] lawn draws`, per lawn draw.
10. `renderer_vulkan`: a display that is gone (the surface's calls fail as if memory ran out) ends
    presenting and calls the frontend's `EmuWindow::OnDisplayLost`, once, from the present thread; it
    was an uncaught `vk::OutOfHostMemoryError`. The app's window closes the app there. An image the
    compositor does not hand back within a second drops the frame, where some drivers wait for ever for
    one that is gone. The libraries on a dead connection end or hang the app by themselves:
    `app/src/display_loss.hpp` ends it quietly and successfully instead.
    A window that shows fewer images a second than are made leaves some out, and the emulation does not wait
    for it (0164).

11. `android`: the installed core on Android: it opens paths as they are, but a `content://` one through the
   class the app gives `AndroidUtils::InitJNI`, a new descriptor each time (the player's dump). A
   window's Vulkan surface exists only while the core presents on it. `ReleaseSwapchain` gives the
   window back and the next present takes it again, since an Android window admits one producer and
   the menus' SDL renderer is the other. A lost surface drops frames until `NotifySurfaceChanged`.

The checkout is named in `env-assets/local.json` as `"azahar_source"`; `app.py` refuses one that is
not at the pinned revision. `app.core` builds and installs the core once per revision and
toolchain into `<dependencies>/azahar-core/<revision>-clang/prefix` (`Config.dependencies`, build tree beside it), with
`AZAHAR_OPTIONS` (no Qt, SDL2, libretro, OpenGL, software renderer, OpenAL, tests or network
services). A newly built core removes the builds of revisions no longer in use (`core_store.py`: kept are those a
worktree pins or has a build tree configured with, and the last release's). `app.binary` then configures `app/` on its own into `build/app` with
`-DCMAKE_PREFIX_PATH=<prefix>` (Clang, Ninja); `build/app` holds only the app's and Lucent's
objects. Rebuild the app: `ninja -C build/app`.

## Data flow
- `main` composes: `applyCoreSettings` (settings and user path, before anything reads them),
  `CoreLog`, `PadInput` (the core's `z3d` input engine), `GameWindow` (the core's
  `EmuWindow`), `Emulator` (load, frames, memory, states, watches), `ModSwap`, then `Player` or
  `Repl`. With the picker: `GameLibrary` and a `GameOptions` per game, then per game `TitlePicker`
  (a `TitleItem` for each game, and its `OptionsMenu`), `applyGameSettings`,
  `GameWindow::boot` (title and the layout's window shape), the picked game's `Emulator`,
  `GameOptions::apply` and `Player`.
- Each `Emulator` owns a `Core::System` and makes it current (`System::MakeCurrent`, the fork)
  before it loads, steps, saves or shuts it down.
- The picker and its screens draw with an SDL renderer (Vulkan driver) and SDL3_ttf text on the
  game window (`MenuCanvas`). No core exists while the picker is open; over a
  running game the options borrow the window (`WindowLoan`: `Settings::values.present_to_window` off,
  so the core renders without presenting or holding a swapchain).
- Text on the canvas: SDL3_ttf flushes a font's glyphs, and the text engine's atlas of them, each
  time its size changes, so the canvas keeps a copy of the font per size (`MenuCanvas::font`), and
  a label (`MenuCanvas::label`: a line in a font and colour) is laid out once and kept while each
  frame draws it; `MenuCanvas::present` shows the frame and drops the labels and sizes it did not
  use. The options and the hints draw this way: a frame redraws but lays out and rasterizes
  nothing unchanged. The options log their cost when they close (`MenuMeter`): `[perf] options
  work` (the main thread's instructions retired a frame), `layouts`, `flushes` and `draws` a frame,
  in the `perf-units` form.
- A screen over a running game (options, bug report) holds a `WindowLoan` for as long as its
  canvas lives: presenting is off and the core's swapchain is released (`ReleaseWindow`, the
  fork) before the canvas's renderer makes its own. Wayland allows one presenter per surface
  (a second `wp_fifo_v1` is a protocol error that drops the connection). The game's next frame
  after the loan makes its swapchain again.
- Rendering: the core's own Vulkan renderer presents to the window's native surface (Wayland or
  X11, from SDL3's window properties). A frame ends when the renderer calls
  `GameWindow::PollEvents`, in the middle of a step of the core, which only counts it; the SDL events are pumped and the
  host pad read after that step (`GameWindow::pumpGame`, from `Emulator::runFrames`), where a state can be taken. `shot` frames
  come from the renderer's screenshot path (XRGB rows), requested before the last frame of a `run`.
- Debug channel: `Z3D_DEBUG_CHANNEL=<port>` has a game being played take the harness's commands (`app/src/repl.hpp`) over loopback HTTP, a command a
  line in a POST, run between two frames (`app/src/debug_channel.hpp`). On a phone it needs the testing package (`z3dmods package --android --debuggable`), which alone
  takes the variable: `adb shell am start -n <package>/.GameActivity --esa z3d.env Z3D_DEBUG_CHANNEL=8765`, `adb forward tcp:8765 tcp:8765`, then
  `curl --data-binary 'savestate <path>' http://127.0.0.1:8765/`. So a state is taken from a running game without leaving it.
- Sound: the core's own sink (cubeb) when windowed, the null sink, and no microphone, when hidden or with
  `Z3D_SILENT=1` (`AppConfig::silent`). The windowed loop is paced by the core's frame limiter at
  100% and vsync; hidden or with `Z3D_UNPACED=1` (`AppConfig::unpaced`) it runs unpaced: no limiter,
  no vsync, and custom textures load before the frame that needs them. A tool's run always sets
  `Z3D_SILENT` (`tools/z3dmods/silent_run.py`), and input tests set `Z3D_UNPACED` for the scenarios in `input_test.UNPACED`.
- Input: every 3DS button, both sticks and the motion device are `engine:z3d` devices on one
  shared pad state; touch is the window's `engine:emu_window`.
- User data: the core keeps it in `<user>/Azahar/` (its user path); `app.py` seeds it with copies
  of the player's `nand`, `sdmc` and `sysdata` and a link to the installed `load/` (mods, textures).
  The harness makes a fresh one per run under `scratch/harness/<name>/`, so the player's data is
  only read and a file made in one run is gone in the next; states live in
  `scratch/harness/states/<name>/`. The core loads only states its own revision saved, so a move of
  the core's pin needs them made again; OoT3D's interpolation states from file 1 of the player's
  copy: `wait:15 start wait:3 a wait:3 a wait:8 warp:0xEE wait:5 savestate:kf warp:0x165 wait:5
  savestate:fire warp:0xAD wait:5 savestate:alley loadstate:kf warp:0xDB wait:2 savestate:kak`.
  A state also holds the game's RomFS index from its boot: after an install changes the size of a
  file the game reads (a stairs layer's room or scene), loading an older state reads other files at
  stale offsets and the game faults (`ZAR_SetupZARInfo`, then an FS fatal error); make the state
  again from a boot. A state also keeps the current room's model in RAM, so a changed room file
  shows only after a warp into another scene and back.
  `z3dmods play` seeds `~/.local/share/zelda3d-revamped/` once and keeps
  it: the app's saves are its own, apart from standalone Azahar's. The core's log is
  `<user>/Azahar/log/z3d_core.log` and the app's is `z3d.log` beside it; the last run's are `*.last.log`. A run that did
  not end in order is named on the next start's title screen, with a report of it under `bug-reports` (`run_mark.*`).
- Applets: the core's default ones (the software keyboard enters the console's user name).
- A game the system ended in the background goes on where it was left (`suspended_game.*`, on `shared/game-suspend`; plan 0169). As the
  app is left (`SurfaceChange::Away`, sound and surface first, then `Left`) the game's whole state is written to
  `<user>/suspended/<game>.suspended`, between two steps of the core and straight through zstd, held in memory nowhere
  (`System::WriteState`, the fork). Coming back, quitting and going to the title screen remove it; an app the system closes while it is away
  keeps it. The next start loads it before the title screen is up, once: `.tried` lies beside it for as long as a load has not worked. It is
  removed, with the reason in the log (`[suspend] ... not gone on with, and removed`), when another build of the app or the core wrote it, when
  the set, the dump or the game's save changed since, when it is damaged, or when a start ended while it loaded it. No save is ever written
  from it. Only Android tells an app that it is left, so a computer writes none.

## Invariants
- One core per process (`Core::System` is a singleton).
- A state holds code memory: after `z3dmods install` rebuilds a patch, states made before it run
  the old patch. Make states in the same run that tests the patch.
- `loadstate` clears watches; set them again after it.
- Watch PC and LR are the running core's at the start of the translated block under the JIT; LR is
  stale there.

## Input tests
`z3dmods inputtest <scenario>` (`tools/z3dmods/input_test.py`) runs the windowed app as the player
starts it, in a headless Gamescope, and drives it with real platform events that reach this app
alone: keys and the mouse as XTest events on that Gamescope's X server, and the gamepad as an SDL
virtual pad inside the app (`src/test_pad`). No device is made on the machine, so no other
program sees the test's presses.
- `Z3D_TEST_PAD=1` in the app's environment (`AppConfig::testPad`, set by the test's session and
  never otherwise) opens a loopback `lucent::http::Server` on a free port, logged as
  `[pad] test pad: listening on port <n>`. Without it there is no channel and no test pad.
- `POST /attach` attaches the virtual pad: an Xbox 360 pad's IDs (045E:028E), or with `playstation=1` a
  DualSense's (054C:0CE6), SDL's gamepad
  buttons up to the D-pad and its six axes, so SDL's own virtual mapping applies and `PadInput`
  opens it like any pad (`[pad] test pad: attached`, then `[pad] opened`).
- `POST /button?name=<SDL button name>&down=0|1` and `POST /axis?name=<SDL axis name>&value=<-32768..32767>`
  hold its controls (SDL's names: `a`, `leftshoulder`, `dpup`, `leftx`, ...; y grows downward).
  The values reach the app at its next event pump, as a real pad's would, and the answer comes after it:
  a press shorter than a stall of the loop is still seen.
- `POST /attach?gyro=1` gives the pad a gyroscope and an accelerometer, and `POST /turn?x=<rate>&y=<rate>&z=<rate>&lean=<degrees>&ms=<time>`
  has them read a turn (thousandths of a degree a second about x right, y up, z to the player) with the far edge raised
  by `lean`, 250 samples a second; the answer comes when it is over. The samples' clock runs only in these.
- `POST /finger?id=<n>&phase=down|move|up|cancel&x=<0..100000>&y=<0..100000>` is a finger on the window
  (shares of it), needing no `/attach`. The log channel `touch-zones` (`LUCENT_DEBUG`, set by the
  test) names the touch buttons that are up and their middles, so `Fingers` presses them by name.
- `POST /app?away=1` and `away=0` push the events Android sends as the app is left and come back to; the answer comes when the app has
  dealt with them, so what it writes is on the disk (`Phone` in the test).
- `Gamepad` in the test attaches on first use and keeps `hold`, `button`, `dpad` and `stick`.
- Seen 2026-11-18: every scenario that uses the pad (oot3d, slots, slots-small, slots-mm3d,
  slots-mm3d-small, masks-mm3d, verbs-mm3d, gaps, notebook-mm3d, map-zoom-mm3d, menu-pad, picker,
  setup, setup-wrong-dump, setup-archive, setup-plain, first-run,
  first-run-appimage) passed with the pad's presses in its shots, while `/dev/input/by-id` and
  `/proc/bus/input/devices` listed no device that was not there before the run.

- `z3dmods updatetest linux|windows` (`tools/z3dmods/update_test.py`) builds two packages that take a test key alone
  (`build/package-test/`), serves the newer one on this machine, and updates the older one to it from the
  options; `--live <version> --old <package>` updates a downloaded release from the public page instead. It
  refuses a changed file of the player's. `Z3D_UPDATE_API` (`AppConfig::updateApi`) is the server's address.
- `z3dmods updatetest macos`, on a Mac, makes and serves the two packages and says how to start the older one; whoever is there
  presses Update.

## Checking it
`uv run --frozen z3dmods play` opens the picker (`play mm3d` one game); `z3dmods shortcut` adds the
`z3d` desktop shortcut (this machine only: `~/.local/share/applications` and `~/Desktop`), which
runs `z3dmods play` and so builds `build/app` only when no build exists. The window's app id
(`--app-id z3d`) is the shortcut's name, which is how the desktop finds its icon.

`z3dmods shortcut --host ally` builds the package (plans/packed-app.md, "The package") and installs
it on that machine instead (`tools/z3dmods/host_install.py`): `~/Games/z3d/` is the package, and
`user/` in it is the player's data, which stays: `folders.json` (the dumps in the host's
`~/ROM/3DS/`), the mod downloads in `user/mods/`, the sets its picker makes from them and the
app's saves (copied from here only when the host has none). `user/` without the sets and the
downloads is copied to `~/Games/z3d-backups/user-<time>.tar` first, of which the newest five stay. Its menu and Desktop entries
run the package's app. Re-run it after a change.

- First run, 2026-12-30, `z3dmods inputtest title-setup` (the app as built, on an empty data folder; `first-run` and
  `first-run-appimage` are the same on the packages): a box for each game; A opens setup-ui's list on the home folder (a
  test run has no folder window of the system's, `SDL_FILE_DIALOG_DRIVER=none`); an empty folder is refused under the
  game; one with OoT3D alone shows the ocarina beside MM3D's box; that box, clicked, refuses the same folder and takes
  another, and both games stand there. The options ask again: given up, the folder stays; one with mods alone is taken
  beside it. `title-setup-tall` looks at the boxes, a refusal and the options in a 720x1280 window.

- Picker, 2026-11-13, `z3dmods inputtest picker` (the installed shortcut's Exec line in a headless
  Gamescope, `Z3D_APP_DATA` on a fresh copy of the player's data): both icons and titles from the
  dumps; the E key boots OoT3D to its title, F10 returns; the pad's stick selects MM3D and its A
  boots it, the options' way back returns; a click on the OoT3D tile boots it again.
- Options, 2026-11-14, `z3dmods inputtest options-oot3d` (the shortcut's picker, real keys): X on
  the OoT3D tile opens its options with every row of the manifest; Down and A set Quick Text to
  Off, and File 1 boots. The test waits on the menus' own log lines (`[menu] picker: on <title>`,
  `options: row <id>`, `options: <id> = <choice>`), not on fixed times: five runs in a row took
  the same path. What the option does in game is shown on the harness (docs/plans/oot3d-qol.md).
- Ally install, 2026-11-13: the installed entry's Exec line in a hidden headless Gamescope there
  shows the picker with both games; the A key boots OoT3D to its 4K title screen.

- Verified 2026-11-13 on the core linked directly (Vulkan, RADV): hidden, the MM3D intro and its
  bottom screen read back at 400x480, a 20 MB savestate saved and loaded, 1260 frames for 21 s of
  steps; OoT3D single-screen at 400x240, Start reaching file select with the player's "Link" save,
  guest code and `gGameInfo` read. The unmapped Wayland window presents without stalling.
  Windowed from `z3dmods play mm3d` on the KWin Wayland session: the intro at 3x in a window titled
  "Majora's Mask 3D" with the z3d icon, custom textures loading, a running PipeWire stream named
  `z3d`, and a clean exit on SIGTERM.
- Input, 2026-11-13, `z3dmods inputtest <game>` (the windowed app as `z3dmods play` runs it, in a
  headless Gamescope on a fresh copy of the player's data; XTest keys and mouse on its X server, a
  uinput gamepad, since replaced by the test pad): OoT3D, keys reach file select and File 1, the arrow keys and then the pad's left
  stick each move Link on the single screen; MM3D, keys reach file select, a click on slot 2 of the
  bottom screen makes a file there, and Start on the opening narration lands in the Lost Woods.
  Shots in `scratch/input-test/<game>/`. The steps are timed in real time, so a slow boot can
  leave a step on the wrong screen; read the shots.

`uv run --frozen z3dmods run oot3d <name> --harness <steps...>` with the same steps as the standalone
runs, plus `savestate:<name>`, `loadstate:<name>`, `watch:<addr>,<size>`, `hits` and
`keydown:<button>`/`keyup:<button>` (held across steps) and `waitscript:<addr>[,<button>]`
(waits for that cutscene script, pressing the button meanwhile to advance text).
`--host <ssh host>` runs the app there (`tools/z3dmods/harness_host.py`): the binary, the libraries
the host lacks or that come from a build prefix, port-assets and the game's installed set go to
`agents/zelda3d-revamped/remote/<checkout folder>` in its home folder, one mirror per checkout so worktrees
working at once never run each other's build (the mod downloads are one shared copy beside them).
The dump is its own `ROM/3DS` file of the same name, and the user folder is seeded here and sent.
Paths in commands are the mirror's; the run folder (shots, recordings, the log) comes back when
the session ends.
Standalone runs (no `--harness`) also take `type:<text>`, which types into Azahar's software
keyboard dialog and presses Return.

- Verified 2026-11-12 (on the earlier libretro build): boot, title, file select and the player's save in Link's house with The One
  Screen HUD; from one state, the Kakariko skip and the watched run land where they do on standalone
  Azahar, and the save contexts differ only in `naviTimer` and the counter at +0x15B4; a watch on the
  day time (SaveContext+0x0C) reports one 2-byte write per game frame from 0x45DEA0.
- Not yet checked: the same state and inputs giving identical RAM twice; a watch on the cutscene
  frame counter (play+0x22B8) reported 4-byte float writes from 0x479084, not the counter's own
  increment, so heap watches need an interpreter run before they are trusted.
