#include "title_picker.hpp"

#include "app_update.hpp"
#include "game_window.hpp"
#include "options_menu.hpp"
#include "pad_input.hpp"
#include "set_install.hpp"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <stdexcept>
#include <string>

namespace z3d::app {
namespace {

constexpr Rgb kBackground = kMenuBackground;
constexpr Rgb kText = kMenuText;
constexpr Rgb kDim = kMenuDim;

constexpr const char *kPlay = "Play";
constexpr const char *kSetUp = "Set up from your game";
constexpr const char *kUpdate = "Set up again for this version";
constexpr const char *kOptions = "Options";
constexpr const char *kReturn = "Back here from a game";
constexpr const char *kBack = "Back";
constexpr const char *kSetUpHeading = "Setting up ";
constexpr const char *kSetUpStarting = "Reading your game";
constexpr const char *kSetUpFailed = "Setup failed";
// Text size as a share of the window's height.
constexpr float kTitleShare = 1.0F / 22.0F;
// The top line, as a share of the window's height, and its middle down it.
constexpr float kNoticeShare = 1.0F / 30.0F;
constexpr float kNoticeMiddle = 0.045F;
constexpr float kHeadingShare = 1.0F / 14.0F;
// A line of text wraps at this share of the window's width.
constexpr float kTextWidth = 0.9F;
// The setup screen's text fills at most this share of the window's height: its lower part
// shrinks by kShrink a step, down to kSmallestShare, until it does.
constexpr float kTextHeight = 0.9F;
constexpr float kShrink = 0.9F;
constexpr float kSmallestShare = 1.0F / 60.0F;
// The share of the window's height above a line of hints.
constexpr float kAboveHints = 0.86F;

// The items' middles, as shares of the window: two games' from its middle, and down it.
constexpr float kApart = 0.23F;
constexpr float kItemMiddle = 0.40F;
// An item's radius as a share of the window's height, still and selected; the width bounds it too.
constexpr float kStill = 0.20F;
constexpr float kSelected = 0.30F;
constexpr float kWidest = 0.21F;
constexpr float kNameTop = 0.74F;
constexpr float kNameShare = 1.0F / 18.0F;
// A turn takes this long.
constexpr float kTurnSeconds = 7.0F;
// The selected item's light swells and fades between these, once in this long.
constexpr float kGlowLeast = 0.45F;
constexpr float kGlowMost = 0.75F;
constexpr float kGlowSeconds = 3.2F;
// The items ease with this time constant: 63% of the way in that time.
constexpr float kEaseSeconds = 0.1F;
// The other item is gone this long after a pick, and then the game starts.
constexpr float kPickSeconds = 0.25F;
constexpr float kCircle = 2.0F * std::numbers::pi_v<float>;

// What moves or chooses, as held now.
struct Held {
  bool left = false;
  bool right = false;
  bool choose = false;
  bool options = false;

