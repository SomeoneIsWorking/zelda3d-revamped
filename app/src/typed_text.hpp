// Text typed on a real keyboard for a game's own font.
#pragma once

union SDL_Event;
struct SDL_Window;

#include <cstdint>
#include <vector>

namespace z3d::app {

// The characters a text event brings that a 3DS game's font draws: Latin-1's printable ones.
[[nodiscard]] std::vector<uint16_t> typedCharacters(const SDL_Event &event);

// Text events for the window while it lives. The keys are on the screen already, so a touch
// system's own keyboard, which would cover them, stays away.
class TypedText {
public:
  explicit TypedText(SDL_Window *window);
  ~TypedText();
  TypedText(const TypedText &) = delete;
  TypedText &operator=(const TypedText &) = delete;
  TypedText(TypedText &&) = delete;
  TypedText &operator=(TypedText &&) = delete;

private:
  SDL_Window *window_;
};

} // namespace z3d::app
