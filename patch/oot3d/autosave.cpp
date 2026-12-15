// Autosave: once a scene change has finished, save through the game's own routine, the one the
// pause screen's Save runs. Off unless the option is on. The single-screen menus' Save
// (pause_menu.cpp) writes through the same routine, here, so one write is queued at a time.
#include "../common/guest.hpp"
#include "game.hpp"
#include "options.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {
namespace {

using WriteSaveFn = void (*)(void *play, int32_t fileSelect);
using IsWriteDoneFn = int32_t (*)();
using FinishWriteFn = void (*)();

class Autosave {
public:
  void update(void *play) {
    // The caller of Sram_WriteSave owns the queued write and frees it once it is done.
    if (writing_ && guest::function<IsWriteDoneFn>(kSramIsWriteDone)() != 0) {
      guest::function<FinishWriteFn>(kSramFinishWrite)();
      writing_ = false;
    }
    if (options().autosave == 0 || guest::read<int32_t>(kSaveContext + kSaveGameMode) != kGameModeNormal ||
        guest::read<int32_t>(kSaveContext + kSaveFileNum) == kFileNumDebug) {
      due_ = false;
      return;
    }
    const auto transition = guest::read<int8_t>(play, kPlayTransitionTrigger);
    if (transition == kTransitionStart) {
      due_ = true;
      return;
    }
    // Wait for the fade in, a cutscene and any screen over the HUD to end: plain play, as when
    // the player saves from the pause screen.
    if (!due_ || writing_ || transition != 0 || guest::read<uint8_t>(play, kPlayCutscene + kCsState) != 0 ||
        guest::read<uint32_t>(kHud + kHudState) != kHudStateGameplay) {
      return;
    }
    due_ = false;
    write(play);
  }

  // A save asked for now, as the game's pause screen saves: refused while a write is queued, out of
  // normal play or on the debug file.
  bool saveNow(void *play) {
    if (writing_ || guest::read<int32_t>(kSaveContext + kSaveGameMode) != kGameModeNormal ||
        guest::read<int32_t>(kSaveContext + kSaveFileNum) == kFileNumDebug) {
      return false;
    }
    write(play);
    return true;
  }

  bool writing() const {
    return writing_;
  }

private:
  void write(void *play) {
    guest::function<WriteSaveFn>(kSramWriteSave)(play, 0);
    writing_ = true;
  }

  // A scene change started in play and no save has followed it yet.
  bool due_ = false;
  // Our write is queued and not yet finished.
  bool writing_ = false;
};

constinit Autosave autosave;

} // namespace

void updateAutosave(void *play) {
  autosave.update(play);
}

bool saveNow(void *play) {
  return autosave.saveNow(play);
}

bool saveWriting() {
  return autosave.writing();
}

} // namespace z3dmods::oot3d
