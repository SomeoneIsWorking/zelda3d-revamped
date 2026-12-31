// The arrows the Bow shoots. The game keeps the magic arrows off the item screen: they are a choice
// at the Bow (decomp docs/item_buttons.md "The Bow's arrows"), whose picture its own menu shows and
// ours replace.
#pragma once

#include <stdint.h>

namespace z3dmods::oot3d {

// Plain, fire, ice, light.
inline constexpr int32_t kArrowKinds = 4;

// The item an arrow kind shows: the Bow for the plain ones, else the arrows'.
uint8_t arrowItem(int32_t kind);
bool arrowsOwned(int32_t kind);
// The kind the Bow shoots now.
int32_t bowArrows();
// Whether inventory slot `slot` is the Bow's with arrows to choose from: the adult's, with a magic
// arrow owned.
bool choosesArrows(uint8_t slot);
// The Bow shoots `kind` from now on, as after the game's own choice.
void setBowArrows(int32_t kind);
// The next owned kind, round again to the plain ones.
void nextBowArrows();

} // namespace z3dmods::oot3d
