---
id: 0195
title: The game stops in Clock Town as Link turns from the Laundry Pool to another section
status: resolved
symptom: Majora's Mask 3D freezes in South Clock Town, minutes into play; the log has a jump to address 0 from AnimPlayerList_Update
state_items: S012
tags: [crash, town]
created: 2027-01-02
updated: 2027-01-02
---

# The game stops in Clock Town as Link turns from the Laundry Pool to another section

Reported 2027-01-01 by the user from the phone ("the game froze again"). The memory of the frozen game had the cause: the play state's second room with a model, one
animation list with a count of 1, and no players.

`Room_Release` hands a room's model and its animations to the play state's queue, and empties the room's model only. `Room_InitAnims` empties the players and, in a scene
without animations, makes no lists; the counts stay as they were. In the game the two rooms are of one scene, which has animations or has none. In the town walked
through they are of two (`town_rooms.cpp`), and only some sections have animations: the Laundry Pool's water has. So going near the Laundry Pool, then to another way out
without going through, left the next section with the pool's count and no players, and the next update called one.

Repeated on the PC three times of three: near the pool, then near East, West or North. `releaseSecondRoom` empties all of the room's model and lists now; the same three
walks go on, and back to the pool again.

Memory was not it, as first thought: the heap had 1.3 MB free, 400 KB of it in one piece.
