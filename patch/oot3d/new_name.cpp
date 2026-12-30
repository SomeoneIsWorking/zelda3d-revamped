// The name a new file is offered: Link, else Lonk where a file is called Link already, else Lunk
// (app/src/offered_name.hpp does the same for MM3D, whose keyboard the app draws). A quest has
// three files, so one of them is always free. Master Quest's files are looked at apart, as the game
// lists them.
#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

void offerName(uint16_t *entry);

namespace {

// The keyboard takes the game's own name for one of four letters, so each is as long.
inline constexpr uint32_t kLetters = 4;
inline constexpr char kNames[][kLetters + 1] = {"Link", "Lonk", "Lunk"};
using IsMasterQuestFn = int32_t (*)(const void *quest);

// The name's letters, and the end of it: "Linkle" is not Link.
bool isCalled(uintptr_t name, const char (&letters)[kLetters + 1]) {
  for (uint32_t i = 0; i <= kLetters; ++i) {
    if (guest::read<uint16_t>(name + i * sizeof(uint16_t)) != static_cast<uint16_t>(letters[i])) {
      return false;
    }
  }
  return true;
}

bool isTaken(const char (&letters)[kLetters + 1]) {
  const uint32_t first =
      guest::function<IsMasterQuestFn>(kIsMasterQuest)(reinterpret_cast<void *>(kQuest)) != 0
          ? kSaveSlots
          : 0;
  for (uint32_t slot = first; slot < first + kSaveSlots; ++slot) {
    if (guest::read<int32_t>(kSaveSlotsUsed + slot * sizeof(int32_t)) != 0 &&
        isCalled(kSaveSlotFiles + slot * kSaveSlotSize + kSavePlayerName, letters)) {
      return true;
    }
  }
  return false;
}

} // namespace

// Where Dialog_Update copies Link into the name being entered (hooks.s default_name).
void offerName(uint16_t *entry) {
  const auto *offered = &kNames[0];
  for (const auto &name : kNames) {
    if (!isTaken(name)) {
      offered = &name;
      break;
    }
  }
  for (uint32_t i = 0; i < kLetters; ++i) {
    entry[i] = static_cast<uint16_t>((*offered)[i]);
  }
}

} // namespace z3dmods::oot3d
