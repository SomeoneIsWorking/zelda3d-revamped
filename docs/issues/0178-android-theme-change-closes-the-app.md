---
id: 0178
title: A change of wallpaper or theme colours on Android closes the app
status: open
symptom: "on Android the app ends by itself, without a crash, when the system's theme overlays change"
state_items: [S018]
tags: app,android
created: 2026-12-31
updated: 2026-12-31
---

# A change of wallpaper or theme colours on Android closes the app

Seen in the emulator (Android 15) with v0.20.1: the system changed its theme overlays shortly after it had booted, started the activity again
for the new configuration, and SDL's activity, on being destroyed, ended the process with `System.exit(0)`. A player who changes the wallpaper
or the theme's colours with a game open would lose what is not saved. Not tried on a phone.

To do, with the exact resume (plan 0169): the activity either takes that change without being started again, or leaves the process and the game be.
