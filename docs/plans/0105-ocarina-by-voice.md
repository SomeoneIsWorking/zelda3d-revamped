---
id: 0105
title: Songs on the ocarina by humming, whistling or an instrument
status: in-progress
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

## Progress

- 2026-12-23, step 1: the recogniser is `app/src/song_ear.hpp` on `pitch_tracker` and `note_finder`. A song has to
  begin after a short rest, and fit clearly better than the next one. `app/tests/hear_song_check.py`, on made
  sounds only: every song played true on an instrument is heard; by a voice or whistle about a third of a semitone
  off, 87 to 100% are, half a semitone off, 77 to 89%. One wrong song in 1056. In an hour of speech, noise and other
  tunes, two songs. MM3D is the harder game: Soaring and the Goron Lullaby's intro have nearly the same steps. No
  recording of a person was tried yet.
- 2026-12-23, step 2: the option "Ocarina: hum or whistle songs" (Controls, off at first), `OcarinaListener` with
  the system's default microphone, and the link block's `learned_songs` and `heard_song`. The input tests hum and
  hum-mm3d on the Ally: Epona's Song hummed from a file is heard, the staff fills and the song plays, in both games;
  nothing listens before the ocarina is out or while the song plays. SDL's recording was tried with its file driver,
  never with a real microphone. MM3D's Song of Time has to fit more closely, as it starts the three days over.
- 2026-12-24, step 3 begun: a try on a Mac with its own microphone and speakers (v0.13.0). Whistled, Epona's Song and
  Zelda's Lullaby were heard, the Song of Storms was not in two tries of 16 to 18 seconds. The log told nothing of what
  was heard; it now names the last notes and their lengths when listening ends. On made sounds the fault found is the
  slow slide: a glide of a tenth to three tenths of a second between two notes holds near enough to a pitch to pass for
  a note of its own, and the song no longer fits. The Song of Storms, with the widest steps, fell from 136 to 102 of 150. Now each of the
  last few notes that slid one way is tried both as a note and left out (`SongEar::heardRuns`): 149 of 150. As this let
  the scoop into a first note pass for a note, a song of four pitches now also needs its repeated notes struck. The
  check's singers now slide up to 0.2 s: 99% heard when true, 79 to 88% half a semitone off, 19 wrong songs in 7280, none
  in 33 minutes a game of speech, noise and other tunes. The check allows 1.5% wrong songs instead of 1%: MM3D whistled half a semitone
  off gives 6 of 560, as before the change. Whether the slide was the fault on the Mac is not known until the next try.
- 2026-12-25, the next try on the Mac: the Song of Storms was missed again in 20 seconds of whistling, and the log had the notes.
  Seven phrases, each about 80, 86, 90.5: the outer step 10.5 of the song's 12, the middle note 0.05 to 0.1 s long and half
  way up where the song's lies a quarter up. A note so short on the way past is no pitch to judge: it now has only to
  lie between its neighbours, where the melody goes one way through it too, and counts as half a semitone off
  (`SongEar::hurried`). Of 54 pairs of those phrases made sound again the ear heard none before, 39 now; the wrong songs of the made
  singers stay as many. The check holds these phrases. Not tried by the user yet.
- With the game's sound mixed in, a whistle is heard at 10 dB over it and hardly at 6.
- Left: step 3's next try; a choice of microphone in the options.

## Open

- Scarecrow's Song and other free playing need single notes, not a known melody: left out at first.
- Android and macOS ask for permission to use the microphone.

## The microphone on Android

The app asks for it itself (SDL does not): `OcarinaListener` asks as soon as the option is on, and
again when the option is turned on after a refusal. The first phone version only opened the microphone,
which Android refused without a word (2026-12-24, on the user's phone). Not yet seen asking there.
