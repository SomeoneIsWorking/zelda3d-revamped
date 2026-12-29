#include "keyboard_screen.hpp"

#include "game_window.hpp"
#include "keyboard_applet.hpp"
#include "menu_canvas.hpp"
#include "pad_input.hpp"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <string_view>
#include <utility>

namespace z3d::app {
namespace {

constexpr size_t kColumns = 10;
constexpr std::array<std::string_view, 4> kCharacters{"1234567890", "qwertyuiop", "asdfghjkl'",
                                                      "zxcvbnm.-!"};
constexpr size_t kWideRow = kCharacters.size();
constexpr size_t kRows = kWideRow + 1;

enum class Wide : uint8_t { Shift, Space, Delete, Confirm };
struct WideKey {
  Wide does;
  const char *word;
  size_t column;
  size_t columns;
};
constexpr std::array<WideKey, 4> kWide{{{Wide::Shift, "Shift", 0, 2},
                                        {Wide::Space, "Space", 2, 4},
                                        {Wide::Delete, "Delete", 6, 2},
                                        {Wide::Confirm, "OK", 8, 2}}};

const WideKey &wideAt(size_t column) {
  return *std::ranges::find_if(kWide, [column](const WideKey &key) {
    return column < key.column + key.columns;
  });
}

constexpr const char *kHeading = "Name";
// Shares of the window's height, but for the widths' caps.
constexpr float kHeadingTop = 0.08F;
constexpr float kFieldTop = 0.19F;
constexpr float kFieldSize = 1.0F / 13.0F;
constexpr float kStatusTop = 0.31F;
constexpr float kGridTop = 0.38F;
constexpr float kHintsTop = 0.92F;
constexpr float kWordSize = 1.0F / 24.0F;
constexpr float kKeyPitch = 0.1F;
constexpr float kGridWidthShare = 0.9F;
constexpr float kKeyGap = 0.08F;
constexpr uint8_t kSpace = 0x20;

// What a 3DS game's own font draws: Latin-1's printable characters.
bool drawable(uint32_t character) {
  return (character >= kSpace && character < 0x7F) || (character > 0xA0 && character <= 0xFF);
}

const char *refusal(Frontend::ValidationError error) {
  using Frontend::ValidationError;
  switch (error) {
  case ValidationError::EmptyInputNotAllowed:
  case ValidationError::BlankInputNotAllowed:
    return "Enter at least one letter";
  case ValidationError::MaxLengthExceeded:
    return "That is too long";
  case ValidationError::FixedLengthRequired:
    return "That is too short";
  case ValidationError::MaxDigitsExceeded:
    return "That has too many digits";
  default:
    return "The game does not take that";
  }
}

} // namespace

KeyboardScreen::KeyboardScreen(const MenuCanvas &canvas, GameWindow &window, const PadInput &pad,
                               KeyboardApplet &applet, const std::string &offered)
    : canvas_(canvas), window_(window), pad_(pad), applet_(applet), status_(applet.error()) {
  for (const char character : offered.substr(0, applet_.asked().max_text_length)) {
    characters_.emplace_back(1, character);
  }
  // The keys are on the screen already: a touch system's own keyboard would cover them.
  SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "0");
  SDL_StartTextInput(window_.sdlWindow());
}

KeyboardScreen::~KeyboardScreen() {
  SDL_StopTextInput(window_.sdlWindow());
  SDL_ResetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD);
}

std::string KeyboardScreen::text() const {
  std::string joined;
  for (const std::string &character : characters_) {
    joined += character;
  }
  return joined;
}

void KeyboardScreen::insert(const std::string &character) {
  status_.clear();
  if (std::exchange(offered_, false)) {
    characters_.clear();
  }
  if (characters_.size() < applet_.asked().max_text_length) {
    characters_.push_back(character);
    shift_ = false;
  }
}

void KeyboardScreen::erase() {
  status_.clear();
  if (std::exchange(offered_, false)) {
    characters_.clear();
  } else if (!characters_.empty()) {
    characters_.pop_back();
  }
  shift_ = characters_.empty();
}

void KeyboardScreen::confirm() {
  if (const auto refused = applet_.confirm(text()); refused != Frontend::ValidationError::None) {
    status_ = refusal(refused);
  }
}

