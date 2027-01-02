---
id: 0176
title: "Clock Town walked through without scene changes, and faster area changes everywhere else"
status: in-progress
created: 2026-12-31
---

# Clock Town walked through without scene changes, and faster area changes everywhere else

Asked 2026-12-31: in Majora's Mask, the town's sections joined so that one walks from one into the next; in both games, every other
change of area quicker.

## Faster area changes, both games
What one costs in the games (decomps' `docs/frame.md`):

| Part | Ocarina | Majora | Now |
| --- | --- | --- | --- |
| Fade or wipe out | 42 units at the update rate | 60 units, 2 a tick (1 s) | three times as fast |
| Music's fade out, waited for | 21 ticks at least | not waited for | 8 ticks, sound with it |
| Files opened and read | 9.4 ms an opening, 0.7 ms and more a read, as measured on the console | the same | the host's own time |
| Making the scene | the console's processor time | the same | the host's speed: no frame limit until the next area's first tick |
| Fade or wipe in | as out | as out | three times as fast |

- `patch/common/area_change.hpp` runs the transition's own update more often a tick, so every kind of fade and wipe is covered; a script's
  transitions keep their time with its music. The option is "Faster area changes", on by default.
- The link block's `loading` byte tells the app (`app/src/area_load.cpp`), which lifts the frame limit and logs what each load took.
- The core's `Settings::values.instant_files` takes the card's delays away.

Progress:
- [x] Written.
- [x] Measured on the Ally's harness (2027-01-01), each fade at the game's 60 frames a second and the load at the host's time:
      Ocarina 45 and 45 frames of fades with 43 of load, about 2.2 s, now 17 and 17 with 0.14 s of load, about 0.7 s; Majora 63 and 63
      with 28, about 2.6 s, now 24 and 23 with 0.11 s, about 0.9 s.
- [ ] The same on a phone. Asked for on 2027-01-01: a short fade is right between areas; what is not is a stop, a black screen and a start again. So the
      time in black between the two fades is what counts, with the sound going on through it. Measured on the phone with the load's pace mended.
- [ ] Music and sound right after the change, with a scene that has other music and one that has the same.

## Clock Town without changes
South, North, East and West Clock Town and the Laundry Pool, each a scene of its own with its own collision, actors, camera and lighting.

### What is wanted
Said again on 2027-01-01 after playing it: one town. The next section is seen through the passage and walked into, with no black, no stop and no
jump forward. The change below (the load hidden, Link at the next section's own entrance) is not that; it is what this grows from.

### The sections fit
Both sections of a passage have its floor and its stairs. Laid on each other by those (USA rev 1's collision), the five have one place each on South's
plan, and each section already draws a plain copy of what is seen through its passages. The rooms' mesh entries give East and West about 195 more, which the
stairs' heights show to be too far. The places and the lines across the passages are `patch/mm3d/town_passages.hpp`.

| Section | Scene | On South's plan, x, z |
| --- | --- | --- |
| South | `z2_clocktower` | 0, 0 |
| West | `z2_ichiba` | -203.616, 0 |
| East | `z2_town` | 287.42, -360 |
| North | `z2_backtown` | -21, -653 |
| Laundry Pool | `z2_alley` | made up: -100, 277, and 16 up |

Each section closes the passage by the stairs between South and East with a wall at x 448 of the plan. The two walls are moved on as the scene's
collision is made (`town_ground.cpp`), so the passage is walked right through.

### Design
1. Crossing: a passage is a line across it. Past the line Link, the camera and what follows him are moved by the difference of the two sections'
   amounts and nothing else, so he is where he was. The scenes' own exits between the five are not used.
2. What is seen: each section's room gets the neighbours' geometry that can be seen through its passages, moved into its frame, and the floor to stand
   on past the line. Made from the player's files in the set-up, as the ivy and the stairs are, so nothing more is loaded in play.
3. The change of scene behind it: the picture is held for the load, which has to come down to a frame or two. Measured after the fix of the load's
   pace; then what costs most is done ahead, while he is still in the passage.
4. The people of the next section are there once the scene is. The passages are bent or long; whether anyone is seen to appear is looked at.

Two ways to join them, as first weighed:

1. One scene holding all five as rooms. The town is a ring (South meets North, East and West, and North meets East), and the sections were
   never made to fit together, so no one placing of them closes every passage. People, schedules, saved flags, music and the map go by the
   scene's number throughout the game's code. Not chosen.
2. The scene still changes, and the player does not notice: this one.
   - At a passage's exit, Link's place, facing and speed and the camera's are kept against each other. No fade is drawn and no walk out is
     played; the last picture stays up.
   - The next section is made at the host's speed (`loading`, above). Link stands at its entrance with his kept speed under the player's
     control at once, the camera turned with him, so the stick goes on meaning the same.
   - The music goes on, as it does between the town's sections already. The area's name does not come up again.
   - The time of the load is what is left to see. It is measured first. If it shows, the parts of it that cost most are done natively:
     unpacking the files is the likely one, and would help every load in both games.
   - Last, what lies behind a passage is drawn in it, so that it no longer ends in the dark.

The way over needs no table of passages: the exit gives the entrance, and the entrance gives the place and facing. Which exits count is
a list of the five scenes' numbers, where both the scene left and the one entered are on it, and the exit was walked through rather than warped by.

- [x] No load between two sections: the scene is switched in play (2027-01-01, below).
- [x] Link and the camera carried over.
- [x] No fade, no walk, no name.
- [x] The passages' far ends drawn: the next section stands there.

What the code gives for it (USA rev 1 addresses; to be named in the decomp with the step that uses them):
- 0x2106D8 is the player's exits and falls (play, player, floor). It calls 0x23A79C (play, exit's index, whether it is a return) to set
  `nextEntrance` from the scene's exit list (`PlayState` +0xC4E8), then 0x216F80 for the walk out, and sets state flags 0x20000001.
  Overriding 0x23A79C sees every exit that is walked through and no warp.
- A fill's `isDone` (+1) and alpha (+4) set as the transition starts end it unseen, on the way out and on the way in.
- Three calls end a scripted walk and give Link back: 0x20BEA8 (play, player), 0x211734 (play, player), 0x2265D0 (player, play), as
  0x20BD10 does it.

Where it stands (2027-01-01): in the Ally's harness Link walks all fourteen ways between the five sections with his place on the plan, his speed,
the camera and the stick's direction kept, the last picture up through the load (`loading` = 2, `kLoadingHeld`) and no black. A section entered
on foot starts no look round and shows no name (`Cutscene_HandleEntranceTriggers`, overridden); a visit that begins there still does.
Link's steps are swept from `Actor.home`, where his last update left him, so that place moves over with him: without it he was put back
at the section's entrance where it lies higher than the stairs he is on. The Laundry Pool's end is narrower than South's and takes him in
between its walls. Not begun: the passages' far ends.
Played on the phone on 2027-01-01: a crossing showed the load, and every area change was slower than it should be. The app gave up on a load
after 600 looks at the patch's block, taking them for the console's frames, but it looks thousands of times in one load. From there the held picture
was let go and the load kept the console's pace. On the Ally that was a few hundredths of a second, on the phone about half of one. It counts the
console's frames now.
Played on the phone again on 2027-01-01 (the build of cdb2870): still not good. At a crossing the game stands still for a moment; the stairs then carry
Link along like a slide; and where he stood by a passage, the wall ended in open sky, the next part of town not there. The stairs carry him upward where
only their lower part is there. The phone's log has the
town's loads at 0.15 to 0.9 s, against 0.17 to 0.2 s on the Ally.
Looked at without a run: the rooms' models, moved by their mesh entries' centres, lie on each other at every stair to the unit, so the places on the plan
are right, and no floor in a passage is marked slippery (it pushes, see below). The phone's picture fits Link in West's scene on South's side of the stairs (a guess from the
geometry, to be proven): a way back that did not change the scene, where West has only a stand-in with open sky beside it. Every walk tried
before was human Link's and one way; the phone's was Deku Link's. Next: both forms there and back (the harness), then the far ends drawn.
**Why the stairs slid, fixed 2027-01-01.** West, East and North draw their rooms moved by the mesh entry's centre (West by 400, 0, 0; East -480, 0, 360;
North 21, 0, 653), which the steps under Link's feet left out: the set-up looked for the ramps to step in the wrong place, so these sections kept a smooth
ramp under drawn steps, while South's was stepped. `zsi::Room::centreOf` gives the centre and `stairs::roomRamps` uses it. Walked on the PC, West's stairs
to South now give the heights South's give: 125, 133, 142, 150, 158, 167, 175.
The way back was walked 56 times there and back, Deku and human Link, and by a bot turning at random about West's lines with the phone's options: the scene
changed every time. So the guess above about the phone's picture is not proven, and why West stayed there is open.

