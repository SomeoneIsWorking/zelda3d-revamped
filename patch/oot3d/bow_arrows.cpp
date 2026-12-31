#include "bow_arrows.hpp"

#include "../common/guest.hpp"
#include "item_grid.hpp"
#include "item_menu_nodes.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {
namespace {

using ApplyLayoutFn = void (*)(int32_t);

struct Arrows {
  uint8_t slot;
  uint8_t item;
  // What the Bow's slot holds with them.
  uint8_t bow;
};
constexpr Arrows kArrows[kArrowKinds] = {
    {kSlotBow, kItemBow, kItemBow},
    {kSlotArrowFire, kItemArrowFire, kItemBowArrowFire},
    {kSlotArrowIce, kItemArrowIce, kItemBowArrowIce},
    {kSlotArrowLight, kItemArrowLight, kItemBowArrowLight},
};

} // namespace

uint8_t arrowItem(int32_t kind) {
  return kArrows[kind].item;
}

bool arrowsOwned(int32_t kind) {
  return kind == 0 || inventoryItem(kArrows[kind].slot) == kArrows[kind].item;
}

int32_t bowArrows() {
  const uint8_t bow = inventoryItem(kSlotBow);
  for (int32_t kind = 1; kind < kArrowKinds; ++kind) {
    if (bow == kArrows[kind].bow) {
      return kind;
    }
  }
  return 0;
}

bool choosesArrows(uint8_t slot) {
  if (slot != kSlotBow || linkIsChild() || inventoryItem(kSlotBow) == kItemNone) {
    return false;
  }
  for (int32_t kind = 1; kind < kArrowKinds; ++kind) {
    if (arrowsOwned(kind)) {
      return true;
    }
  }
  return false;
}

void setBowArrows(int32_t kind) {
  const uint8_t bow = kArrows[kind].bow;
  guest::write<uint8_t>(reinterpret_cast<void *>(kSaveContext + kSaveInventory + kInventoryItems),
                        kSlotBow, bow);
  guest::write<uint8_t>(reinterpret_cast<void *>(kSaveContext + kSaveItemSlotRecords), kSlotBow,
                        bow);
  guest::function<ApplyLayoutFn>(kItemMenuApplyLayout)(1);
  playMenuSound(kSfxMenuDecide);
}

void nextBowArrows() {
  int32_t kind = bowArrows();
  do {
    kind = (kind + 1) % kArrowKinds;
  } while (!arrowsOwned(kind));
  setBowArrows(kind);
}

} // namespace z3dmods::oot3d
