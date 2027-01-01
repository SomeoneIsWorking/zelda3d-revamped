// The port-assets art that stands for a host input, for whoever draws a prompt: the play HUD
// (hud.hpp) and the menus' hints (menu_canvas.hpp).
#pragma once

#include "button_icons.hpp"

#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_mouse.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <utility>

struct SDL_Surface;

namespace z3d::app {

// The file of a set's art in a port-assets copy, and the art drawn at a size; null when the
// file is missing or unreadable (SDL_GetError says why). The caller destroys the surface.
[[nodiscard]] std::filesystem::path setArtFile(const std::filesystem::path &assets,
                                               std::string_view set, std::string_view name);
[[nodiscard]] SDL_Surface *loadSetArt(const std::filesystem::path &assets, std::string_view set,
                                      std::string_view name, int width, int height);

// `art`, an SVG's text, at a size. Null as above.
[[nodiscard]] SDL_Surface *drawnSvg(const std::string &art, int width, int height);

// A picture file (an item's icon) at a size; `width` 0 keeps its shape. Null as above.
[[nodiscard]] SDL_Surface *loadPicture(const std::filesystem::path &file, int width, int height);

// The sets (sets/<set>/<name>.svg): each kind of pad's glyphs, by PadArt and under the same names,
// and the key caps and mouse buttons.
inline constexpr std::array kPadSets{"gamepad-xbox360", "gamepad-playstation"};
[[nodiscard]] constexpr const char *padSet(PadArt art) {
  return kPadSets.at(static_cast<size_t>(art));
}
inline constexpr const char *kKeySet = "keyboard";
// What a finger presses: silhouettes for the touch controls' buttons.
inline constexpr const char *kTouchSet = "touch-controls";
// A key's cap for one character, and the one for a word, this many times as wide as it is tall.
inline constexpr const char *kKeyCap = "cap";
inline constexpr const char *kWideCap = "cap_wide";
inline constexpr float kWideCapAspect = 1.5F;
// A longer word's cap is this much of its height wider than the word.
inline constexpr float kCapWordRoom = 0.7F;
// The texture pack's variant with key caps for the game's prompts (app/setup/install/setup.hpp).
inline constexpr const char *kKeyTextureVariant = "keyboard";
// The one with a PlayStation pad's buttons.
inline constexpr const char *kPlayStationTextureVariant = "playstation";
// And the one that names no button or key, for the touch controls.
inline constexpr const char *kTouchTextureVariant = "touch";

// The glyph of each pad button a prompt can name.
inline constexpr std::array kPadGlyphs{
    std::pair{SDL_GAMEPAD_BUTTON_SOUTH, std::string_view("face_a")},
    std::pair{SDL_GAMEPAD_BUTTON_EAST, std::string_view("face_b")},
    std::pair{SDL_GAMEPAD_BUTTON_WEST, std::string_view("face_x")},
    std::pair{SDL_GAMEPAD_BUTTON_NORTH, std::string_view("face_y")},
    std::pair{SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, std::string_view("lb")},
    std::pair{SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, std::string_view("rb")},
    std::pair{SDL_GAMEPAD_BUTTON_RIGHT_STICK, std::string_view("rs")},
    std::pair{SDL_GAMEPAD_BUTTON_DPAD_UP, std::string_view("dpad_up")},
    std::pair{SDL_GAMEPAD_BUTTON_DPAD_RIGHT, std::string_view("dpad_right")},
    std::pair{SDL_GAMEPAD_BUTTON_DPAD_DOWN, std::string_view("dpad_down")},
    std::pair{SDL_GAMEPAD_BUTTON_DPAD_LEFT, std::string_view("dpad_left")},
    std::pair{SDL_GAMEPAD_BUTTON_START, std::string_view("menu")},
    std::pair{SDL_GAMEPAD_BUTTON_BACK, std::string_view("view")},
    std::pair{SDL_GAMEPAD_BUTTON_GUIDE, std::string_view("guide")}};

// Empty for a button without one.
[[nodiscard]] constexpr std::string_view glyphOf(SDL_GamepadButton button) {
  for (const auto &[pad, glyph] : kPadGlyphs) {
    if (pad == button) {
      return glyph;
    }
  }
  return {};
}

// The glyph of a trigger.
[[nodiscard]] constexpr std::string_view glyphOf(SDL_GamepadAxis trigger) {
  return trigger == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? "lt" : "rt";
}

// The cap of each mouse button a prompt can name (SDL_BUTTON_*), in the key set.
inline constexpr std::array kMouseCaps{
    std::pair{uint8_t{SDL_BUTTON_LEFT}, std::string_view("mouse_left")},
    std::pair{uint8_t{SDL_BUTTON_RIGHT}, std::string_view("mouse_right")},
    std::pair{uint8_t{SDL_BUTTON_MIDDLE}, std::string_view("mouse_middle")}};

} // namespace z3d::app
