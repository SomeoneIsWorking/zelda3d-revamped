// Play_Update and Gameplay_Destroy, overridden: our per-frame features in front of the game's,
// and what they hold for a play state let go before the next one loads.
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "hud_buttons.hpp"
#include "ocarina_pages.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

bool textUp() {
  return guest::function<int32_t (*)()>(kMessageGetState)() != 0;
}

// The game's Play_Update and Gameplay_Destroy, from hooks.s.
void playGame(void *play);
void destroyPlayGame(void *play);

namespace {

// The file's Motion Controls held on, as in Majora's Mask: the app turns first person and every
// aimed item by turning the 3DS (app/src/mouse_aim.hpp).
void holdMotionOn() {
  if (guest::read<uint8_t>(kSaveContext + kSaveMotionOff) != 0) {
    guest::write<uint8_t>(kSaveContext + kSaveMotionOff, 0);
  }
}

class PlayUpdate {
public:
  void update(void *play) {
    holdMotionOn();
    updateDebugTools(play);
    updateCutsceneSkip();
    updateHudButtons(play);
    updateOcarinaPad(play);
    updateSlotItems(play);
    answerText(play);
    updateAutosave(play);
    updateMenuSave(play);
    updateActorReach(play);
    updateLawnGrass(play);
    updateVineWalls();
    beforeAreaChange(play);
    updating_ = true;
    playGame(play);
    while (skipsTick(play)) {
      updating_ = false;
      betweenTicks(play);
      updating_ = true;
      playGame(play);
    }
    updating_ = false;
    hideAnswers();
    afterAreaChange(play);
    // As the frame ends: a Skip button left up once Link is free would open the save screen.
    slotLink().skippable = sceneSkippable(play) ? 1 : 0;
  }

  bool updating() const {
    return updating_;
  }

private:
  // After a tick, whether either skip runs another; both see every tick.
  static bool skipsTick(void *play) {
    const bool cutscene = cutsceneSkipTick();
    if (sceneSkipTick(play, cutscene)) {
      return true;
    }
    if (sceneSkipReachedScript()) {
      joinCutsceneSkip();
      return true;
    }
    return cutscene;
  }

  bool updating_ = false;
};

constinit PlayUpdate playUpdate;

} // namespace

void updatePlay(void *play) {
  playUpdate.update(play);
}

void destroyPlay(void *play) {
  leaveDebugTools();
  leaveLawnGrass();
  destroyPlayGame(play);
}

bool playUpdating() {
  return playUpdate.updating();
}

} // namespace z3dmods::oot3d
