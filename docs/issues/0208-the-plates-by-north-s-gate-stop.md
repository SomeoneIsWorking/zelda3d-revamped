---
id: 0208
title: The plates by North Clock Town's gate stop after its right post
symptom: with HD textures the low dark plates along the wall end just past the gate, as if a piece were missing
status: resolved
tags: [town, models]
created: 2027-01-02
---
Reported from the phone on 2027-01-02, with the HD texture pack.

The wall has one strip along its foot on both sides. Left of the gate and for 62 units right of it the strip is in `clnorth_kabe_01`, plates under
leaves. Where the ground rises it is in `clnorth_kabe_03`, nearly all leaves. The pack draws the first as bare plates and the second as
plain grass, so the plates end at a straight edge. It is the same with "Clock Town without scene changes" off.

Setup carries the plates on to the wall's corner (`app/setup/models/seams.cpp`, `kPlates`), level at the top and down to the rising ground, in
their own picture, and takes the overgrown strip out.

The pack paints grass over the foot of the plates, and not equally high along the picture: where ours begin it was 1.5 to 3 units high beside
8 at the old ones' end, a straight cut (the user's picture, 2027-01-02). Ours show a little less of the picture's foot (`Plates::foot`), which
makes it 8 to 9 there.
