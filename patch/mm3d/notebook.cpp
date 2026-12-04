// The Bombers' Notebook from the Map screen: a press of View there (Select by name, as the app
// reads the pad outside play) changes to the notebook, the screen Start opens from play, once the
// notebook is owned (decomp docs/ui.md).
#include "../common/guest.hpp"
#include "game.hpp"
#include "pause_menu.hpp"
#include "play_update.hpp"
#include "symbols.hpp"
#include "ui_screens.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

bool notebookOwned() {
  const uint8_t *save = reinterpret_cast<uint8_t *>(kCommonData) + kCommonSave;
  return (guest::read<uint32_t>(save, kSaveQuestItems) & (1U << kQuestBombersNotebook)) != 0;
}

void updateNotebook(void *play) {
  if (screens::active() != screens::at(kUiScreenMap) || screens::changing() ||
      (guest::read<uint32_t>(play, kPlayInputPressed) & kButtonSelect) == 0 || !notebookOwned()) {
    return;
  }
  screens::change(kUiScreenSchedule);
}

} // namespace z3dmods::mm3d
