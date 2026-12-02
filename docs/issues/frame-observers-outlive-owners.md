# Frame observers outlive their owners after an options change

Found 2026-12-02 (Fedora desktop) while adding `LawnHost`, not yet reproduced in the product.

`Emulator::onFrame` only appends: nothing removes an observer. In `main.cpp` `play()`, `SlotLink`,
`MouseAim` and `FrameInterpolation` are made inside the `while (!window.closeRequested())` loop and
register `[this]` observers. When the options menu changes the screens (`remake`), the loop makes
new ones and destroys the old ones, whose observers stay in the list and run on the next frame
against freed objects.

Reproduce: start a game, open the options, change the layout or resolution so the screens are
remade, and play on; the old observers run every frame from then on.

Proper fix: `onFrame` hands back a registration that removes the observer when the owner goes
(an RAII handle held by each owner).
