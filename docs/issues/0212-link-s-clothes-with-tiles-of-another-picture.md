---
id: 0212
title: Link's clothes show tiles of another picture on the phone
status: open
symptom: Majora's Mask on Android with HD textures; the tunic and cap full of small wide tiles in white, blue and brown until the next area
tags: [android, renderer, textures]
created: 2027-01-02
---
Seen once by the user on 2027-01-02 at 14:59, in the swamp, after the Song of Soaring and six changes of area. Whole again after the next area.
No line in the log tells of it.

The tiles are about four times as wide as high, the shape in which an Adreno stores a compressed picture: the picture was damaged on its way into the
graphics memory, not in the pack's file.

Suspected, not proven: the core's store of dropped images (0207, new the same day) gave an HD texture an image that had been another's. HD textures
are no part of the store now, and a surface's first barrier waits for what came before it. A PC with the validation layer's synchronization check told of no fault in
a texture's loading, but it stopped telling after 20 of each kind, all of them about pictures the game draws into: these first uses miss the attachment's stage, in the
original emulator too.

If it is seen again with this build, the store is not the cause.
