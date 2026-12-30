---
id: 0160
title: The item slots are listed key by key in the texts on the keyboard
status: resolved
symptom: on the keyboard an item's text says to use 1, 2, 3 or a cap with 45 over 67, which is hard to read
state_items: S012
tags: [text, prompts, keyboard, mm3d, oot3d]
created: 2026-12-30
updated: 2026-12-30
---

# The item slots are listed key by key in the texts on the keyboard

Reported 2026-12-30 from a picture of the Hero's Bow on Majora's Items page. The texts name the slots
as the pad has them, Y, B, RB or the D-pad (`sets/text/`), and the caps stand in for those four
pictures: 1, 2, 3 and one cap lettered 45 over 67. The keyboard has slots 1 to 8, so the eighth is
missing too. It should be a range of two caps with a dash between them, [1] - [8].

## Cause and fix

The text is shared by the pad and the keyboard and only the pictures change with the device, and each of the four slot
pictures stood for one key, or four on one cap. Now the four stand side by side in the texts, with no commas or "or"
(`sets/text/`): a pad draws Y, B, RB and the D-pad, and the keyboard one range, the cap 1, a dash over the two middle
cells (`dash` in `sets/hud/`) and the cap 8. The caps follow the app's bindings. No new codes were needed: Ocarina uses
its four only in this list, and in Majora two were its alone and the other two (0x19, 0x1A) were in no message.

The old rule for the slots' order also missed 5 texts of Ocarina's and about 7 of Majora's, where the list has no commas
or runs over a line's end; those named the slots in the 3DS's order. A list that a line ended inside now begins the next line.

Seen 2026-12-30: Majora's Hero's Bow on the Items page with the keyboard and with a pad, English, and Ocarina's cells as
drawn, on light and dark. Both games' setup, which refuses a rule that changes no message, passes in the three languages.
Not seen: a dialogue box with the list, French, Spanish, and touch.

Making the kit also took minutes, nearly all of it in one filter (`tools/z3dmods/menu_atlas.py`, the rings' growth), which
is now grown from moved copies; the pixels are the same.
