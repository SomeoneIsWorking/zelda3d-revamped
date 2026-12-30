// The messages' icons (decomp docs/message.md, code 0x25): each is a cell of the message sheet,
// which the game looks up in a table of its own codes. Overridden, the codes from kOwnIcons on are
// ours, drawn in cells the game leaves clear (sets/hud/mm3d-usa-rev1.json).
#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::mm3d {

int32_t messageIconCell(uint32_t icon);

namespace {

inline constexpr uint32_t kOwnIcons = 0x40;
// What aims, at (224, 80), and what shoots, at (240, 80).
inline constexpr int32_t kOwnCells[] = {48, 49};
inline constexpr size_t kOwnCount = sizeof(kOwnCells) / sizeof(kOwnCells[0]);

} // namespace

// MessageIcon_Cell, overridden (hooks.s message_icon).
int32_t messageIconCell(uint32_t icon) {
  if (const uint32_t own = icon - kOwnIcons; own < kOwnCount) {
    return kOwnCells[own];
  }
  const auto table = guest::read<uint32_t>(kMessageIconCell + kMessageIconCellTable);
  return guest::read<int32_t>(table + icon * sizeof(int32_t));
}

} // namespace z3dmods::mm3d
