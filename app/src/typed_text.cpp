#include "typed_text.hpp"

#include <SDL3/SDL.h>

namespace z3d::app {
namespace {

bool drawable(uint32_t character) {
  constexpr uint32_t kSpace = 0x20;
  return (character >= kSpace && character < 0x7F) || (character > 0xA0 && character <= 0xFF);
}

} // namespace

std::vector<uint16_t> typedCharacters(const SDL_Event &event) {
  std::vector<uint16_t> found;
  if (event.type != SDL_EVENT_TEXT_INPUT) {
    return found;
  }
  const char *rest = event.text.text;
  while (*rest != '\0') {
    if (const uint32_t character = SDL_StepUTF8(&rest, nullptr); drawable(character)) {
      found.push_back(static_cast<uint16_t>(character));
    }
  }
  return found;
}

TypedText::TypedText(SDL_Window *window) : window_(window) {
  SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "0");
  SDL_StartTextInput(window_);
}

TypedText::~TypedText() {
  SDL_StopTextInput(window_);
  SDL_ResetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD);
}

} // namespace z3d::app
