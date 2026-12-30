// A new file's name typed on a real keyboard: the keyboard file select draws takes each character
// the app hands over (app/src/typed_name.hpp) as it takes a key's letter, and Enter, Backspace and
// Escape as OK, a letter back and CANCEL. RE: decomp/oot3d docs/file_select.md "The dialog's
// states".
#include "../common/guest.hpp"
#include "item_grid.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

void dialogUpdateGame(void *play);
void updateDialog(void *play);

namespace {

constexpr uint32_t kPadA = 1;
constexpr uint32_t kPadB = 2;
constexpr uint16_t kBackspace = 0x08;
constexpr uint16_t kEnter = 0x0D;
constexpr uint16_t kEscape = 0x1B;
// The last of the eight letters.
constexpr int32_t kLast = 7;

void type(uint16_t letter) {
  const auto erase = guest::function<void (*)()>(kDialogNameErase);
  if (guest::read<int32_t>(kDialogNameTouched) == 0) {
    guest::write<int32_t>(kDialogNameTouched, 1);
    while (guest::read<int32_t>(kDialogNameLast) > 0) {
      erase();
    }
  }
  const auto at = guest::read<int32_t>(kDialogNameLast);
  guest::write<uint16_t>(kDialogName + static_cast<uint32_t>(at) * sizeof(uint16_t), letter);
  guest::function<void (*)()>(kDialogNameShowLetter)();
  if (at < kLast) {
    guest::write<int32_t>(kDialogNameLast, at + 1);
  }
  playMenuSound(kSfxDialogKey);
}

// The keyboard's buttons, or the question's, which the press then takes.
void choose(bool letters, bool yes) {
  if (letters) {
    guest::write<int32_t>(kDialogKeyRow, kDialogRowButtons);
  }
  guest::write<int32_t>(letters ? kDialogOnOk : kDialogOnYes, yes ? 1 : 0);
}

// The game's own update with a button pressed that the pad has not pressed.
void updatePressing(void *play, uint32_t button) {
  const uintptr_t pressed = kMenuPad + kMenuPadPressed;
  const uintptr_t first = kMenuPad + kMenuPadPressedFirst;
  const auto pressedBefore = guest::read<uint32_t>(pressed);
  const auto firstBefore = guest::read<uint32_t>(first);
  guest::write<uint32_t>(pressed, button);
  guest::write<uint32_t>(first, button);
  dialogUpdateGame(play);
  guest::write<uint32_t>(pressed, pressedBefore);
  guest::write<uint32_t>(first, firstBefore);
}

} // namespace

// Dialog_Update, overridden (hooks.s dialog_update).
void updateDialog(void *play) {
  volatile SlotLink &link = slotLink();
  const auto kind = guest::read<int32_t>(kDialogKind);
  const bool runs = guest::read<int32_t>(kDialogState) == kDialogStateRuns;
  const bool letters = runs && kind <= kDialogKindLettersLast;
  const bool asks = runs && (kind == kDialogKindQuestion || kind == kDialogKindMade);
  link.name_entry = static_cast<uint8_t>(letters ? NameEntry::Letters
                                         : asks  ? NameEntry::Answer
                                                 : NameEntry::None);
  const uint16_t typed = link.name_typed;
  link.name_typed = 0;
  if (typed == 0 || (!letters && !asks)) {
    dialogUpdateGame(play);
    return;
  }
  switch (typed) {
  case kEnter:
  case kEscape:
    choose(letters, typed == kEnter);
    updatePressing(play, kPadA);
    return;
  case kBackspace:
    // With no letter left the keyboard's B is CANCEL.
    if (letters && guest::read<int32_t>(kDialogNameLast) > 0) {
      updatePressing(play, kPadB);
      return;
    }
    break;
  default:
    if (letters) {
      type(typed);
    }
    break;
  }
  dialogUpdateGame(play);
}

} // namespace z3dmods::oot3d
