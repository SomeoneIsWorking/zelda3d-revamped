#include "player.hpp"

#include "asked_name.hpp"
#include "emulator.hpp"
#include "fast_forward.hpp"
#include "game_options.hpp"
#include "game_window.hpp"
#include "mod_swap.hpp"
#include "pad_input.hpp"
#include "slot_link.hpp"
#include "speed_request.hpp"
#include "frame_interpolation.hpp"

#include <lucent/log.h>

namespace z3d::app {

Player::Left Player::run() {
  // The key that left the picker or a screen over the game would otherwise press something.
  do {
    (void)window_.pollMenu([](const SDL_Event &) {
    });
  } while (pad_.gameInputHeld() && !window_.closeRequested());
  (void)window_.takeMenuRequest();
  (void)window_.takeReportRequest();
  (void)window_.takeSettingsRequest();
  (void)link_.takeOptionsRequest();
  (void)window_.takeFastRequest();
  fast_.setRunning(true);
  interpolate();
  (void)emulator_.takePacing();
  emulator_.restartFlips();
  auto report = std::chrono::steady_clock::now() + kPacingReport;
  // The core paces itself (frame limit) and reads the pad through the window's event pump.
  Left left = Left::Closed;
  SpeedRequest speed;
  while (!window_.closeRequested()) {
    if (window_.takeMenuRequest()) {
      left = Left::Menu;
      break;
    }
    // Escape goes back out of a pause screen, as B does, and out of an aim; elsewhere in play it
    // opens the options.
    bool settings = window_.takeSettingsRequest();
    if (settings && window_.settingsByKey()) {
      if (link_.screenUp()) {
        pad_.pressBack();
        settings = false;
      } else if (pad_.leaveLook()) {
        settings = false;
      }
    }
    if (settings || link_.takeOptionsRequest()) {
      left = Left::Settings;
      break;
    }
    if (boots_ && boots_()) {
      left = Left::Boot;
      break;
    }
    if (name_.waiting()) {
      left = Left::Keyboard;
      break;
    }
    if (window_.takeReportRequest()) {
      // The frame the player is looking at, both screens, for the report.
      emulator_.runFrames(1, Emulator::Capture::Screens);
      left = Left::Report;
      break;
    }
    if (window_.takeFastRequest()) {
      fast_.toggle();
      interpolate();
    }
    if (commands_) {
      commands_();
    }
    emulator_.runFrames(1, recorder_ ? Emulator::Capture::Top : Emulator::Capture::None);
    speed.shown();
    if (recorder_) {
      recorder_->add(emulator_.frame());
    }
    swapMods();
    if (std::chrono::steady_clock::now() >= report) {
      lucent::info("z3d", "pacing {}", emulator_.takePacing().text());
      lucent::info("z3d", "interpolation {}", interpolation_.takeOutcomes());
      report += kPacingReport;
    }
  }
  interpolation_.setMode(FrameInterpolation::Mode::Off);
  fast_.setRunning(false);
  return left;
}

void Player::interpolate() {
  const bool wanted = options_.frameInterpolation() && !fast_.on();
  const bool interpolating =
      interpolation_.setMode(wanted ? FrameInterpolation::Mode::On : FrameInterpolation::Mode::Off);
  lucent::info("z3d", "frame interpolation {}", interpolating && wanted ? "on" : "off");
}

void Player::swapMods() {
  const std::optional<ModKey> key = window_.takeModKey();
  if (!key) {
    return;
  }
  if (*key == ModKey::ToggleTextures) {
    mods_.setTextures(!mods_.texturesOn());
    return;
  }
  // A failed swap leaves the game as it was, options included.
  if (mods_.setPatch(*key == ModKey::ReloadPatch || !mods_.patchOn())) {
    options_.apply(emulator_, pad_);
  }
}

} // namespace z3d::app