void KeyboardScreen::cancel() {
  if (applet_.cancellable()) {
    applet_.cancel();
  }
}

void KeyboardScreen::typed(const SDL_Event &event) {
  if (event.type == SDL_EVENT_TEXT_INPUT) {
    const char *rest = event.text.text;
    while (*rest != '\0') {
      const char *start = rest;
      if (drawable(SDL_StepUTF8(&rest, nullptr))) {
        insert(std::string(start, rest));
      }
    }
  } else if (event.type == SDL_EVENT_KEY_DOWN) {
    const bool enter =
        event.key.scancode == SDL_SCANCODE_RETURN || event.key.scancode == SDL_SCANCODE_KP_ENTER;
    if (event.key.scancode == SDL_SCANCODE_BACKSPACE) {
      erase();
    } else if (enter && !event.key.repeat && (event.key.mod & SDL_KMOD_ALT) == 0) {
      confirm();
    }
  }
}

std::string KeyboardScreen::word(Place place) const {
  if (place.row == kWideRow) {
    return wideAt(place.column).word;
  }
  const char character = kCharacters.at(place.row).at(place.column);
  return {shift_ ? static_cast<char>(std::toupper(static_cast<unsigned char>(character)))
                 : character};
}

void KeyboardScreen::press(Place place) {
  if (place.row != kWideRow) {
    insert(word(place));
    return;
  }
  switch (wideAt(place.column).does) {
  case Wide::Shift:
    shift_ = !shift_;
    break;
  case Wide::Space:
    insert(" ");
    break;
  case Wide::Delete:
    erase();
    break;
  case Wide::Confirm:
    confirm();
    break;
  }
}

void KeyboardScreen::move(const Step &step) {
  at_.row = (at_.row + kRows + static_cast<size_t>(step.rows + static_cast<int>(kRows))) % kRows;
  if (step.columns == 0) {
    return;
  }
  // Over a wide key, from its far edge.
  if (at_.row == kWideRow) {
    const WideKey &key = wideAt(at_.column);
    at_.column = step.columns > 0 ? key.column + key.columns - 1 : key.column;
  }
  at_.column = (at_.column + (step.columns > 0 ? 1 : kColumns - 1)) % kColumns;
}

SDL_FRect KeyboardScreen::area(Place place) const {
  const SDL_FPoint size = canvas_.size();
  const float pitch = std::min(size.y * kKeyPitch, size.x * kGridWidthShare / kColumns);
  const float gap = pitch * kKeyGap;
  size_t column = place.column;
  size_t columns = 1;
  if (place.row == kWideRow) {
    const WideKey &key = wideAt(column);
    column = key.column;
    columns = key.columns;
  }
  return {(size.x - pitch * kColumns) / 2.0F + static_cast<float>(column) * pitch + gap,
          size.y * kGridTop + static_cast<float>(place.row) * pitch + gap,
          static_cast<float>(columns) * pitch - 2.0F * gap, pitch - 2.0F * gap};
}

void KeyboardScreen::run() {
  (void)window_.takeMenuRequest();
  (void)window_.takeSettingsRequest();
  lucent::info("menu", "keyboard: open, {} characters, offers {}", applet_.asked().max_text_length,
               text());
  MenuMeter meter(canvas_, "keyboard");
  MenuPad before = pad_.padMenu();
  while (applet_.waiting() && !window_.closeRequested()) {
    const std::vector<SDL_FPoint> clicks = window_.pollMenu([this](const SDL_Event &event) {
      if (applet_.waiting()) {
        typed(event);
      }
    });
    const MenuPad now = pad_.padMenu();
    const auto pressed = [&](bool MenuPad::*button) {
      return applet_.waiting() && now.*button && !(before.*button);
    };
    move({static_cast<int>(pressed(&MenuPad::right)) - static_cast<int>(pressed(&MenuPad::left)),
          static_cast<int>(pressed(&MenuPad::down)) - static_cast<int>(pressed(&MenuPad::up))});
    if (pressed(&MenuPad::a)) {
      press(at_);
    }
    if (pressed(&MenuPad::b)) {
      if (characters_.empty()) {
        cancel();
      } else {
        erase();
      }
    }
    if (pressed(&MenuPad::x)) {
      shift_ = !shift_;
    }
    if (pressed(&MenuPad::y)) {
      insert(" ");
    }
    if (pressed(&MenuPad::start)) {
      confirm();
    }
    before = now;
    for (const SDL_FPoint &click : clicks) {
      for (size_t row = 0; row < kRows; ++row) {
        for (size_t column = 0; column < kColumns; ++column) {
          const Place place{row, column};
          const bool first = row != kWideRow || wideAt(column).column == column;
          const SDL_FRect rect = area(place);
          if (first && applet_.waiting() && SDL_PointInRectFloat(&click, &rect)) {
            press(place);
          }
        }
      }
    }
    const bool escaped = window_.takeSettingsRequest();
    if ((window_.takeMenuRequest() || escaped) && applet_.waiting()) {
      cancel();
    }
    draw();
    meter.frame();
  }
  lucent::info("menu", "keyboard: closed");
}

