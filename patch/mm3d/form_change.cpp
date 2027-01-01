// A transformation mask put on or taken off, without its scene: with the option Link raises the
// mask where he stands and changes in a flash of light, and a skip changes him at once from any
// point of the scene (docs/plans/0196-mask-transformations.md).
//
// The game's scene is two of Link's actions with his change between them: the first puts the mask
// on, fills the screen and hands Link's update to Player_UpdateFormChange, which frees one form's
// object and reads the other's; Link then starts anew in the second, which ends the scene.
#include "../common/guest.hpp"
#include "game.hpp"
#include "options.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's two actions, from hooks.s.
void formChangeStartGame(void *player, void *play);
void formChangeEndGame(void *player, void *play);

namespace {

using PlayerFn = void (*)(void *player, void *play);
using SoundFn = void (*)(void *player, uint32_t sound);
using StopSoundFn = void (*)(uint32_t sound);
using VoidFn = void (*)();

// The second action counts through its animation, of about 60 updates.
constexpr uint32_t kMostEndSteps = 300;
// Player_UpdateFormChange waits three calls for the last picture, then for the two objects.
constexpr uint32_t kMostChangeSteps = 300;

// The start, Link anew, the end, and the one he runs on in.
constexpr uint32_t kMostTicks = 4;

// The quick change: the first of the scene's steps, until the mask is at his face, this many a
// tick; then the light, which comes up over the last ticks of them and goes from its brightest.
constexpr int8_t kRaiseSteps = 20;
constexpr int8_t kStepsATick = 2;
constexpr int16_t kFlash = 200;
constexpr int16_t kFlashUp = 70;
constexpr int16_t kFlashDown = 25;
constexpr int16_t kFlashShade = 220; // the scene's

enum class Phase : uint8_t {
  None,
  Raises, // the mask, where he stands
  Quick,  // under way without its scene
  Ended,  // in this tick, and he was running: the scene's ticks took the stick from him
  Runs,   // in this tick he does again
};

struct FormChange {
  Phase phase;
  float speed; // what Link had as it began, for him to run on with; 0 in the game's own scene
  int16_t yaw;
  uintptr_t stands; // his action once it ended
};

FormChange change;
int16_t flash; // how bright the screen's light is, 0 without

uintptr_t actionOf(const void *player) {
  return guest::read<uintptr_t>(player, kPlayerAction);
}

bool changesObject(const void *player) {
  return guest::read<uintptr_t>(player, kActorUpdate) == kPlayerUpdateFormChange;
}

bool changing(const void *player) {
  const uintptr_t action = actionOf(player);
  return action == kPlayerActionFormChange || action == kPlayerActionFormChangeEnd ||
         changesObject(player);
}

bool swims(const void *player) {
  return (guest::read<uint32_t>(player, kPlayerStateFlags1) & kPlayerState1Swimming) != 0;
}

void fill(int16_t alpha) {
  const auto regs = guest::read<uintptr_t>(kRegs);
  guest::write<int16_t>(regs + kRegFillScreen, alpha > 0 ? 1 : 0);
  guest::write<int16_t>(regs + kRegFillScreenRed, kFlashShade);
  guest::write<int16_t>(regs + kRegFillScreenGreen, kFlashShade);
  guest::write<int16_t>(regs + kRegFillScreenBlue, kFlashShade);
  guest::write<int16_t>(regs + kRegFillScreenAlpha, alpha);
}

// Whether the mask is at his face.
bool raise(void *player, void *play) {
  auto step = guest::read<int8_t>(player, kPlayerActionStep);
  for (int8_t i = 0; i < kStepsATick && step < kRaiseSteps; ++i) {
    guest::write<int8_t>(player, kPlayerActionStep, ++step);
    guest::function<PlayerFn>(kPlayerStepFormChange)(play, player);
  }
  const auto left = static_cast<int16_t>((kRaiseSteps - step) / kStepsATick);
  flash = static_cast<int16_t>(kFlash - left * kFlashUp);
  fill(flash > 0 ? flash : 0);
  return left == 0;
}

// What the first action does once its fill covers the screen (0x1EB1BC in 1.1).
void leaveForm(void *player) {
  const auto form = guest::read<uint8_t>(kCommonData + kCommonSave + kSavePlayerForm);
  guest::write<uintptr_t>(player, kActorUpdate, kPlayerUpdateFormChange);
  guest::write<uintptr_t>(player, kActorDraw, 0);
  guest::write<int8_t>(player, kPlayerActionStep, 0);
  const auto was = guest::read<uint8_t>(player, kPlayerForm);
  if (swims(player) &&
      (was == kPlayerFormFierceDeity || was == kPlayerFormZora || was == kPlayerFormHuman)) {
    // The water stands as high on the next form as on this one.
    const auto old = guest::read<uintptr_t>(player, kPlayerAgeProperties);
    const uintptr_t next = kPlayerAgeTable + form * kPlayerAgeSize;
    constexpr uint32_t kHeight = kActorWorld + sizeof(float);
    guest::write(player, kHeight,
                 guest::read<float>(player, kHeight) + guest::read<float>(old + kPlayerAgeSwim) -
                     guest::read<float>(next + kPlayerAgeSwim));
  }
  guest::function<VoidFn>(kMotionBlurStop)();
  if (form != kPlayerFormHuman) {
    const auto seen = guest::read<uint16_t>(kFormSeenFlags + form * sizeof(uint16_t));
    const uintptr_t flags = kCommonData + kCommonWeekEvents + (seen >> 8U);
    guest::write<uint8_t>(flags, static_cast<uint8_t>(guest::read<uint8_t>(flags) | seen));
  }
}

} // namespace

