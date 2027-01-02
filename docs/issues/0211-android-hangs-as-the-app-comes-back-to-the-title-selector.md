---
id: 0211
title: On Android the app can hang as it comes back to the front
status: open
symptom: Home and back on the title selector, then a black screen and "Zelda3D: Revamped isn't responding"
tags: [android, sdl, hang]
created: 2027-01-02
---
On the phone on 2027-01-02 at 14:43, a testing build of a2f4fa2: away 6 s on the title selector, back, and the app stood still.

Android's own report of the hang has two threads that wait for each other's lock:
- The activity's: `SDLActivity.onWindowFocusChanged`, `nativeFocusChanged`, then inside SDL's event code, for a lock.
- SDL's, where the app runs: `GameWindow::pump`, SDL's event pump, `SDL_OnApplicationDidEnterForeground`, then inside an event's watcher, for a lock.

Most likely the two locks are SDL's list of event watchers and its lock on the activity, each thread holding the one the other asks for. To be confirmed
with the names of libSDL's addresses in the report (`.so` offsets 0x1e29fc, 0x122698, 0x125178, 0xe903c, 0xbc45c, 0xc4e70, 0xbc3f8, 0x1a9d84).
Nothing of it is the title selector's, so a game in play can meet it as well. The fix belongs in the SDL fork.
