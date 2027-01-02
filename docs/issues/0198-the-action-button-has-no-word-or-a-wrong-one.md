---
id: 0198
title: The action button has no word, or a wrong one
status: resolved
symptom: "As unmasked Link the action button says nothing, though standing it calls the fairy and running it rolls"
state_items: [S018]
tags: app,hud,mm3d
created: 2027-01-02
updated: 2027-01-02
---

# The action button has no word, or a wrong one

Asked for on 2027-01-02, Majora's Mask.

**Cause.** The app took an action's number for its word's cell on the game's sheet. That holds up to 26 only. Roll is number 51, drawn from cell 10, so a running Link
had none; Curl to Shoot are 35 to 41 and lie eight cells before, so a standing Goron's button said Proceed in place of Curl, and a diving Zora's Dive in place of
Surface. For calling Tatl the game has no word at all, and its Put Away for sending her back comes after 20 updates.

**Fix.** The numbers are read from the table in `hud.toml` (`others`). Standing with nothing to do, unmasked Link's button shows Tatl, and Put Away at once while she is out
(`patch/mm3d/action_word.cpp`), on every device.

**2027-01-02, after a day on the phone.** The user: the button went blank as Link walks, though it still sends Tatl back, and said Put Away while she pointed at a sign, when it
does nothing ("we can also hide the button when it will do nothing"). `Player_TryTatl` is overridden and says what its press would do: the word is there wherever a press calls her or
puts her back, walking too, and the button is hidden while she hovers over something by herself. Her own icon is still the one for talking; one of its own waits for the shared art.
