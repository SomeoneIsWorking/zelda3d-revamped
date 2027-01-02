---
id: 0210
title: A paused game can be lost when the phone goes to sleep while it is written
status: open
symptom: Android, the app left and ended by the system or an update; the next start is at the last save in the game, not where it was left
tags: [android, suspend, mm3d]
created: 2027-01-02
---
Found on the phone on 2027-01-02, after an install ended the waiting app: `files/suspended` held only `mm3d.suspended.new`, 28.8 MB and not
finished (a whole one was 33.0 MB the same day). The log ends with "window away" at 14:10:57 and has no "written in". The app was still
there 13 minutes later, so it did not end by itself: most likely the system stopped its work, asleep, before the file was done.

The activity waits up to 4 s for the file (`GameActivity.java`, `onStop`) and then lets Android go on. Brought back to the front the app
goes on as it was, so nothing is lost then. Ended before that, the player starts from the last save.

Since 2027-01-02 the app keeps the phone awake after those 4 s until the file is done, 20 s at most. Built and installed, not yet
seen at work: the phone was locked. To see: play, turn the screen off, and the log (`suspend`, "written in") has the file's time, with
no `.new` left in `files/suspended`. If Android stops the app's work all the same, the file has to be done within the wait.
