// Saves the game makes of itself, as a statue makes them, at the scene's entrance: once a scene
// change has finished, if its option is on, at the clock's time; and once the Song of Time has
// brought the first day back, as the N64 game does, after the game's own question whether to. That
// one is loaded into the Dawn of the First Day: it is saved as of the moment before it.
#include "../common/guest.hpp"
#include "game.hpp"
#include "options.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

using SaveAtStatueFn = void (*)(void *play, uint16_t entrance);
using StartWriteFn = void (*)(void *writer);
using UpdateWriteFn = int32_t (*)(void *writer);
using StartTextFn = void (*)(void *play, uint32_t text, void *actor);
using MessageStateFn = int32_t (*)(void *messages);
using ShouldAdvanceFn = int32_t (*)(void *play);
using CloseTextFn = void (*)(void *play);
using MessageMgrFn = const void *(*)();

// The option's choices (options.toml).
constexpr uint8_t kAlways = 1;
constexpr uint8_t kNever = 2;

// The final hours: a file saved there could leave no time to play the Song of Time.
bool finalHours(const uint8_t *save) {
  const auto day = guest::read<int32_t>(save, kSaveDay);
  return day > kFinalDay ||
         (day == kFinalDay && guest::read<uint16_t>(save, kSaveTime) < kClockTimeDawn);
}

// "Do you want to save?" in a text box of the game's.
class Question {
public:
  enum class Answer : uint8_t { None, Yes, No };

  [[nodiscard]] bool asked() const {
    return asked_;
  }

  void ask(void *play) {
    asked_ = true;
    guest::function<StartTextFn>(kMessageStartTextbox)(play, kTextAskSave, nullptr);
  }

  Answer answer(void *play) {
    const int32_t state = guest::function<MessageStateFn>(kMessageGetState)(
        static_cast<uint8_t *>(play) + kPlayMessageContext);
    if (state == kMessageStateNone) {
      asked_ = false;
      return Answer::No;
    }
    if (state != kMessageStateChoice ||
        guest::function<ShouldAdvanceFn>(kMessageShouldAdvance)(play) == 0) {
      return Answer::None;
    }
    asked_ = false;
    const auto *window = guest::read<const void *>(guest::function<MessageMgrFn>(kMessageMgrGet)(),
                                                   kMessageMgrWindow);
    const bool yes = guest::read<uint8_t>(window, kMessageWindowAnswer) == 0;
    guest::function<CloseTextFn>(kMessageCloseTextbox)(play);
    return yes ? Answer::Yes : Answer::No;
  }

private:
  bool asked_ = false;
};

void saveHere(void *play, void *writer) {
  const auto entrance = guest::read<uint32_t>(kCommonData + kCommonEntrance) & ~kEntranceLayerMask;
  guest::function<SaveAtStatueFn>(kPlaySaveAtStatue)(play, static_cast<uint16_t>(entrance));
  guest::function<StartWriteFn>(kSaveStartWrite)(writer);
}

// The save has the day and the time the game brings the first dawn from.
void saveBeforeDawn(void *play, void *writer) {
  constexpr uintptr_t kSave = kCommonData + kCommonSave;
  const auto day = guest::read<int32_t>(kSave + kSaveDay);
  const auto time = guest::read<uint16_t>(kSave + kSaveTime);
  guest::write<int32_t>(kSave + kSaveDay, kDayBeforeFirst);
  guest::write<uint16_t>(kSave + kSaveTime, kClockTimeDawn - 1);
  saveHere(play, writer);
  guest::write<int32_t>(kSave + kSaveDay, day);
  guest::write<uint16_t>(kSave + kSaveTime, time);
}

class Autosave {
public:
  void update(void *play) {
    auto *writer = static_cast<uint8_t *>(play) + kPlaySaveWriter;
    // SaveFile_UpdateWrite frees the write's job once it is done, as a statue's wait does.
    const bool writing = guest::read<int16_t>(writer, kSaveWriterState) != kSaveWriterIdle;
    if (writing) {
      guest::function<UpdateWriteFn>(kSaveUpdateWrite)(writer);
    }
    const auto *common = reinterpret_cast<const uint8_t *>(kCommonData);
    if (guest::read<int32_t>(common, kGameMode) != kGameModeNormal ||
        finalHours(common + kCommonSave)) {
      due_ = false;
      return;
    }
    cycleRestarted_ |=
        songOfTime_ && guest::read<int32_t>(common, kCommonSave + kSaveDay) == kDayBeforeFirst;
    if (guest::read<int8_t>(play, kPlayTransitionTrigger) == kTransitionStart) {
      due_ = options().autosave != 0;
      return;
    }
    if (question_.asked()) {
      if (!writing && question_.answer(play) == Question::Answer::Yes) {
        saveBeforeDawn(play, writer);
        playSound(kSfxSaved);
      }
      return;
    }
    if (writing || !inPlainPlay(play)) {
      return;
    }
    const uint8_t restarted = cycleRestarted_ ? options().songOfTimeSave : kNever;
    const bool save = due_;
    due_ = songOfTime_ = cycleRestarted_ = false;
    if (restarted == kAlways) {
      saveBeforeDawn(play, writer);
    } else if (restarted != kNever) {
      question_.ask(play);
    } else if (save) {
      saveHere(play, writer);
    }
  }

  void songOfTimePlayed() {
    songOfTime_ = true;
  }

private:
  // A scene change started in play and no save has followed it yet.
  bool due_ = false;
  // The Song of Time was played, and no plain play since: turned down, or answered with a new
  // cycle.
  bool songOfTime_ = false;
  bool cycleRestarted_ = false;
  Question question_;
};

constinit Autosave autosave;

} // namespace

void songOfTimePlayed() {
  autosave.songOfTimePlayed();
}

void updateAutosave(void *play) {
  autosave.update(play);
}

} // namespace z3dmods::mm3d
