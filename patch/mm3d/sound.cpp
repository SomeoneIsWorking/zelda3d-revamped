// The console's sound setting is kept, and a sound before the title screen says the patch runs.
#include "../common/guest.hpp"
#include "game.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's Sound_SetOutputMode, from hooks.s.
void setSoundOutputGame(void *sound, uint32_t mode);

using SfxFn = void (*)(uint32_t sound);

void playSound(uint32_t sound) {
  guest::function<SfxFn>(kSfxPlaySystem)(sound);
}

namespace {
constinit bool titleHeard = false;
} // namespace

void soundTitle() {
  if (!titleHeard && guest::read<int32_t>(kCommonData + kGameMode) != kGameModeNormal) {
    titleHeard = true;
    playSound(kSfxSaved);
  }
}

// Sound_SetOutputMode, overridden (hooks.s): the game calls it once, with surround, over the
// console's setting its sound library has just read.
void setSoundOutput(void *sound, uint32_t /*mode*/) {
  setSoundOutputGame(sound, guest::read<uint8_t>(kSoundSystem + kSoundSystemOutputMode));
}

} // namespace z3dmods::mm3d
