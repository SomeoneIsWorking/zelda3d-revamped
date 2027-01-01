---
id: 0191
title: Invert X and Invert Y do nothing while aiming in first person
status: resolved
symptom: "with the camera inverted, aiming the Fairy Slingshot in first person still turns the ordinary way"
state_items: [S012]
tags: oot3d,mm3d,input,aim,camera
created: 2027-01-01
updated: 2027-01-01
---

# Invert X and Invert Y do nothing while aiming in first person

Reported by a player, recorded on 2027-01-01; the device is not said. The ordinary camera follows both options.

**Cause.** In Ocarina of Time the two options are the free camera's alone, as their names say, and there was none for first person: the app read
a byte of the save that nothing sets. Majora's Mask has the game's own option for it, which the sticks followed. A finger's drag followed no
option in either game, in the camera or in an aim.

**Fix.** "First person and aiming" (Normal, Invert Y, Invert X, Invert both), in Controls, Camera, in both games. The app, which turns the look,
reads the choice itself. What it covers:

| Input | The free camera's options | First person and aiming |
|---|---|---|
| Both sticks | yes (the right one) | yes |
| A finger's drag | yes | yes |
| Mouse | no | no |
| Gyroscope | does not turn the camera | its own option, "Gyro: invert up and down" |

The mouse keeps its way because a launcher that turns a pad's gyroscope into a mouse comes through it. Ocarina's Motion Controls are held on, as
Majora's already were: the app turns the look through them, and a file with them off aimed by the circle pad alone.

Checked by `z3dmods inputtest aim-inverted` and `aim-inverted-mm3d`.