// Link's action as a mask goes on or comes off, overridden (hooks.s).
void formChangeStart(void *player, void *play) {
  if (change.phase != Phase::Quick && options().quickMasks == 0) {
    formChangeStartGame(player, play);
    return;
  }
  if (change.phase != Phase::Quick) {
    change.phase = Phase::Raises;
    if (!raise(player, play)) {
      return;
    }
    change.phase = Phase::Quick;
  }
  constexpr uint32_t kVoices[] = {kSoundMaskOnVoice, kSoundMaskOnScream, kSoundMaskOffVoice};
  for (const uint32_t voice : kVoices) {
    guest::function<StopSoundFn>(kSoundStop)(voice);
  }
  guest::function<SoundFn>(kPlayerPlaySound)(player, kSoundFormFlash);
  fill(0);
  leaveForm(player);
}

// His action once he is changed, overridden (hooks.s): run to its end in one go.
void formChangeEnd(void *player, void *play) {
  formChangeEndGame(player, play);
  if (change.phase != Phase::Quick) {
    return;
  }
  for (uint32_t i = 0; i < kMostEndSteps && actionOf(player) == kPlayerActionFormChangeEnd; ++i) {
    formChangeEndGame(player, play);
  }
  change.phase = change.speed != 0.0F && !swims(player) ? Phase::Ended : Phase::None;
  change.stands = actionOf(player);
  if (flash > 0) {
    fill(flash);
  }
}

bool formChanging(const void *play) {
  const void *const player = playerOf(play);
  return player != nullptr && changing(player);
}

void beforeFormChange(void *play, bool skips) {
  const void *const player = playerOf(play);
  if (player == nullptr) {
    return;
  }
  if (!changing(player)) {
    if (flash > 0) {
      flash = static_cast<int16_t>(flash > kFlashDown ? flash - kFlashDown : 0);
      fill(flash);
    }
    change = {.phase = Phase::None,
              .speed = options().quickMasks != 0 ? guest::read<float>(player, kPlayerSpeed) : 0.0F,
              .yaw = guest::read<int16_t>(player, kPlayerYaw),
              .stands = 0};
  } else if (skips) {
    change.phase = Phase::Quick;
  }
}

// After a tick: whether the next one is to run in this frame too, so that the change is done in the
// frame it starts in: Link starts anew in one tick, stands in the next, and runs on in the third.
bool changeForm(void *play, uint32_t ticks) {
  auto *const player = const_cast<void *>(playerOf(play));
  if (player == nullptr || ticks > kMostTicks) {
    return false;
  }
  if (change.phase == Phase::Ended) {
    change.phase = Phase::Runs;
    return true;
  }
  if (change.phase == Phase::Runs) {
    change.phase = Phase::None;
    // With the stick still pushed.
    if (actionOf(player) != change.stands) {
      guest::write(player, kPlayerSpeed, change.speed);
      guest::write(player, kPlayerYaw, change.yaw);
    }
    return false;
  }
  if (change.phase != Phase::Quick) {
    return false;
  }
  // One form's object for the other's, which the game spreads over several ticks behind its fill.
  for (uint32_t i = 0; i < kMostChangeSteps && changesObject(player); ++i) {
    guest::function<PlayerFn>(kPlayerUpdateFormChange)(player, play);
    waitForObjects(play);
  }
  return true;
}

} // namespace z3dmods::mm3d
