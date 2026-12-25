#include "players_data.hpp"

#include "base/player_storage.hpp"

#include <SDL3/SDL.h>
#include <lucent/log.h>

#include <array>
#include <string>

namespace z3d::app {
namespace {

constexpr const char *kTitle = "Zelda3D: Revamped";

// Whether to go on without the folder that is not there.
bool goesWithout(const std::string &folder) {
  constexpr std::array kButtons{
      SDL_MessageBoxButtonData{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT |
                                   SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT,
                               0, "Close"},
      SDL_MessageBoxButtonData{0, 1, "Start without them"},
  };
  const std::string text = "Your saves and settings are in " + folder +
                           ", which is not there now. If it is on another drive, connect it and "
                           "start again. Started without them, the app begins anew.";
  const SDL_MessageBoxData box{
      SDL_MESSAGEBOX_WARNING, nullptr, kTitle, text.c_str(), static_cast<int>(kButtons.size()),
      kButtons.data(),        nullptr};
  int pressed = 0;
  return SDL_ShowMessageBox(&box, &pressed) && pressed == 1;
}

} // namespace

std::optional<std::filesystem::path> playersData(const setup_ui::DataPlace &place) {
  const bool moving = place.chosen();
  if (const std::string failed = place.settle(); !failed.empty()) {
    lucent::error("z3d", "data: {}", failed);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING, kTitle, failed.c_str(), nullptr);
  } else if (moving) {
    lucent::info("z3d", "data: moved to {}", setup::shownFolder(place.current()));
  }
  if (place.missing()) {
    const std::string folder = setup::shownFolder(place.current());
    lucent::error("z3d", "data: {} is not there", folder);
    if (!goesWithout(folder)) {
      return std::nullopt;
    }
    place.forget();
  }
  return place.current();
}

} // namespace z3d::app
