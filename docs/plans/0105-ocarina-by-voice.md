---
id: 0105
title: Songs on the ocarina by humming, whistling or an instrument
status: planned
created: 2026-12-23
---

# Songs on the ocarina by humming, whistling or an instrument

Asked by the user, 2026-12-23: play the ocarina by voice, such as a whistle, as the Switch 2 remake of
Ocarina of Time does. After the release of v0.10.0.

## What the remake does

By press reports and guides, 2026-12: an option, Ocarina Mic Input, off at first, set to Humming or
Instruments. With the ocarina out, a melody Link has learned is recognised and played; one he has not
learned is not. The buttons keep working, and a practice mode shows the score. Whistling is named by one
guide only.

## Design

- **In both games**, as an option in the app's menu: off, or on with a choice of microphone. Off at first.
- **The app listens** through SDL's recording device, only while a game's ocarina is out and takes notes.
  The sound is used as it arrives: never kept, never sent anywhere.
- **Melodies, not single pitches.** The app turns the sound into a run of pitches with their starts, and
  compares the steps between them with the songs the player has learned. So any key and any octave does:
  a whistle lies octaves above a hum. Steps are compared loosely, as few people hit five exact notes.
- **The patch plays the song.** The match goes to the patch, which plays it with `SongSequence`, as the
  Songs page does, so the game itself hears and recognises the song. What is new is the way from the app
  to the patch, and the patch telling the app that the ocarina is out and which songs are learned.
- **The game's own sound** reaches the microphone from the speakers. Listening stops while a song plays;
  whether the rest needs more than that is to be tried.

## Steps

1. The recogniser alone, tested on made tones and on recordings of humming and whistling: each of both
   games' songs in several keys, and speech, noise and the games' music, which must match nothing.
2. The option, the microphone and the way to the patch; an input test that feeds sound from a file.
3. A try by the user with a real microphone on the PC and the Ally, with the speakers on.

## Open

- Scarecrow's Song and other free playing need single notes, not a known melody: left out at first.
- Android and macOS ask for permission to use the microphone.
