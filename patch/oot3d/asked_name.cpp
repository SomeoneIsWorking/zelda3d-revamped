// A new file's name asked of the app (app/src/asked_name.hpp), whose screen is the same for both
// games, in place of the keyboard file select draws. The dialog waits where it opens, with nothing
// made of it, until the app has an answer: a name goes on where Yes to the game's own question
// does, to writing the file; Cancel closes it as BACK does. Without the app the game's keyboard
// comes up. RE: decomp/oot3d docs/file_select.md "The dialog's states".
#include "../common/guest.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

void dialogUpdateGame(void *play);
void updateDialog(void *play);

namespace {

using IsMasterQuestFn = int32_t (*)(const void *quest);
constexpr uint32_t kLetters = sizeof(SlotLink::name) / sizeof(uint16_t);

// The first of the three files listed together, plus one.
uint8_t filesTogether() {
  const bool master =
      guest::function<IsMasterQuestFn>(kIsMasterQuest)(reinterpret_cast<void *>(kQuest)) != 0;
  return (master ? kSaveSlots : 0) + 1;
}

// The letter in its box over "Saving", as the keyboard makes it.
void drawLetter(void *play, uint32_t at) {
  void *letter = guest::function<void *(*)(uint32_t, void *)>(kHeapNew)(kDialogLetterSize, play);
  if (letter != nullptr) {
    guest::function<void (*)(void *, uintptr_t, int32_t, int32_t)>(kDialogLetterInit)(
        letter, kDialogName + at * sizeof(uint16_t), kDialogLetterX + at * kDialogLetterPitch,
        kDialogLetterY);
  }
  guest::write<uint32_t>(kDialogLetters + at * sizeof(uint32_t),
                         static_cast<uint32_t>(reinterpret_cast<uintptr_t>(letter)));
}

// From the dialog's opening to its writing, as if the letters had been entered and agreed to.
void writeFile(void *play) {
  dialogUpdateGame(play);
  int32_t length = 0;
  for (uint32_t i = 0; i < kLetters; ++i) {
    const uint16_t letter = slotLink().name[i];
    guest::write<uint16_t>(kDialogName + i * sizeof(uint16_t), letter);
    if (letter != 0) {
      ++length;
      drawLetter(play, i);
    }
  }
  // Into their boxes once the writing says so itself.
  guest::function<void (*)(int32_t)>(kDialogPlaceLetters)(1);
  constexpr int32_t kLast = kLetters - 1;
  guest::write<int32_t>(kDialogNameLast, length < kLast ? length : kLast);
  guest::write<int32_t>(kDialogState, kDialogStateWrites);
  guest::write<int32_t>(kDialogTimer, 0);
}

} // namespace

// Dialog_Update, overridden (hooks.s dialog_update).
void updateDialog(void *play) {
  volatile SlotLink &link = slotLink();
  if (guest::read<int32_t>(kDialogState) != kDialogStateOpens || link.name_screen == 0) {
    link.name_asked = 0;
    dialogUpdateGame(play);
    return;
  }
  const auto answer = static_cast<NameAnswer>(link.name_answer);
  link.name_answer = static_cast<uint8_t>(NameAnswer::None);
  if (answer == NameAnswer::None) {
    link.name_asked = filesTogether();
    return;
  }
  link.name_asked = 0;
  if (answer == NameAnswer::Cancelled) {
    guest::function<void (*)()>(kDialogClose)();
    return;
  }
  writeFile(play);
  dialogUpdateGame(play);
}

} // namespace z3dmods::oot3d