**The user's design, 2027-01-01.** The N64 and 3DS games already go from room to room without a break (the next room is loaded while the last one is still
drawn), and the town should build on that. Not all five sections are needed at once: the one Link is in and the ones its passages lead to.

**The next section flickered, reported by the user on the phone (Honor VKJ-NX9) 2027-01-01.** 295 pictures in a row from the phone, in the lower way from
West to South: a patch of the floor past the line, with one straight edge, changed from picture to picture. Two floors lay in one place there. The cut of each
section's model goes by whole triangles, so one that lay across the line stayed and reached into the other section's; every passage has such triangles, 2 to 34 a
shape. The setup splits the five rooms' models along the lines now (`app/setup/models/seams.cpp`, in the plain rooms and in each choice of stairs), which leaves
the patch whole triangles on either side, and the two ways of a passage share one line for the picture (`town_plan.hpp:seamOf`; they were up to 8 apart).
The second cause was larger: a section's model also holds a copy of its neighbours far beyond 700 to each side of a passage, where the cut ended. So a line now
holds half way to the section's next exit on that side (`seamOf`), and a third section both lead to is drawn by the one Link is in alone.
Measured on the models, area of one section's triangles lying in the other's: for South beside West, the phone's case, 18,767 below
the roofs before and none now; for the other pairs none either, but for about 52,000 of South beside East, on roofs 525 up. A check for blinking pixels in the product
showed none on the PC even with the old models, so the phone's picture is the proof still to come.
**Dark slits by the Laundry Pool, closed 2027-01-01.** Its place on the plan was made up, and 20 too far back, 8 to the side and 16 too high. With the mouth at x -1200, on South's side wall (z 640) and floor, nothing is left open. The picture
changes at that wall, and Link a little in front of it. South's other side wall and the wall beside the mouth lean as one in both's ground (`town_ground.cpp:leanWall`): he is led into it, no longer
moved sideways (up to 47 before), and the camera does not get behind the end wall.
**Sky beside the Laundry Pool's mouth, closed 2027-01-02** (the user's picture from the phone, looking down the way). South's way there is 115 wide and the pool's
mouth 80, and neither model has a wall across the other 35: the game fades out before it could be seen. An earlier note here said the pool had one; it was wrong. The
setup makes it (`seams.cpp:kReturns`): the wall beside the mouth goes on to the line and turns there, in its own stone, to a little behind South's. Seen whole at
14 places on the way down, the camera behind Link.
**Sky through a step of the lower stairs to East, closed 2027-01-01.** The two sections' steps there are not of one height (7.8 and 8.3, other ones in each style), so
one tread ended 4 under the next. A floor that a line cuts has an edge going down from it now (`seams.cpp:addEdge`), in every style and at every line.
**Light through the walls of the way from North to South, closed 2027-01-02** (the user's picture from the phone: a thin upright line in both walls).
North's way is 0.4 wider on each side than South's where the picture changes over, so one could look between the two walls' ends. A wall or ceiling
that a line cuts has an edge too now, going 3 back behind its face.
The two sides' edges lean apart, so a straight look at the line still went between them: a dashed line one pixel wide (the user's next picture, after
v0.21.1's build). Each edge goes on behind, 0.8 past the line, under the 1 the patch allows (`kEdgeOver`). Seen gone with the camera turned round Link.

**The user's design on the freeze, 2027-01-01.** A shorter freeze is not the aim: the crossing has to be built so that none can happen, on the game's own
seamless change from one room to the next. So the scene is not loaded anew at a passage; the next section is there before Link walks into it.
This is for the passages walked through alone: doors and every other area change may go on fading out, standing still for the load and fading in.
**The approach questioned by the user, 2027-01-01, and what was wrong in it.** The first build of it brought the next section's model and files in ahead,
but still started all its objects and people, about 40, in the one update Link crosses in: 3 to 4 frames without a tick on a first visit, 1 on later ones
(PC harness). Making that update shorter is not the design. What costs time is spread out instead: the objects are made ready a few an update while
Link walks up, the crossing itself only switches, and the people come in a few an update after it, as they do when a room's objects arrive. Open: the
next section's people are not seen before the line, since their code goes by the scene in play.
What a scene's start sets up, read for it (`Play_Init` 0x12A7D4 and its six steps, 0x13811C to 0x138858):
- Can change in play, as at a door between rooms: the room's file and model (the second room's place has them already), its objects
  (command 0x0B, 0x50E4CC, keeps those both have and loads the rest beside the game), its actors (`0x23EAF0` takes out those of no room in play; every room of the
  town is number 0, so the old section's need another number first).
- Pointers and bytes that the scene file's commands set (table 0x692758): spawns, entrances, exits, paths, lights, moving textures, cutscenes, music, sky.
- Made once from memory that is given to the actors right after (the arena at `PlayState` +0x114, the rest of it taken by the fifth step): the ground's lookup
  (`BgCheck_Allocate` 0x29B738). The next section's has to be built ahead, in memory of its own, and put in `PlayState` +0xAB0 as Link crosses.
- Link, the camera and what he carries go over by the sections' offset in the same update.

**Why the next area was not there, fixed 2027-01-01.** A way over went unnoticed in two cases, and Link stayed in the section behind him, in its
stand-in of the next one. `town_walk.cpp:passes` went by Link's speed, which is 0 while Deku Link's spin or a roll moves him by its animation; and the
ground that asks for the change ends 100 to 400 units past the line and asks for nothing of a Link in the air, so one who leapt over it was never asked again.
It goes by where he was an update ago now, and a Link in a passage's stand-in takes its exit whatever he lands on (`leaptOver`).
Put 230 past the line of five passages, he stayed in all five before and changes in all five now; a bot that spins about West's lines was left behind in 4 of 8
runs before and in none now.
**What carried Link along on the stairs, fixed 2027-01-01.** The ground of every exit has a push toward that exit, up the stairs as well
(`SurfaceType_GetConveyorSpeed`, 3 of 3; the player's push at +0x11EEC). The game never shows it, since the exit takes him at once; in a town walked
through he can stand there, and went about 2 units a frame with no stick held, back over the line. `town_walk.cpp:floorPush` gives a passage's ground none.
Set down 20, 60 and 120 before the line of nine ways, he stays where he is put.
**The next section beside this one, 2027-01-01** (`town_rooms.cpp`). The section behind the nearest passage comes in as a file job, the game's own way of
bringing in a room, and stands in `PlayState`'s second room, which the game draws, lights and frees. In a scene of one room that place is empty.
Each section also holds a rough stand-in of its neighbours and the whole of its passages, so two sections lie over each other past their lines: `model_cut.cpp`
takes from the next one what reaches over into this one, and from this one its stand-in while the real one is there, put back when it goes.
Only the picture: people and ground of the next section are there once he is in it.
**A hole by the Laundry Pool, closed 2027-01-01.** South's floor goes on 120 past the end of its side wall, where no one could stand before; walked over, Link
fell out of the world. The wall goes on to the floor's end now (`town_ground.cpp`).
**What a crossing's 0.33 s are, measured on the PC 2027-01-01** (West to South, by the play state's load steps): the old section's end 0.04 s, the scene
and its objects 0.08, the room's file 0.065, and 0.15 in the first pictures of the new section, held until the fade is over.

**The crossing without a load, 2027-01-01** (`town_scenes.cpp`, `town_objects.cpp`, `town_people.cpp`).
- As the town is entered: the other four sections' scene files are read and their ground built, each in memory of its own.
- While Link walks up to a passage: the next section's room comes in, and its objects are read and set up one an update. Until all are there he cannot go over, and
  the section he is in goes on past the line.
- At the line, in one update: the old section's people go, room, ground, scene file, paths, exits, flags and objects change place with the next
  section's, and Link, who follows him, and the camera move by the offset. Nothing is read or built.
- After it: the doors in the next update, then the people three an update, about half a second for all. What starts them works off a list, and takes a person
  whose half day it had before for one already there (`ACTOR_CTX_HALF_DAY`), so that is emptied for each three.
- What a scene's start empties has to be emptied here as well: the counts of doors and cutscenes (North has no doors, and showed East's) and the
  marks of those there is only one of (`PLAY_ONLY_ONES`; Kafei stayed away).
  What else there is was found by comparing the whole play state, ten ways walked in against the same section loaded twice: one more mark
  (`PLAY_OTHER_IS_THERE`), the two counts of people who number themselves (`PLAY_COUNTED_ONES`, `_OTHERS`), the cutscene state
  (`Cutscene_InitContext` starts it now), and the moving textures of South and the Laundry Pool, which go by a room's number and were missing.
  What still differs is rewritten before it is read: an ended cutscene's pointer, Link's own guide, the hearts' beat.
