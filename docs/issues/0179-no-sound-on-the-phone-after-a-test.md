---
id: 0179
title: No sound on the phone when the app is opened from the recent apps after a test
status: investigating
symptom: "the testing version on Android plays without any sound though the volume is up, and goes straight into Majora's Mask"
state_items: [S018]
tags: app,android
created: 2026-12-31
updated: 2026-12-31
---

# No sound on the phone when the app is opened from the recent apps after a test

Reported from the phone on 2026-12-31 with the testing version of v0.20.0.

**Cause.** A test starts the app silent, and into a game, by extras on its intent (`z3d.env`, `z3d.args`). Android keeps that intent for the
task, and the recent apps list starts the app with it again: silent, with no title screen. A start from the icon is not affected, and neither
is the published package, which takes no extras.

**Fix, not run yet.** `GameActivity` passes over the extras when the start comes from the recent apps
(`FLAG_ACTIVITY_LAUNCHED_FROM_HISTORY`). Runs on a phone also start with `-f 0x10800000`, which keeps the task out of that list.
