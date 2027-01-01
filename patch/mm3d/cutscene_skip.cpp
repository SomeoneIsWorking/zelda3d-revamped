// MM3D's layout for the Start cutscene skip.
#include "cutscene_script.hpp"
#include "game.hpp"
#include "ocarina_songs.hpp"
#include "options.hpp"
#include "../common/cutscene_skip.hpp"
#include "../common/guest.hpp"
#include "play_update.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's cutscene interpreter, from hooks.s.
void cutsceneGame(void *play, void *cutscene, const void *script);

namespace {

using CloseTextboxFn = void (*)();
using MessageStateFn = int32_t (*)(void *messageContext);

struct Game {
  static bool enabled() {
    return options().cutsceneSkip != 0;
  }

  static void interpret(void *play, void *cutscene, const void *script) {
    cutsceneGame(play, cutscene, script);
  }

  static bool running(const void *cutscene) {
    return guest::read<uint8_t>(cutscene, kCsState) == kCsStateRunning;
  }

  static bool settingUp(const void *cutscene) {
    return guest::read<uint8_t>(cutscene, kCsState) == kCsStateSetup;
  }

  static uint16_t frame(const void *cutscene) {
    return guest::read<uint16_t>(cutscene, kCsFrames);
  }

  static bool transitionStarted(const void *play) {
    return guest::read<int8_t>(play, kPlayTransitionTrigger) == kTransitionStart;
  }

  static bool startPressed(const void *play, const void * /*cutscene*/) {
    const auto *common = reinterpret_cast<const void *>(kCommonData);
    if (guest::read<int32_t>(common, kGameMode) != kGameModeNormal) {
      return false;
    }
    if ((guest::read<uint32_t>(play, kPlayInputPressed) & kButtonsSkip) == 0) {
      return false;
    }
    return !transitionStarted(play);
  }

  static bool textIsChoice(const void *script, uint16_t frame) {
    return CutsceneScript(script).textIsChoiceAt(frame);
  }

  static bool messageIsChoice(void *play) {
    auto *messages = static_cast<uint8_t *>(play) + kPlayMessageContext;
    return guest::function<MessageStateFn>(kMessageGetState)(messages) == kMessageStateChoice;
  }

  static void closeMessage(void * /*play*/) {
    guest::function<CloseTextboxFn>(kMessageCloseTextbox)();
  }

  static void learnSong(const void *script, uint16_t frame) {
    const uint32_t action = CutsceneScript(script).ocarinaActionAt(frame);
    if (action >= kOcarinaActionPromptFirst) {
      songs::learn(action - kOcarinaActionPromptFirst);
    }
  }
};

constinit CutsceneSkip<Game> skip;

} // namespace

// The cutscene interpreter, overridden (hooks.s).
void stepCutscene(void *play, void *cutscene, const void *script) {
  skip.step(play, cutscene, script);
}

void updateCutsceneSkip() {
  skip.beginFrame();
  // The ocarina comes with the Song of Time. A file whose scene an earlier version skipped lacks
  // it, and stays on the clock tower (docs/issues/0188).
  if (guest::read<uint8_t>(kCommonData + kCommonSave + kSaveItems + kSlotOcarina) != kItemNone) {
    songs::learn(songs::kSongOfTime);
  }
}

void joinCutsceneSkip() {
  skip.join();
}

bool cutsceneSkipTick() {
  return skip.tick();
}

} // namespace z3dmods::mm3d
