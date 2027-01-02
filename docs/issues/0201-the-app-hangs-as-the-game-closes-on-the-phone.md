---
id: 0201
title: The app hangs as the game closes on the phone
status: resolved
symptom: the last picture stays and nothing answers after the game stops or is closed on Android
tags: android,input,hang
created: 2027-01-02
updated: 2027-01-02
---

# The app hangs as the game closes on the phone

Found in the copy of the app's memory of the same stop (0200). `GyroAim::closeDevice` quit SDL's
sensors. SDL holds its sensors' lock there while it waits for its sensor thread to end, and that
thread takes the same lock for each reading (`SDL_ANDROID_SensorThread`), so a reading that comes in
just then hangs both.

## Fix

The sensors stay up with the app; each is opened and closed on its own (app/src/gyro_aim.cpp). SDL's
fork is told of the fault. Not seen again on the phone yet: it takes a reading at the right moment.

