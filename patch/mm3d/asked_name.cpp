// A new file's name asked of the app (app/src/asked_name.hpp), which draws a keyboard over file
// select, in place of the console's, behind which the game stands still. File select asks at every
// update until it has its answer, so it goes on drawing meanwhile; the answer then stands for the
// console's in the game's own function. Without the app the console's comes up. RE: decomp/mm3d
// docs/ui.md "Title and file select".
#include "../common/guest.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's FileSelectScreen_AskName, from hooks.s.
void askNameGame(void *screen, void *context);
void askName(void *screen, void *context);
extern "C" int32_t answerName(void *started, uintptr_t keyboard, uint16_t *letters);

namespace {

// The answer being given to the game, None outside of it.
NameAnswer given = NameAnswer::None;

} // namespace

// FileSelectScreen_AskName, overridden (hooks.s ask_name).
void askName(void *screen, void *context) {
  volatile SlotLink &link = slotLink();
  if (link.name_screen == 0) {
    link.name_asked = 0;
    askNameGame(screen, context);
    return;
  }
  const auto answer = static_cast<NameAnswer>(link.name_answer);
  link.name_answer = static_cast<uint8_t>(NameAnswer::None);
  if (answer == NameAnswer::None) {
    link.name_asked = 1;
    return;
  }
  link.name_asked = 0;
  given = answer;
  askNameGame(screen, context);
  given = NameAnswer::None;
}

// Its call of the console's keyboard (hooks.s name_keyboard): 0 leaves it to the console.
int32_t answerName(void * /*started*/, uintptr_t keyboard, uint16_t *letters) {
  if (given == NameAnswer::None) {
    return 0;
  }
  const bool ok = given == NameAnswer::Given;
  guest::write<uint32_t>(keyboard + kSwkbdStateResult, ok ? kSwkbdResultOk : 0);
  guest::write<uint32_t>(keyboard + kSwkbdStateTextOffset, 0);
  for (uint32_t i = 0; i < kFileNameLetters; ++i) {
    letters[i] = slotLink().name[i];
  }
  letters[kFileNameLetters] = 0;
  return 1;
}

} // namespace z3dmods::mm3d
