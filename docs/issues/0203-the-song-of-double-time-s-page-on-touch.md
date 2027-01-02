---
id: 0203
title: The Song of Double Time's page does not fit touch
status: resolved
symptom: on a touch screen the hour cannot be picked by a tap, Cancel hangs under the picture, and the text names a stick and an empty ring
tags: mm3d,touch,menus
created: 2027-01-02
updated: 2027-01-02
---

# The Song of Double Time's page does not fit touch

The page is drawn smaller under the clock (`kHourFrame`, patch/mm3d/choice_menu.cpp), and the game
looked for a touch where the page is without that. `readLapTimeTouch` takes the touch back through
the frame. The page's own two corner buttons are hidden on every device (the user: "this cancel is also
a corner button"): the text names what to press. On touch it shows a tap, the confirm button and the back button (sets/hud, sets/text).

