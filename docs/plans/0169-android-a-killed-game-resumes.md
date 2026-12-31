---
id: 0169
title: "A game that was closed resumes where it was left: an Android kill, and openSU's Suspend game"
status: in progress
created: 2026-12-31
---

# A game that was closed resumes where it was left

Wished for every mobile port (2026-12-31; the `android` skill's last points): when Android has killed the app while it was away, opening it
again brings the player back to where they left, in both games, as if they had only been away. v0.19.0 does not wait for it.

The same feature serves openSU's Suspend game (decided 2026-12-31): openSU asks the running game to write down where it is and close,
and asks for it back at the next start. This app is to be the first real port with it.

## Where it stands (2026-12-31)
On branch `resume`, for Android's kill; shown on the PC in both games, not on Android.
- Built: the state written as the app is left and loaded by the next start before the title screen (`app/src/suspended_game.*`,
  docs/app.md), the event pump moved out of the core's step, Android's `onStop` waiting up to 4 s for the write.
- Shown with SIGKILL on the PC (`resume` and `resume-mm3d`, twice each) and the Ally (11 runs): back at the same moment on the title, in play, in the
  pause menu, in the app's options, from the middle of a save and from a boot for the language; a return without a kill goes on and removes the
  file, as leaving for the title screen does. One OoT3D run strayed into Kokiri Forest's scene and came back in its message box too; that the save
  itself reached the card is not checked. `resume-refused`: cut, changed, headerless, another version's, already tried and older than the save are
  each dropped with a line in the log, and a quit removes the state.
- Times, from the leave to the file on the disk: 354 to 581 ms on the busy PC, 254 to 941 ms on the Ally; 310 MB of state packed to 23 to 27 MB. To load it: 0.9 to 1.9 s
  and 0.6 to 1.1 s. The phone's are not measured.
- The first runs found a crash of the core that loading a state makes likely: a custom texture decoded after its surface was dropped got an
  image that was deleted before its first command was recorded. Fixed in the core (7ee76ee04): one crash in 11 resumed starts before, none in 91 after.
- One picture of Majora's Mask 3D a second after a start was black, before that fix; it has not come again and its cause was not found.
- The Android package builds from these commits; it has not been run anywhere.
- It needs commits that are only on this computer: the core's 7ee76ee04 (branch `resume` of the azahar checkout) and game-suspend's 9213b63
  (main: a damaged header is told of, `clear` removes a cut-off write).
- Left: a kill on Android, in an emulator or on the phone. openSU's Suspend game is not begun.

## What is there
- The core saves the whole machine to memory, compressed (`Emulator::saveState`), and loads it again. The Debug tab's states and bug
  reports use it, on every platform. So the full state can be kept, and nothing nearer has to be made up.
- `GameWindow::lifecycle` hears `SDL_EVENT_WILL_ENTER_BACKGROUND` in an event watch. It only notes that the app is away.

- openSU's side is its port SDK, `sdk/port` in its repo, README item 8: a `Port` with `suspend`, `resume` and `saves().suspend`, called inside
  `poll()` once a frame. The app does not use the SDK yet.

## To build
- The common part is a shared library, `shared/game-suspend`, made by openSU's session with this app as its first user (2026-12-31): the
  state file with its version and safe replacement, the start that goes on, clearing, Android's leave and openSU's link. This app hands
  it the core's state and takes it back; the points below say what the two do together. What the app needs of it was sent to openSU's
  session: the header read before a game boots, the state asked for later, a request the game loop answers, and a late "loaded" or "failed".
  Its a3290b2 (github.com/SomeoneIsWorking/game-suspend) has all of it, tested on the PC alone, not on Android or in a game. The core's
  state goes in as one stored part, `blockPart("core", 1, bytes, Packing::Stored)`; `sameWriter` compares our version string;
  `askLeave` and `endLeave` split a leave in two, another way than moving the polling (below).
- With openSU: `saves().suspend` is set while a game runs and its state can be taken; `suspend` writes the slot and the app closes after
  `poll()`; `resume`, in the first `poll()` of the next start, loads it. It refuses with a reason when it cannot,
  and keeps the file. The state loads only into a booted core, so the end of a load is told later, which the SDK is being changed to allow. The slot
  goes once a load worked and stays after a refusal; only openSU's `resume` loads it there, so a start without it starts as usual. The points below on when the slot is used and cleared are Android's,
  which is built after, on the same owner.
- On leaving, the running game's state goes to a slot of its own, `resume`, never a save file or the Debug tab's state: to a new file,
  flushed, then renamed over the old one, with a small file beside it naming the game, the core's revision and the set's inputs, as
  `DebugTools` writes them. It is on disk before the watch returns.
- As the app opens with a slot, it goes straight to that game, past the title selector, and loads the state once the game runs. It
  comes back paused in the app's menu if it was left there.
- A slot another core or set wrote, or one that does not load, is dropped with a line in the log, and the app starts as usual. The saves
  are untouched.
- Quitting from the app's menu, and going back to the title selector, clear the slot. A return without a kill leaves the running game as
  it is and clears the slot; the next leave writes a new one.
- A state that ends the app as it loads must not do so at every start: the slot is marked as tried before the load, and dropped if the
  mark is still there at the next start.

## To settle first
- openSU gives 20 s for the end of a suspend and 10 s more for the app to close; the SDK's side (`suspendDone`, `resumeDone`) is
  not on its main yet. When the state may be taken. `settle()` steps the game until its file access and draw section are done, up to 5 s, and the watch may run
  in the middle of a frame or on another thread, with the surface about to go. Leaving may have to ask the game loop for the state and
  wait for it, and stepping must draw nothing to the surface.
- How long it takes on the phone, state and writing apart, and its size there: the PC's bug reports hold states of 27 MB, compressed. If too long for the leave, the choices are lighter
  compression or a state taken shortly before.
- The window's events are polled inside the core's step: `RendererBase` calls `GameWindow::PollEvents` at the end of a frame, and the leave is
  heard there, on the game's own thread. No state can be taken in the middle of a step, so the polling moves out, to between steps.
- SDL's `nativePause` only queues the event (read in another project's copy of SDL; to be checked in the pinned one), so Android's call can
  return before the slot is written: the write has to start at once and be short.
- A game save written, or a save brought in, after the state was taken: the slot must not put the older one back.

## What is lost
- An update of the app that changes the core or the set ends the slot: the player starts from the last save in the game.
- A crash, or a kill while the app is in front, keeps nothing newer than the last leave; such a start does not use the slot.
- A whistle or a held button at the moment of leaving.

## Check
First on the PC, hidden and silent: the slot through the app's harness, then `tools.port_check --suspend` of openSU's repo against a copy of
the saves. Then on the phone:

Both games on the phone, when nobody is using it, on a copy of a save: in play, in a menu, in a cutscene, in a message and
while saving. Leave with Home, `adb shell am kill <package>`, open from the launcher, a picture before and after. Then once each: a slot
from another version, a damaged slot, a quit from the menu, and the player's saves compared before and after.
