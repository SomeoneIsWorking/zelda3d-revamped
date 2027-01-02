// Play_Update overridden: our per-frame features in front of the game's own update.
#include "play_update.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "slot_link.hpp"
#include "symbols.hpp"
#include "town_rooms.hpp"
#include "town_walk.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Play_Update, from hooks.s.
void playGame(void *play);

using MessageStateFn = int32_t (*)(void *messages);

bool textUp(void *play) {
  return guest::function<MessageStateFn>(kMessageGetState)(
             static_cast<uint8_t *>(play) + kPlayMessageContext) != kMessageStateNone;
}

bool inPlainPlay(void *play) {
  return guest::read<uint8_t>(play, kPlayCutscene + kCsState) == 0 &&
         guest::read<int8_t>(play, kPlayTransitionTrigger) == 0 &&
         guest::read<uint16_t>(kCommonData + kCommonHudVisibility) == kHudVisibilityAll &&
         !textUp(play);
}

const void *playerOf(const void *play) {
  return guest::read<const void *>(play, kPlayActorCtx + kActorCtxLists +
                                             kActorCatPlayer * kActorListEntrySize +
                                             kActorListHead);
}

// The game's update, the clock at a third of its speed after the Inverted Song of Time.
static void playTick(void *play) {
  const bool slowed = slowClock();
  playGame(play);
  if (slowed) {
    restoreClock();
  }
}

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

// The same, or Link's change of form.
static bool goesOn(void *play, uint32_t ticks) {
  const bool changed = changeForm(play, ticks);
  return skipsTick(play) || changed;
}

// Play_Update, overridden (hooks.s).
void updatePlay(void *play) {
  holdCommonOptions();
  soundTitle();
  updateDebugTools(play);
  updateCutsceneSkip();
  updateSlotItems(play);
  answerText(play);
  updateAutosave(play);
  updateNotebook(play);
  freeOcarinaView(play);
  dropUntakenLook();
  beforeAreaChange(play);
  beforeTownWalk(play);
  beforeFormChange(play, skipAsked(play));
  beforeActionWord(play);
  playTick(play);
  for (uint32_t ticks = 1; goesOn(play, ticks); ++ticks) {
    betweenTicks(play);
    playTick(play);
  }
  afterActionWord(play);
  afterAreaChange(play);
  afterTownWalk(play);
  moveMaskHair(play);
  updateTownRooms(play);
  // As the frame ends: a Skip button left up once Link is free would open the save screen.
  const bool skippable = sceneSkippable(play);
  slotLink().skippable = skippable ? 1 : 0;
  slotLink().tap_skips = skippable && formChanging(play) ? 1 : 0;
}

} // namespace z3dmods::mm3d
