---
id: 0181
title: The app can freeze when it closes on Android
status: investigating
symptom: "Quit pressed on the phone: the picture stays and the app never goes away"
state_items: [S018]
tags: app,android,core
created: 2027-01-01
updated: 2027-01-01
---

# The app can freeze when it closes on Android

Seen on the phone (0.20.0, Majora's Mask, Quit from the options) on 2027-01-01.

**Cause.** The frozen app's main thread was joining a thread that slept for good. By the order of the threads it is the renderer's thread that
waits for the graphics card (`MasterSemaphoreFence::WaitThread`), used on Qualcomm chips; the thread carries no name, so this is by position. The
core's own stand-in for `std::jthread`, used where the C++ library has none, asked a thread to stop and woke it without holding the thread's lock
(`CondvarWait`, `src/common/polyfill_thread.h`). A thread just between looking for the request and going to sleep missed it.

**Fix, not tried on the phone yet.** Core 369346c88: the wake-up takes the lock first. A test that stops a waiting thread over and over on the PC
hung after 770 stops with the old code, and made 1.3 million with the new.