- No frame of a crossing takes the PC over 20 ms, a first one after a start included. Frames of 30 to 45 ms seen before were the test's: its
  write of a few bytes dropped all the code the emulator had translated. It drops what it wrote over now (`repl.cpp`).
Checked on the PC, hidden: all fourteen ways over, back and over again, no update late on a first visit or a later one, and the people after a walk
those of a section loaded anew. South's and West's doors stand where a load puts them, and West's Post Office door opens. Not looked at: the phone,
and every person's errand after a walk in.

**Still flickering on the phone, 2027-01-01, cause found and fixed the same day** (the user, build `e417328`, West's lower stairs to South). Two floors in one
place after all: West's stand-in of South was never hidden. `hideStandIn` took its triangles out of the room's file, but a model draws from a copy of
them that it makes as it takes the file (`CMB_MODEL_INDEX_BUFFER`), and the room in play has had its model long before. Only the next room was
cut, its model being made afterwards. Cuts are made and undone in both now (`model_cut.cpp`). The next room's file is still
cut before its model is made: the copy can lie in video memory, which is filled from the file a moment later and would undo a cut made in it at once (seen in
West, where South's coarse West lay over the real one). Shown on
the PC at the phone's place and time: with South lifted away West drew its passage and South's square before, and ends at the line now; the floor has one
light. With the double floor gone, daylight showed round the tunnel between South and East: South's model of it ends at 448 and East's begins at 465, each
with its own copy of the rest. The picture changes over at 611 there, where both have the same corners, and East and West moved by 0.58 and 0.38 so that the
corners the models share are in one place (288 and -204 had been fitted by the floors). No light through it from either side on the PC. A passage whose models
share no corners would need its edges joined, as the user proposed. On the phone since 2027-01-01 22:03 (`0788300`); not yet seen there by the user.
**Flickering once more on the phone, 2027-01-01 22:44, cause found and fixed the same day** (the user, build `0788300`, South's square, standing). The list of cut
triangles held 4096, and a full one ended the cut without a word. West's and East's stand-ins of South have more, so the rest of their coarse square stayed, and
went along over the line: in South it lay in South's own. The list grows now (`model_cut.cpp:grow`). Measured in the running game, floor of the two sections within 2 of
each other in height: West 831,424 before and none now, East 1,649,600 before and 48,000 now, all on roofs 520 up; South, entered by a load, none before or after.
Not yet seen on the phone.
**The camera stood still after nightfall, 2027-01-01, fixed the same day** (the user, phone, build `0788300`). Night's fall is a scene of an actor's with a camera of its own
for 3 seconds. Link went over a line in it: the next section's list of cutscenes made the manager anew, which forgot the scene, and the actor went with its section, so no one
gave the view back (the phone's state: `activeCamera` 1, no scene running). Link goes over only once no such scene runs (`town_walk.cpp:walks`). On the PC, put over the line
during the scene: the camera stayed at 1 before; now he changes two frames after the scene's end, with the camera his own.
**The light changed at the line, 2027-01-01, softened the same day** (the user, phone: "some ambient light change during this transition"). Each section has its own list
of 29 lights, the time's being mixed from four of them: by day they differ in where the fog ends (South 40,000, East 30,000, West 27,500 at 6:00), at night in the
light's colours too, and the Laundry Pool in the fog's colour. `town_light.cpp` has the game mix from a list that goes from the one section's to the other's in
45 updates. On the PC, West to South at noon and at night: the fog's end goes from 1,600 to 2,400 in steps of 18 where it jumped, and the picture ends the same.
Not yet seen on the phone.
**Footsteps in the air, 2027-01-01, fixed the same day** (the user, phone, build `e417328`). In West's lower passage to South, on from the line where the sections
change, Link's footprints hung in the air. They were the ones left before the line: the play state keeps each print's place and matrix
(`PLAY_FOOTPRINTS`), and a crossing moved Link and the camera but not them, so West's prints stayed 50 above South's ground. `town_walk.cpp` moves
them too. On the PC all eleven prints of a walk over move as far as Link does, still 0.4 above the ground. Not looked at on the phone yet.

**A crash after some minutes of crossings, 2027-01-01 20:15, fixed the same day** (the user, phone, build `e417328`; the picture stood still in South, the touch
controls still drawn). `town_scenes.cpp:enterTownScene` runs the scene command that loads the map of the lower screen, which frees none, and the
game frees it only as play ends: each crossing left a 512 KB texture and two batches behind, and after 32 the system's heap was used up. Now
the map left is given back first (`Minimap_Destroy`). On the PC the 33rd crossing crashed before; sixty pass now with both heaps the same after each
as after the second. Not looked at on the phone yet.

**A wall without a top, and a hole over a beam, at the Laundry Pool's mouth, 2027-01-02, fixed the same day** (the user, phone: "visible from the top but it was never meant to be
so"). From the way out of South one looks down on the quay by the canal, of which the game has the walls only, and into the ends of two beams and a ledge of the
pool's wall, cut at the line. Setup gives the quay a top of the pool's own ground, and the beams their ends (`app/setup/models/seams.cpp`, `kTops` and `kEnds`). Seen on the PC
from the phone's place, with the camera low and high. Not yet seen on the phone.

**Parts of the town missing at some crossings, 2027-01-02, fixed the same day** (the user, phone: "even more of the town disappeared"). The next section kept the cuts made for the section
left before, and lost more with each crossing. Every crossing now gives both their triangles back and cuts the next one anew (`town_rooms.cpp`). On the PC East has the same 4,509
triangles cut by every way into it, and none of them in the part that was missing. A step of the stairs at the line was out of place too (`stone_flight.cpp`).
**The game ran out of memory, 2027-01-02, fixed the same day:** docs/issues/0200.

**The next section's people, objects and lights fade in, 2027-01-02** (asked for 2027-01-01 and again 2027-01-02). The lights go over in `town_light.cpp`. Whoever is started after a
crossing comes in over 15 updates, half a second (`patch/mm3d/town_fade.cpp`): with the game's own fade (`Actor_Draw`, decomp/mm3d docs/actors.md "Fading"), which people's materials
take part in, and for the materials that do not, such as a shop's door and the carnival's balloon, with the GPU's blending by a constant alpha, put in where the game hands a material's blending
over. An actor the game fades by itself goes on with that after. Seen on the PC into North (guard, balloon) and East (a shop's door). Glass and other materials that blend by
themselves come in at once. An earlier note here said the game had no fade for actors; it was wrong.
With a save of day 3 North's guard still came in whole. Those who came along were known by their place in memory alone, which someone started after the crossing may get
once its owner is gone; now by place and kind, and whoever is gone is forgotten. The guard fades in with that save on the PC since; that this was the cause is likely, not shown.

**A wall beside the Laundry Pool's mouth gone as Link crossed, 2027-01-02, fixed the same day.** The wall and the beams' ends that setup adds there stand on the line, and the section
in play lost what lies on it. What lies on the line with all its corners is now cut from neither (`model_cut.cpp`).