void KeyboardScreen::draw() {
  const SDL_FPoint size = canvas_.size();
  const bool byPad = pad_.lastDevice() == HostDevice::Pad;
  canvas_.clear();
  const auto centred = [&](TTF_Font *font, const std::string &line, Rgb color, SDL_FPoint middle) {
    TTF_Text *made = canvas_.label(font, line, color);
    const SDL_FPoint extent = textSize(made);
    canvas_.draw(made, middle.x - extent.x / 2.0F, middle.y - extent.y / 2.0F);
  };
  const float wordSize = std::min(size.y * kWordSize, size.x * kWordSize);
  TTF_Font *words = canvas_.font(wordSize);
  centred(words, kHeading, kMenuDim, {size.x / 2.0F, size.y * kHeadingTop});
  centred(canvas_.font(std::min(size.y, size.x) * kFieldSize), offered_ ? text() : text() + "_",
          offered_ ? kMenuSelected : kMenuText, {size.x / 2.0F, size.y * kFieldTop});
  if (!status_.empty()) {
    centred(words, status_, kMenuSelected, {size.x / 2.0F, size.y * kStatusTop});
  }
  for (size_t row = 0; row < kRows; ++row) {
    for (size_t column = 0; column < kColumns; ++column) {
      if (row == kWideRow && wideAt(column).column != column) {
        continue;
      }
      const Place place{row, column};
      const bool chosen =
          byPad && at_.row == row &&
          (row == kWideRow ? wideAt(at_.column).column == column : at_.column == column);
      const SDL_FRect rect = area(place);
      canvas_.fill(chosen ? kMenuSelected : kMenuTile, rect);
      const bool on = row == kWideRow && shift_ && wideAt(column).does == Wide::Shift;
      const Rgb ink = chosen ? kMenuBackground : on ? kMenuSelected : kMenuText;
      centred(words, word(place), ink, {rect.x + rect.w / 2.0F, rect.y + rect.h / 2.0F});
    }
  }
  std::vector<Hint> hints;
  const auto key = [](SDL_Scancode code) {
    Prompt prompt;
    prompt.key = code;
    return prompt;
  };
  if (byPad) {
    hints = {{{PadInput::menuPrompt(&MenuPad::a)}, "Type"},
             {{PadInput::menuPrompt(&MenuPad::x)}, "Shift"},
             {{PadInput::menuPrompt(&MenuPad::y)}, "Space"},
             {{PadInput::menuPrompt(&MenuPad::start)}, "OK"}};
    if (!characters_.empty() || applet_.cancellable()) {
      hints.push_back(
          {{PadInput::menuPrompt(&MenuPad::b)}, characters_.empty() ? "Cancel" : "Delete"});
    }
  } else if (pad_.lastDevice() == HostDevice::Touch) {
    // The grid's own keys do the rest.
    if (applet_.cancellable()) {
      hints = {{{key(kSettingsKey)}, "Cancel"}};
    }
  } else {
    hints = {{{key(SDL_SCANCODE_RETURN)}, "OK"}, {{key(SDL_SCANCODE_BACKSPACE)}, "Delete"}};
    if (applet_.cancellable()) {
      hints.push_back({{key(kSettingsKey)}, "Cancel"});
    }
  }
  canvas_.hints(hints, pad_.lastDevice(), {size.x / 2.0F, size.y * kHintsTop}, wordSize,
                size.x * kGridWidthShare, true);
  canvas_.present();
}

} // namespace z3d::app
