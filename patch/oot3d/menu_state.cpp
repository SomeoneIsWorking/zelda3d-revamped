#include "menu_state.hpp"

#include "../common/guest.hpp"
#include "item_menu_nodes.hpp"
#include "menu_text.hpp"
#include "slot_link.hpp"

namespace z3dmods::oot3d {
namespace {

using CellOwnedFn = uint32_t (*)(int32_t cell);
using EquipFn = void (*)(int32_t kind, int32_t index);

// GearMenu.state while an equip's icon flies (decomp docs/pause.md).
inline constexpr int32_t kGearMenuFlight = 3;
inline constexpr int32_t kNoUpgrade = -1;
// The swords' third cell, and the equipment's bit of a Giant's Knife that broke (GearMenu's name
// update, 0x438964).
inline constexpr int32_t kGearMenuCellBigSword = 2;
inline constexpr uint16_t kOwnsBrokenKnife = 0x8;
inline constexpr Ammo kAmmo[] = {
    {kItemStick, kMenuTextAmmoCarried, kUpgSticks},
    {kItemNut, kMenuTextAmmoCarried, kUpgNuts},
    {kItemBomb, kMenuTextAmmoBombBag, kUpgBombBag},
    {kItemBow, kMenuTextAmmoQuiver, kUpgQuiver},
    {kItemBowArrowFire, kMenuTextAmmoQuiver, kUpgQuiver},
    {kItemBowArrowIce, kMenuTextAmmoQuiver, kUpgQuiver},
    {kItemBowArrowLight, kMenuTextAmmoQuiver, kUpgQuiver},
    {kItemSlingshot, kMenuTextAmmoBulletBag, kUpgBulletBag},
    {kItemBombchu, kMenuTextAmmoCarried, kNoUpgrade},
    {kItemBean, kMenuTextAmmoCarried, kNoUpgrade},
};
// The ammo of the inventory's first sixteen slots (Inventory.ammo).
inline constexpr uint8_t kAmmoSlots = 16;

} // namespace

uint32_t cellOwned(int32_t cell) {
  return guest::function<CellOwnedFn>(kGearMenuCellOwned)(cell);
}

uint8_t cellItem(int32_t cell) {
  const uint32_t owned = cellOwned(cell);
  if (owned == 0) {
    return kItemNone;
  }
  if ((cell >= kGearMenuCellBag && cell < kGearMenuCellHeartPieces) ||
      cell == kGearMenuCellOcarina) {
    return static_cast<uint8_t>(owned);
  }
  return static_cast<uint8_t>(guest::read<int32_t>(kGearMenuCellItems + cell * sizeof(int32_t)));
}

uint8_t cellNamedItem(int32_t cell) {
  return cell == kGearMenuCellHeartPieces ? static_cast<uint8_t>(guest::read<int32_t>(
                                                kGearMenuCellItems + cell * sizeof(int32_t)))
                                          : cellItem(cell);
}

uint8_t cellWords(int32_t cell) {
  const uint8_t item = cellNamedItem(cell);
  if (cell != kGearMenuCellBigSword || item == kItemNone) {
    return item;
  }
  if (guest::read<uint8_t>(kSaveContext + kSaveBgsFlag) != 0) {
    return kItemBiggoronWords;
  }
  const auto owned = guest::read<uint16_t>(kSaveContext + kSaveInventory + kInventoryEquipment);
  return (owned & kOwnsBrokenKnife) != 0 ? static_cast<uint8_t>(kItemSwordKnife) : item;
}

bool cellEquipped(int32_t cell) {
  if (cell >= kEquipCells) {
    return false;
  }
  return guest::read<int32_t>(kGearMenuEquipped + (cell / 3) * sizeof(int32_t)) == cell % 3;
}

bool equipCell(int32_t cell) {
  guest::function<EquipFn>(kGearMenuEquip)(cell / 3, cell % 3);
  return guest::read<int32_t>(kGearMenuState) == kGearMenuFlight;
}

bool songLearned(int32_t song) {
  if (song == kSongOcarina) {
    return inventoryItem(kSlotOcarina) != kItemNone;
  }
  const auto learned = guest::read<uint32_t>(kSaveContext + kSaveInventory + kInventoryQuestItems);
  return ((learned >> (kQuestSongMinuet + song)) & 1U) != 0;
}

int32_t songSlot(int32_t song) {
  if (!songLearned(song)) {
    return -1;
  }
  const volatile SlotLink &link = slotLink();
  const uint8_t ocarina = inventoryItem(kSlotOcarina);
  for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
    if (song == kSongOcarina ? link.songs[slot] == 0 && link.items[slot] == ocarina
                             : static_cast<int32_t>(link.songs[slot]) == song + 1) {
      return static_cast<int32_t>(slot);
    }
  }
  return -1;
}

const Ammo *ammoOf(uint8_t item, uint8_t slot) {
  if (slot < kAmmoSlots) {
    for (const Ammo &ammo : kAmmo) {
      if (ammo.item == item) {
        return &ammo;
      }
    }
  }
  return nullptr;
}

uint32_t ammoCount(uint8_t slot) {
  const auto count = guest::read<int8_t>(kSaveContext + kSaveInventory + kInventoryAmmo + slot);
  return count > 0 ? static_cast<uint32_t>(count) : 0;
}

uint32_t ammoCapacity(const Ammo &ammo) {
  if (ammo.upgrade == kNoUpgrade) {
    return 0;
  }
  const auto upgrades = guest::read<uint32_t>(kSaveContext + kSaveInventory + kInventoryUpgrades);
  const uint32_t level =
      (upgrades & guest::read<uint32_t>(kUpgradeMasks + ammo.upgrade * sizeof(uint32_t))) >>
      guest::read<uint8_t>(kUpgradeShifts + ammo.upgrade);
  return guest::read<uint16_t>(kUpgradeCapacities +
                               (ammo.upgrade * kUpgradeLevels + level) * sizeof(uint16_t));
}

uint32_t padDirection(uint32_t repeated) {
  constexpr uint32_t kDirections[] = {kButtonUp, kButtonDown, kButtonLeft, kButtonRight};
  for (const uint32_t button : kDirections) {
    if ((repeated & button) != 0) {
      return button;
    }
  }
  return 0;
}

} // namespace z3dmods::oot3d
