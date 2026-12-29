#include "screen_view.hpp"

#include "game_options.hpp"
#include "game_window.hpp"
#include "link_fields.hpp"
#include "mod_swap.hpp"

#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <span>

namespace z3d::app {
namespace {

template <size_t Count>
bool readFloats(const Emulator &emulator, uint32_t address, std::array<float, Count> &out) {
  std::array<uint8_t, Count * sizeof(float)> bytes{};
  if (!emulator.read(address, bytes)) {
    return false;
  }
  std::memcpy(out.data(), bytes.data(), bytes.size());
  return true;
}

template <size_t Count>
void writeFloats(Emulator &emulator, uint32_t address, const std::array<float, Count> &values) {
  std::array<uint8_t, Count * sizeof(float)> bytes{};
  std::memcpy(bytes.data(), values.data(), bytes.size());
  // A process without the patch's pages (a game still loading) is asked again next frame.
  (void)emulator.write(address, bytes);
}

} // namespace

ScreenView::ScreenView(GameWindow &window, Emulator &emulator, const GameOptions &options,
                       const ModSwap &mods, const std::filesystem::path &manifest)
    : window_(window), emulator_(emulator), options_(options), mods_(mods) {
  window_.showView({});
  const auto link = LinkFields::read(manifest);
  if (!link || !link->has("view")) {
    return;
  }
  const Fields fields{link->at("view"), link->at("view_safe"), link->at("view_drawn"),
                      link->at("stylus")};
  ask(fields);
  // A game that has drawn already, behind the options, goes on as it was.
  window_.showView(drawn(fields));
  frameObservation_ = emulator_.onFrame([this, fields] {
    update(fields);
  });
}

void ScreenView::ask(const Fields &fields) {
  const auto [width, height] = window_.pixelSize();
  const ViewSize view = options_.fillsScreen() ? filling({width, height}) : ViewSize{};
  writeFloats(emulator_, fields.view, std::array{view.width, view.height});
  // What cutouts and system bars cover of it, from its left, top, right and foot.
  const ViewPlace place{{width, height}, view};
  const ViewRect whole = viewWindowRect(place, wholeView(view));
  const SDL_FRect safe = window_.safeArea();
  const float unit = whole.w / view.width;
  // A rounding error is no cutout.
  constexpr float kNone = 0.01F;
  const auto covered = [unit](float pixels) {
    return pixels > kNone ? pixels / unit : 0.0F;
  };
  writeFloats(emulator_, fields.safe,
              std::array{covered(safe.x - whole.x), covered(safe.y - whole.y),
                         covered(whole.x + whole.w - safe.x - safe.w),
                         covered(whole.y + whole.h - safe.y - safe.h)});
}

ViewSize ScreenView::drawn(const Fields &fields) const {
  if (!mods_.patchOn()) {
    return {};
  }
  std::array<float, 2> sides{};
  if (!readFloats(emulator_, fields.drawn, sides)) {
    return window_.view();
  }
  const auto [width, height] = sides;
  const bool said = width >= kViewWidth && width <= kWidestView && height >= kViewHeight &&
                    height <= kTallestView;
  return said ? ViewSize{width, height} : window_.view();
}

void ScreenView::update(const Fields &fields) {
  ask(fields);
  const SDL_FPoint &pressed = window_.pressedAt();
  writeFloats(emulator_, fields.stylus, std::array{pressed.x, pressed.y});
  if (const ViewSize view = drawn(fields); view != window_.view()) {
    lucent::info("z3d", "the picture is {:.1f}x{:.1f}", view.width, view.height);
    window_.showView(view);
  }
}

} // namespace z3d::app
