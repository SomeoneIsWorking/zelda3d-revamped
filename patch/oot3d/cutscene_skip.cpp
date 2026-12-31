// OoT3D's layout for the Start cutscene skip.
#include "cutscene_script.hpp"
#include "game.hpp"
#include "options.hpp"
#include "../common/cutscene_skip.hpp"
#include "../common/guest.hpp"
#include "play_update.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The game's cutscene interpreter, from hooks.s.
void cutsceneGame(void *play, void *cutscene, const void *script);

namespace {

using CloseTextboxFn = void (*)(void *play);
using MessageStateFn = int32_t (*)();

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

  static bool startPressed(const void *play, const void *cutscene) {
    const auto *save = reinterpret_cast<const void *>(kSaveContext);
    if (guest::read<int32_t>(save, kSaveGameMode) != kGameModeNormal) {
      return false;
    }
    if (guest::read<int32_t>(save, kSaveFileNum) == kFileNumDebug) {
      return false;
    }
    if ((guest::read<uint32_t>(play, kPlayInputPressed) & kButtonsSkip) == 0) {
      return false;
    }
    if (frame(cutscene) <= minimumFrames()) {
      return false;
    }
    return !transitionStarted(play);
  }

  static bool textIsChoice(const void *script, uint16_t frame) {
    return CutsceneScript(script).textIsChoiceAt(frame);
  }

  static bool messageIsChoice(const void * /*play*/) {
    return guest::function<MessageStateFn>(kMessageGetState)() == kMessageStateChoice;
  }

  static void closeMessage(void *play) {
    guest::function<CloseTextboxFn>(kMessageCloseTextbox)(play);
  }

  static void learnSong(const void *script, uint16_t frame) {
    const uint32_t action = CutsceneScript(script).ocarinaActionAt(frame);
    if (action < kOcarinaActionPlaybackFirst || action > kOcarinaActionPlaybackLast) {
      return;
    }
    // The ocarina's order has Saria's Song, Epona's and the Lullaby the other way round.
    constexpr uint32_t kSariasSong = 6;
    constexpr uint32_t kZeldasLullaby = 8;
    uint32_t song = action - kOcarinaActionPlaybackFirst;
    if (song >= kSariasSong && song <= kZeldasLullaby) {
      song = kSariasSong + kZeldasLullaby - song;
    }
    const uint32_t items = kSaveContext + kSaveInventory + kInventoryQuestItems;
    guest::write<uint32_t>(items, guest::read<uint32_t>(items) | 1U << (kQuestSongMinuet + song));
  }

  // Same minimum as the game's title-demo skip: one second of cutscene frames. That skip also
  // requires the in-cutscene flag (0x5043D4+0x18) clear, which blocks every gameplay cutscene.
  static uint32_t minimumFrames() {
    const auto timing = guest::read<uintptr_t>(kGameInfo);
    const auto divisor = guest::read<int16_t>(reinterpret_cast<void *>(timing), kUpdateRate);
    return static_cast<uint32_t>(60.0F / static_cast<float>(divisor) + 0.5F);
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
}

void joinCutsceneSkip() {
  skip.join();
}

bool cutsceneSkipTick() {
  return skip.tick();
}

} // namespace z3dmods::oot3d