  static Held from(const MenuPad &pad) {
    return {pad.left, pad.right, pad.a || pad.start, pad.x};
  }
};

} // namespace

TitlePicker::TitlePicker(const MenuCanvas &canvas, GameWindow &window, PadInput &pad,
                         const GameLibrary &library, std::vector<GameOptions> &options,
                         SetInstall &install, const Extra &extra)
    : canvas_(canvas), renderer_(canvas.renderer()), font_(canvas.font()), window_(window),
      pad_(pad), library_(library), options_(options), install_(install), update_(extra.update),
      language_(extra.language), achievements_(extra.achievements), lastRun_(extra.lastRun),
      sides_(library.games().size()) {
  if (sides_.empty() || sides_.size() > 2) {
    throw std::runtime_error("the title picker shows one or two games, not " +
                             std::to_string(sides_.size()));
  }
  TTF_SetFontWrapAlignment(font_, TTF_HORIZONTAL_ALIGN_CENTER);
  for (size_t i = 0; i < sides_.size(); ++i) {
    const GameSetup &game = library_.games()[i].setup;
    try {
      sides_[i].item =
          std::make_unique<TitleItem>(renderer_, window_.presence(), game.name, game.rom);
    } catch (const std::exception &e) {
      // The game stays on the picker by its name: its setup says what is wrong with the dump.
      lucent::error("menu", "picker: no item for {}: {}", library_.games()[i].title, e.what());
    }
  }
  // The input is the picker's.
  window_.setMenuPumps(true);
  pad_.setMode(PadMode::None);
}

TitlePicker::~TitlePicker() {
  window_.setMenuPumps(false);
  pad_.setMode(PadMode::ByName);
  TTF_SetFontWrapAlignment(font_, TTF_HORIZONTAL_ALIGN_LEFT);
}

std::vector<Hint> TitlePicker::hints() const {
  const Hint options{{PadInput::menuPrompt(&MenuPad::x)}, kOptions};
  const auto choose = [](const char *words) {
    return Hint{{PadInput::menuPrompt(&MenuPad::a)}, words};
  };
  switch (install_.state(library_.games()[selected_].setup)) {
  case SetInstall::State::Missing:
    return {choose(kSetUp), options};
  case SetInstall::State::Outdated:
    return {choose(kUpdate), options};
  case SetInstall::State::Ready:
    break;
  }
  if (pad_.lastDevice() != HostDevice::Keyboard) {
    // The options over a game have the way back.
    return {choose(kPlay), options};
  }
  return {choose(kPlay), options, Hint{{GameWindow::menuPrompt()}, kReturn}};
}

void TitlePicker::hintLine(SDL_FPoint window, std::span<const Hint> line) const {
  const float size = window.y * kTitleShare;
  canvas_.hints(line, pad_.lastDevice(),
                {window.x / 2.0F, window.y * 0.92F - size * MenuCanvas::kHintArtShare}, size,
                window.x * kTextWidth, true);
}

void TitlePicker::select(size_t index) {
  selected_ = index;
  lucent::info("menu", "picker: on {}", library_.games()[selected_].title);
}

void TitlePicker::advance() {
  const uint64_t now = SDL_GetTicks();
  const float seconds = std::min(static_cast<float>(now - ticks_) / 1000.0F, 0.1F);
  ticks_ = now;
  glow_ = std::fmod(glow_ + seconds / kGlowSeconds, 1.0F);
  const float ease = 1.0F - std::exp(-seconds / kEaseSeconds);
  for (size_t i = 0; i < sides_.size(); ++i) {
    Side &side = sides_[i];
    const bool chosen = i == selected_;
    side.chosen += ((chosen ? 1.0F : 0.0F) - side.chosen) * ease;
    if (chosen) {
      side.turn = std::fmod(side.turn + seconds * kCircle / kTurnSeconds, kCircle);
    } else {
      // Back to its front, the shorter way.
      side.turn = std::remainder(side.turn, kCircle) * (1.0F - ease);
      if (std::abs(side.turn) < 0.002F) {
        side.turn = 0.0F;
      }
      if (picking_) {
        side.shown = std::max(0.0F, side.shown - seconds / kPickSeconds);
      }
    }
  }
}

std::optional<TitlePicker::Picked> TitlePicker::run() {
  (void)window_.takeMenuRequest();
  // What is held when the picker opens (the A that chose it, say) is not a press.
  Held before = Held::from(pad_.menu());
  select(selected_);
  sides_[selected_].chosen = 1.0F;
  ticks_ = SDL_GetTicks();
  std::optional<MenuMeter> meter;
  meter.emplace(canvas_, "picker");
  uint64_t pickedAt = 0;
  while (!window_.closeRequested()) {
    const std::vector<SDL_FPoint> clicks = window_.pollMenu();
    (void)window_.takeMenuRequest();
    if (picking_) {
      if (static_cast<float>(SDL_GetTicks() - pickedAt) / 1000.0F >= kPickSeconds) {
        return Picked{selected_};
      }
      advance();
      draw();
      meter->frame();
      continue;
    }
    std::optional<size_t> chosen;
    for (const SDL_FPoint &click : clicks) {
      // Only the hint line's Play starts a game (its tap target is A's).
      if (const size_t side = sideAt(canvas_.size(), click); side != selected_) {
        select(side);
      }
    }
    const Held now = Held::from(pad_.menu());
    if (now.left && !before.left) {
      select(0);
    }
    if (now.right && !before.right) {
      select(sides_.size() - 1);
    }
    if (now.choose && !before.choose) {
      chosen = selected_;
    }
    if (chosen) {
      if (install_.wanted(library_.games()[*chosen].setup)) {
        if (setUp(*chosen)) {
          return Picked{chosen};
        }
        before = Held::from(pad_.menu());
        select(*chosen);
        continue;
      }
      lucent::info("menu", "picker: picked {}", library_.games()[*chosen].title);
      picking_ = true;
      pickedAt = SDL_GetTicks();
      continue;
    }
    if (now.options && !before.options) {
      meter.reset();
      OptionsMenu menu(
          canvas_, window_, pad_, options_[selected_], library_.games()[selected_].title,
          library_.games()[selected_].setup.menuFont,
          {.folders = true,
           .plain = install_.plain(library_.games()[selected_].setup),
           .language = language_,
           .update = update_,
           .achievements = achievements_ != nullptr
                               ? achievements_->named(library_.games()[selected_].setup.name)
                               : nullptr});
      const OptionsMenu::Left left = menu.run();
      if (left == OptionsMenu::Left::ForFolders) {
        return Picked{};
      }
      if (left == OptionsMenu::Left::ForRestart) {
        return std::nullopt;
      }
      before = Held::from(pad_.menu());
      select(selected_);
      meter.emplace(canvas_, "picker");
      continue;
    }
    before = now;
    advance();
    draw();
    meter->frame();
  }
  return std::nullopt;
}

SDL_FPoint TitlePicker::middleOf(size_t index, SDL_FPoint window) const {
  const float apart = sides_.size() == 1 ? 0.0F : (index == 0 ? -kApart : kApart);
  return {window.x * (0.5F + apart), window.y * kItemMiddle};
}

size_t TitlePicker::sideAt(SDL_FPoint window, SDL_FPoint at) const {
  return sides_.size() == 1 || at.x < window.x / 2.0F ? 0 : 1;
}

void TitlePicker::draw() {
  const SDL_FPoint window = canvas_.size();
  canvas_.clear();
  for (size_t i = 0; i < sides_.size(); ++i) {
    Side &side = sides_[i];
    const float share = kStill + (kSelected - kStill) * side.chosen;
    const float radius = std::min(window.y, window.x * kWidest / kSelected) * share;
    const float swell = 0.5F - 0.5F * std::cos(glow_ * kCircle);
    if (!side.item) {
      continue;
    }
    side.item->glow(middleOf(i, window),
                    {radius, side.chosen * (kGlowLeast + (kGlowMost - kGlowLeast) * swell)});
    side.item->draw(middleOf(i, window), radius, {side.turn, i != selected_}, side.shown);
  }
  if (!picking_) {
    for (size_t i = 0; i < sides_.size(); ++i) {
      if (i == selected_ || !sides_[i].item) {
        drawName(i, window);
      }
    }
    hintLine(window, hints());
    drawNotice(window);
  }
  canvas_.present();
}

void TitlePicker::drawNotice(SDL_FPoint window) const {
  std::string line = update_ == nullptr ? std::string() : update_->notice();
  if (!lastRun_.empty()) {
    line = "The app ended unexpectedly last time. A report is in its " +
           lastRun_.parent_path().filename().string() + " folder.";
  }
  if (line.empty()) {
    return;
  }
  TTF_Text *const words = canvas_.label(canvas_.font(window.y * kNoticeShare), line, kDim);
  TTF_SetTextWrapWidth(words, 0);
  const SDL_FPoint size = textSize(words);
  canvas_.draw(words, (window.x - size.x) / 2.0F, window.y * kNoticeMiddle - size.y / 2.0F);
}

void TitlePicker::drawName(size_t index, SDL_FPoint window) const {
  TTF_Text *const name =
      canvas_.label(canvas_.font(window.y * kNameShare), library_.games()[index].title,
                    index == selected_ ? kText : kDim);
  TTF_SetTextWrapWidth(name, 0);
  canvas_.draw(name, middleOf(index, window).x - textSize(name).x / 2.0F, window.y * kNameTop);
}

bool TitlePicker::setUp(size_t index, Failure failure) {
  const Game &game = library_.games()[index];
  const std::string heading = kSetUpHeading + game.title;
  lucent::info("menu", "picker: setting up {}", game.title);
  install_.start(game.setup);
  while (install_.running()) {
    (void)window_.pollMenu();
    if (window_.closeRequested()) {
      return false;
    }
    drawSetUp(heading, install_.lastLine().empty() ? kSetUpStarting : install_.lastLine(), {});
  }
  if (install_.succeeded()) {
    return true;
  }
  lucent::error("menu", "picker: setting up {} failed", game.title);
  if (failure == Failure::Left) {
    return false;
  }
  Held before = Held::from(pad_.menu());
  const std::array back{Hint{{PadInput::menuPrompt(&MenuPad::a)}, kBack}};
  while (!window_.closeRequested()) {
    (void)window_.pollMenu();
    const Held now = Held::from(pad_.menu());
    if ((now.choose && !before.choose) || window_.takeMenuRequest()) {
      break;
    }
    before = now;
    drawSetUp(kSetUpFailed, install_.failure(), back);
  }
  return false;
}

void TitlePicker::drawSetUp(const std::string &heading, const std::string &line,
                            std::span<const Hint> below) {
  const SDL_FPoint current = canvas_.size();
  SDL_SetRenderDrawColor(renderer_, kBackground.r, kBackground.g, kBackground.b, SDL_ALPHA_OPAQUE);
  SDL_RenderClear(renderer_);
  TTF_SetFontSize(font_, current.y * kHeadingShare);
  TTF_Text *top = canvas_.text(heading, kText);
  TTF_SetTextWrapWidth(top, static_cast<int>(current.x * kTextWidth));
  const SDL_FPoint topSize = textSize(top);
  // The two together sit in the middle; the lower one shrinks until its lines fit under the other.
  const float gap = current.y * 0.05F;
  const float area = current.y * (below.empty() ? 1.0F : kAboveHints);
  const float room = area * kTextHeight - topSize.y - gap;
  float size = current.y * kTitleShare;
  TTF_Text *bottom = nullptr;
  SDL_FPoint bottomSize{};
  do {
    if (bottom != nullptr) {
      TTF_DestroyText(bottom);
      size *= kShrink;
    }
    TTF_SetFontSize(font_, size);
    bottom = canvas_.text(line, kDim);
    TTF_SetTextWrapWidth(bottom, static_cast<int>(current.x * kTextWidth));
    bottomSize = textSize(bottom);
  } while (bottomSize.y > room && size > current.y * kSmallestShare);
  const float y = (area - topSize.y - gap - bottomSize.y) / 2.0F;
  TTF_DrawRendererText(top, (current.x - topSize.x) / 2.0F, y);
  TTF_DestroyText(top);
  TTF_DrawRendererText(bottom, (current.x - bottomSize.x) / 2.0F, y + topSize.y + gap);
  TTF_DestroyText(bottom);
  if (!below.empty()) {
    hintLine(current, below);
  }
  canvas_.present();
}

} // namespace z3d::app
