#include "name_keyboard.hpp"

#include "asked_name.hpp"
#include "emulator.hpp"
#include "game_window.hpp"
#include "hud.hpp"
#include "pad_input.hpp"
#include "typed_text.hpp"

#include <SDL3/SDL.h>
#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

namespace z3d::app {
namespace {

constexpr const char *kSet = "stone-keyboard";
constexpr SDL_FPoint kScreen{320.0F, 240.0F};
constexpr float kPitch = 26.0F;
constexpr float kKey = 24.0F;
constexpr float kLeft = 5.0F;
constexpr float kRowsTop = 66.0F;
constexpr SDL_FRect kPlate{17.0F, 1.0F, 286.0F, 33.0F};
constexpr SDL_FRect kPanel{-1.0F, 35.0F, 322.0F, 166.0F};
constexpr SDL_FRect kFirstLetter{75.0F, 7.0F, 20.0F, 20.0F};
constexpr float kLetterPitch = 22.0F;
constexpr SDL_FPoint kArrow{16.0F, 14.0F};
constexpr float kCorner = 10.0F;
// How far the cursor's corners stand out of the key.
constexpr float kCornerOut = 1.0F;
// Capitals' heights.
constexpr float kKeyCapital = 11.5F;
constexpr float kLetterCapital = 9.0F;
constexpr float kWordCapital = 10.0F;
constexpr float kSpaceCapital = 8.5F;
constexpr float kShiftCapital = 7.0F;
constexpr float kCapsCapital = 5.5F;
// The page that is up, and a key that is on, are darker.
constexpr float kChosen = 0.45F;
constexpr uint64_t kFadeIn = 230;
// The lit box of the next letter comes and goes in this time.
constexpr uint64_t kBlink = 2000;

struct Row {
  float x;
  std::u16string_view letters;
  std::u16string_view raised;
};
// Ocarina's first page, by the keys of an American keyboard.
constexpr std::array kFirstPage{Row{kLeft, u"1234567890-=", u"!@#$%^&*()_+"},
                                Row{18.0F, u"qwertyuiop", u"QWERTYUIOP"},
                                Row{31.0F, u"asdfghjkl", u"ASDFGHJKL"},
                                Row{44.0F, u"zxcvbnm,./", u"ZXCVBNM<>?"},
                                Row{57.0F, u";'", u":\""},
                                Row{239.0F, u"[]", u"{}"}};
// Which line of keys each of them is.
constexpr std::array kFirstLines{0, 1, 2, 3, 4, 4};
// And its second, but for the letters Latin-1 has not.
constexpr std::array<std::u16string_view, 5> kSecondPage{
    u"àáâäæèéêëìí", u"îïòóôöøùúûü", u"çñßÀÁÂÄÆÈÉÊ", u"ËÌÍÎÏÒÓÔÖØÙ", u"ÚÛÜÇÑ¡¿¢£"};

std::string utf8(uint16_t letter) {
  std::array<char, 4> bytes{};
  const char *end = SDL_UCS4ToUTF8(letter, bytes.data());
  return {bytes.data(), static_cast<size_t>(end - bytes.data())};
}

SDL_FPoint middle(const SDL_FRect &at) {
  return {at.x + at.w / 2.0F, at.y + at.h / 2.0F};
}

} // namespace

std::vector<NameKeyboard::Key> NameKeyboard::keysOf(size_t page) {
  std::vector<Key> keys;
  const auto line = [](size_t row) {
    return kRowsTop + kPitch * static_cast<float>(row);
  };
  const auto add = [&](const Row &row, size_t onLine) {
    for (size_t i = 0; i < row.letters.size(); ++i) {
      const SDL_FRect at{row.x + kPitch * static_cast<float>(i), line(onLine), kKey, kKey};
      keys.push_back({.does = Does::Type,
                      .at = at,
                      .label = {},
                      .capital = kKeyCapital,
                      .letter = row.letters[i],
                      .raised = row.raised[i]});
    }
  };
  if (page == 0) {
    for (size_t i = 0; i < kFirstPage.size(); ++i) {
      add(kFirstPage[i], static_cast<size_t>(kFirstLines[i]));
    }
    keys.push_back({Does::Caps, {kLeft, line(2), kKey, kKey}, "key_caps", "Caps", kCapsCapital});
    keys.push_back(
        {Does::Shift, {kLeft, line(3), 36.0F, kKey}, "key_shift", "Shift", kShiftCapital});
    keys.push_back(
        {Does::Space, {109.0F, line(4), 127.0F, kKey}, "key_space", "Space", kSpaceCapital});
  } else {
    for (size_t i = 0; i < kSecondPage.size(); ++i) {
      add({kLeft, kSecondPage.at(i), kSecondPage.at(i)}, i);
    }
    keys.push_back({Does::Space, {293.0F, 145.0F, 22.0F, 47.0F}, "key_delete", {}});
  }
  keys.push_back({Does::Delete, {293.0F, 93.0F, 22.0F, 47.0F}, "key_delete", {}});
  constexpr std::array<const char *, 2> kPages{"ABC/123", "à/À"};
  for (size_t i = 0; i < kPages.size(); ++i) {
    const float x = 32.0F + 129.0F * static_cast<float>(i);
    keys.push_back({.does = Does::Page,
                    .at = {x, 41.0F, 126.0F, 23.0F},
                    .art = "page",
                    .label = kPages.at(i),
                    .capital = kWordCapital,
                    .page = i});
  }
  keys.push_back(
      {Does::Cancel, {2.0F, 203.0F, 100.0F, 35.0F}, "button_cancel", "Cancel", kWordCapital});
  keys.push_back({Does::Confirm, {218.0F, 203.0F, 100.0F, 35.0F}, "button_ok", "OK", kWordCapital});
  return keys;
}

NameKeyboard::NameKeyboard(const Host &host, AskedName &asked, const std::string &offered)
    : host_(host), asked_(asked), keys_(keysOf(0)) {
  for (const char letter : offered.substr(0, asked_.longest())) {
    letters_.push_back(static_cast<uint8_t>(letter));
  }
}

std::string NameKeyboard::text() const {
  std::string joined;
  for (const uint16_t letter : letters_) {
    joined += utf8(letter);
  }
  return joined;
}

uint16_t NameKeyboard::letterOf(const Key &key) const {
  // Caps raises the letters alone, as a real keyboard's does.
  const bool letter = key.letter != key.raised && SDL_isalpha(key.letter) != 0;
  return shift_ != (caps_ && letter) ? key.raised : key.letter;
}

void NameKeyboard::insert(uint16_t letter) {
  if (std::exchange(offered_, false)) {
    letters_.clear();
  }
  // Full, the last one is written over.
  if (letters_.size() == asked_.longest()) {
    letters_.pop_back();
  }
  letters_.push_back(letter);
  shift_ = false;
}

void NameKeyboard::erase() {
  offered_ = false;
  if (!letters_.empty()) {
    letters_.pop_back();
  }
}

void NameKeyboard::turn(size_t page) {
  page_ = page;
  keys_ = keysOf(page);
  cursor_ = 0;
  shift_ = false;
}

void NameKeyboard::press(Does does) {
  Key key;
  key.does = does;
  press(key);
}

void NameKeyboard::press(const Key &key) {
  switch (key.does) {
  case Does::Type:
    insert(letterOf(key));
    break;
  case Does::Space:
    insert(' ');
    break;
  case Does::Shift:
    shift_ = !shift_;
    break;
  case Does::Caps:
    caps_ = !caps_;
    break;
  case Does::Delete:
    erase();
    break;
  case Does::Page:
    // `key` is of the page that goes.
    turn(size_t{key.page});
    break;
  case Does::Cancel:
    if (asked_.cancellable()) {
      asked_.cancel();
    }
    break;
  case Does::Confirm:
    if (!asked_.confirm(text())) {
      lucent::info("menu", "keyboard: the game does not take {}", text());
    }
    break;
  }
}

void NameKeyboard::move(const Step &step) {
  const auto along = [&step](const SDL_FPoint &way) {
    return step.right != 0 ? way.x * static_cast<float>(step.right)
                           : way.y * static_cast<float>(step.down);
  };
  const auto across = [&step](const SDL_FPoint &way) {
    return std::abs(step.right != 0 ? way.y : way.x);
  };
  const SDL_FRect &from = keys_[cursor_].at;
  // Rightward a key of the same line; down, one of the next line, the nearest there. Past the
  // last, from the far side again.
  constexpr float kSameLine = 8.0F;
  std::optional<size_t> best;
  float bestAlong = std::numeric_limits<float>::max();
  float bestAcross = bestAlong;
  for (const bool wrapped : {false, true}) {
    for (size_t i = 0; i < keys_.size() && (!wrapped || i != cursor_); ++i) {
      const SDL_FRect &to = keys_[i].at;
      const SDL_FPoint a = middle(from);
      const SDL_FPoint b = middle(to);
      const SDL_FPoint way{b.x - a.x, b.y - a.y};
      const bool level = a.y > to.y && a.y < to.y + to.h;
      const bool levelBack = b.y > from.y && b.y < from.y + from.h;
      const float far = along(way);
      if ((step.right != 0 && !level && !levelBack) || (!wrapped && far <= kSameLine)) {
        continue;
      }
      const float side = across(way);
      const bool nearer = far < bestAlong - kSameLine;
      if (nearer || (far < bestAlong + kSameLine && side < bestAcross)) {
        best = i;
        bestAlong = far;
        bestAcross = side;
      }
    }
    if (best) {
      cursor_ = *best;
      return;
    }
  }
}

void NameKeyboard::typed(const SDL_Event &event) {
  if (!asked_.waiting()) {
    return;
  }
  const std::vector<uint16_t> characters = typedCharacters(event);
  std::ranges::for_each(characters, [this](uint16_t character) {
    insert(character);
  });
  bool used = !characters.empty();
  if (event.type == SDL_EVENT_KEY_DOWN) {
    const SDL_Scancode key = event.key.scancode;
    const bool enter = key == SDL_SCANCODE_RETURN || key == SDL_SCANCODE_KP_ENTER;
    if (key == SDL_SCANCODE_BACKSPACE) {
      erase();
      used = true;
    } else if (enter && !event.key.repeat && (event.key.mod & SDL_KMOD_ALT) == 0) {
      press(Does::Confirm);
      used = true;
    }
  }
  if (used) {
    host_.pad.setDevice(HostDevice::Keyboard);
  }
}

void NameKeyboard::click(const SDL_FPoint &at) {
  const SDL_FPoint on{(at.x - origin_.x) / scale_, (at.y - origin_.y) / scale_};
  const auto key = std::ranges::find_if(keys_, [&on](const Key &candidate) {
    return SDL_PointInRectFloat(&on, &candidate.at);
  });
  if (key != keys_.end() && asked_.waiting()) {
    cursor_ = static_cast<size_t>(key - keys_.begin());
    press(Key(*key));
  }
}

void NameKeyboard::read(const MenuPad &now, const MenuPad &before) {
  const auto pressed = [&](bool MenuPad::*button) {
    return asked_.waiting() && now.*button && !(before.*button);
  };
  const auto way = [&](bool MenuPad::*forth, bool MenuPad::*back) {
    return static_cast<int>(pressed(forth)) - static_cast<int>(pressed(back));
  };
  if (const int right = way(&MenuPad::right, &MenuPad::left); right != 0) {
    move({.right = right});
  }
  if (const int down = way(&MenuPad::down, &MenuPad::up); down != 0) {
    move({.down = down});
  }
  if (pressed(&MenuPad::previous) || pressed(&MenuPad::next)) {
    turn(1 - page_);
  }
  if (pressed(&MenuPad::x)) {
    press(Does::Shift);
  }
  if (pressed(&MenuPad::y)) {
    press(Does::Caps);
  }
  if (pressed(&MenuPad::start)) {
    cursor_ =
        static_cast<size_t>(std::ranges::find(keys_, Does::Confirm, &Key::does) - keys_.begin());
  }
  if (pressed(&MenuPad::b)) {
    press(letters_.empty() ? Does::Cancel : Does::Delete);
  }
  if (pressed(&MenuPad::a)) {
    press(Key(keys_[cursor_]));
  }
}

void NameKeyboard::run() {
  GameWindow &window = host_.window;
  (void)window.takeMenuRequest();
  (void)window.takeSettingsRequest();
  lucent::info("menu", "keyboard: open, {} characters, offers {}", asked_.longest(), text());
  const TypedText typing(window.sdlWindow());
  opened_ = SDL_GetTicks();
  window.setMenuPumps(true);
  host_.pad.withhold(true);
  host_.hud.setOver([this](const HudOver &over) {
    draw(over);
  });
  MenuPad before = host_.pad.padMenu();
  while (asked_.waiting() && !window.closeRequested()) {
    const std::vector<SDL_FPoint> clicks = window.pollMenu([this](const SDL_Event &event) {
      typed(event);
    });
    const MenuPad now = host_.pad.padMenu();
    read(now, before);
    before = now;
    std::ranges::for_each(clicks, [this](const SDL_FPoint &at) {
      click(at);
    });
    const bool escaped = window.takeSettingsRequest();
    if ((window.takeMenuRequest() || escaped) && asked_.waiting()) {
      press(Does::Cancel);
    }
    host_.emulator.runFrames(1, Emulator::Capture::None);
  }
  host_.hud.setOver({});
  host_.pad.withhold(false);
  window.setMenuPumps(false);
  lucent::info("menu", "keyboard: closed");
}

void NameKeyboard::draw(const HudOver &over) {
  const SDL_FRect &safe = over.safe;
  // The whole of the panel's width, which is a little more than the screen's.
  scale_ = std::min(safe.w / (kPanel.w + 4.0F), safe.h / kScreen.y);
  origin_ = {std::round(safe.x + (safe.w - kScreen.x * scale_) / 2.0F),
             std::round(safe.y + (safe.h - kScreen.y * scale_) / 2.0F)};
  const uint64_t now = SDL_GetTicks();
  const float shown =
      std::min(1.0F, static_cast<float>(now - opened_) / static_cast<float>(kFadeIn));
  // Whole window pixels, so a sprite is drawn pixel for pixel.
  const auto placed = [this](const SDL_FRect &at) {
    const float x = std::round(origin_.x + at.x * scale_);
    const float y = std::round(origin_.y + at.y * scale_);
    return ViewRect{x, y, std::round(at.w * scale_), std::round(at.h * scale_)};
  };
  const auto stone = [&](const char *art, const SDL_FRect &at, float opacity) {
    const ViewRect box = placed(at);
    over.quad(over.atlas.svg(kSet, art, static_cast<int>(box.w), static_cast<int>(box.h)), box,
              opacity * shown);
  };
  // The word's capitals in the middle of `at`, a little above it on a key's face.
  const auto word = [&](const std::string &words, float capital, const SDL_FRect &at, bool onKey,
                        float opacity) {
    const int height = std::max(1, static_cast<int>(std::lround(capital * scale_)));
    const HudSprite drawn = over.atlas.text(words, height, HudInk::Light);
    const ViewRect box = placed(at);
    const float x = std::round(box.x + (box.w - drawn.w) / 2.0F);
    const float base =
        std::round(box.y + (box.h + static_cast<float>(height)) / 2.0F - (onKey ? scale_ : 0.0F));
    over.quad(drawn, {x, base - drawn.base, drawn.w, drawn.h}, opacity * shown);
  };
  stone("name_plate", kPlate, 1.0F);
  const float phase = static_cast<float>(now % kBlink) / static_cast<float>(kBlink);
  const float lit = 1.0F - std::abs(2.0F * phase - 1.0F);
  const size_t next = std::min(letters_.size(), asked_.longest() - 1);
  for (size_t i = 0; i < asked_.longest(); ++i) {
    SDL_FRect at = kFirstLetter;
    at.x += kLetterPitch * static_cast<float>(i);
    stone("letter", at, 1.0F);
    if (i == next) {
      stone("letter_lit", at, lit);
    }
    if (i < letters_.size() && letters_[i] != ' ') {
      word(utf8(letters_[i]), kLetterCapital, at, false, 1.0F);
    }
  }
  stone("panel", kPanel, 1.0F);
  for (const Key &key : keys_) {
    const bool chosen = (key.does == Does::Page && key.page == page_) ||
                        (key.does == Does::Shift && shift_) || (key.does == Does::Caps && caps_);
    const float opacity = chosen ? kChosen : 1.0F;
    stone(key.art, key.at, opacity);
    const std::string label = key.does == Does::Type ? utf8(letterOf(key)) : key.label;
    if (!label.empty()) {
      word(label, key.capital, key.at, true, opacity);
    }
    const SDL_FPoint centre = middle(key.at);
    const SDL_FRect mark{centre.x - kArrow.x / 2.0F, centre.y - kArrow.y / 2.0F, kArrow.x,
                         kArrow.y};
    if (key.does == Does::Delete) {
      stone("arrow", mark, 1.0F);
    } else if (key.label.empty() && key.does == Does::Space) {
      stone("space", mark, 1.0F);
    }
  }
  if (host_.pad.lastDevice() != HostDevice::Pad) {
    return;
  }
  const SDL_FRect &at = keys_[cursor_].at;
  const float right = at.x + at.w + kCornerOut - kCorner;
  const float foot = at.y + at.h + kCornerOut - kCorner;
  const float left = at.x - kCornerOut;
  const float top = at.y - kCornerOut;
  stone("corner_top_left", {left, top, kCorner, kCorner}, 1.0F);
  stone("corner_top_right", {right, top, kCorner, kCorner}, 1.0F);
  stone("corner_bottom_left", {left, foot, kCorner, kCorner}, 1.0F);
  stone("corner_bottom_right", {right, foot, kCorner, kCorner}, 1.0F);
}

} // namespace z3d::app
