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
#include <cmath>
#include <numbers>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace z3d::app {
namespace {

constexpr Rgb kText = kMenuText;
constexpr Rgb kDim = kMenuDim;

constexpr const char *kPlay = "Play";
constexpr const char *kSetUp = "Set up and play";
constexpr const char *kOptions = "Options";
constexpr const char *kQuit = "Quit";
constexpr const char *kReturn = "Back here from a game";
constexpr const char *kBack = "Back";
constexpr const char *kFirstFolder = "Choose the games folder";
constexpr const char *kItsFolder = "Choose its folder";
constexpr const char *kOtherFolder = "Choose another folder";
constexpr const char *kNoneFound = "Not found yet";
constexpr const char *kNotFound = "Not in the games folder";
constexpr const char *kDamaged = "Its file is damaged";
constexpr const char *kSetUpHeading = "Setting up";
constexpr const char *kUpdateHeading = "Updating the game's files";
constexpr const char *kSetUpStarting = "Reading the game";
// Text sizes as shares of the window's height, or of this share of its width where that is less.
constexpr float kTextFit = 0.56F;
constexpr float kTitleShare = 1.0F / 22.0F;
// The top line, and its middle down the window.
constexpr float kNoticeShare = 1.0F / 30.0F;
constexpr float kNoticeMiddle = 0.045F;
// A line of text wraps at this share of the window's width.
constexpr float kTextWidth = 0.9F;
// The foot of the line of hints, down the window.
constexpr float kHintsFoot = 0.92F;

// The items' middles, as shares of the window: two games' from its middle, and down it.
constexpr float kApart = 0.23F;
constexpr float kItemMiddle = 0.40F;
// An item's radius as a share of the window's height, still and selected; the width bounds it too.
constexpr float kStill = 0.20F;
constexpr float kSelected = 0.30F;
constexpr float kWidest = 0.21F;
// A name's top under its item's middle, in radii of the selected one.
constexpr float kNameBelow = 1.133F;
constexpr float kNameShare = 1.0F / 18.0F;
// What stands under the name, and the space between the two and over the hints.
constexpr float kNoteShare = 1.0F / 32.0F;
constexpr float kNoteGap = 1.0F / 90.0F;
// A long note moves the name up, and the items with it, to this share of their place at most.
constexpr float kLeastLift = 0.4F;
// A box answers a click above this share of the window's height.
constexpr float kBoxFoot = 0.82F;
// Two clicks within this many milliseconds are a double click.
constexpr uint64_t kDoubleClick = 500;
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

float textUnit(SDL_FPoint window) {
  return std::min(window.y, window.x * kTextFit);
}

// What moves or chooses, as held now.
struct Held {
  bool left = false;
  bool right = false;
  bool choose = false;
  bool options = false;
  bool quit = false;

  static Held from(const MenuPad &pad) {
    return {pad.left, pad.right, pad.a || pad.start, pad.x, pad.b};
  }
};

} // namespace

TitlePicker::TitlePicker(const MenuCanvas &canvas, GameWindow &window, PadInput &pad,
                         const GameLibrary &library, std::vector<GameOptions> &options,
                         SetInstall &install, const Extra &extra)
    : canvas_(canvas), renderer_(canvas.renderer()), window_(window), pad_(pad), library_(library),
      options_(options), install_(install), update_(extra.update), folders_(extra.folders),
      language_(extra.language), achievements_(extra.achievements), lastRun_(extra.lastRun),
      note_{extra.refused, !extra.refused.empty()} {
  for (const setup::GameName &known : setup::kGames) {
    const auto found = std::ranges::find_if(library_.games(), [&known](const Game &each) {
      return each.setup.name == known.name;
    });
    if (found == library_.games().end() && folders_ == nullptr) {
      continue;
    }
    Side &side = sides_.emplace_back();
    side.game = &known;
    if (found != library_.games().end()) {
      side.known = static_cast<size_t>(found - library_.games().begin());
      try {
        side.item = std::make_unique<TitleItem>(renderer_, window_.presence(), known.name,
                                                found->setup.rom);
        continue;
      } catch (const std::exception &e) {
        // The game stays on the picker: its setup says what is wrong with the dump.
        lucent::error("menu", "picker: no item for {}: {}", known.title, e.what());
      }
    }
    side.item = std::make_unique<TitleItem>(renderer_, window_.presence(), known.name);
  }
  if (sides_.empty()) {
    throw std::runtime_error("the title picker has no game to show");
  }
  auto first = std::ranges::find_if(sides_, [&extra](const Side &side) {
    return side.known && side.game->name == extra.on;
  });
  if (first == sides_.end()) {
    first = std::ranges::find_if(sides_, [](const Side &side) {
      return side.known.has_value();
    });
  }
  selected_ = first == sides_.end() ? 0 : static_cast<size_t>(first - sides_.begin());
  sides_[selected_].chosen = 1.0F;
  ticks_ = SDL_GetTicks();
  // The input is the picker's.
  window_.setMenuPumps(true);
  pad_.setMode(PadMode::None);
}

TitlePicker::~TitlePicker() {
  window_.setMenuPumps(false);
  pad_.setMode(PadMode::ByName);
}

std::vector<Hint> TitlePicker::hints() const {
  const Hint options{{PadInput::menuPrompt(&MenuPad::x)}, kOptions};
  Prompt leave = PadInput::menuPrompt(&MenuPad::b);
  leave.key = kSettingsKey;
  const Hint quit{{leave}, kQuit};
  const auto choose = [](const char *words) {
    return Hint{{PadInput::menuPrompt(&MenuPad::a)}, words};
  };
  if (wantsFolder()) {
    return {choose(note_.refused              ? kOtherFolder
                   : library_.games().empty() ? kFirstFolder
                                              : kItsFolder),
            options, quit};
  }
  switch (install_.state(game().setup)) {
  case SetInstall::State::Missing:
    return {choose(kSetUp), options, quit};
  // An outdated set is made again on the way into the game: nothing the player has to know.
  case SetInstall::State::Outdated:
  case SetInstall::State::Ready:
    break;
  }
  if (pad_.lastDevice() != HostDevice::Keyboard) {
    // The options over a game have the way back.
    return {choose(kPlay), options, quit};
  }
  return {choose(kPlay), options, Hint{{GameWindow::menuPrompt()}, kReturn}, quit};
}

void TitlePicker::hintLine(SDL_FPoint window, std::span<const Hint> line) const {
  const float size = textUnit(window) * kTitleShare;
  canvas_.hints(line, pad_.inUse(),
                {window.x / 2.0F, window.y * kHintsFoot - size * MenuCanvas::kHintArtShare}, size,
                window.x * kTextWidth, true);
}

std::string TitlePicker::titleOf(size_t index) const {
  const Side &side = sides_[index];
  return side.known ? library_.games()[*side.known].title : std::string(side.game->title);
}

void TitlePicker::select(size_t index) {
  if (index != selected_) {
    note_ = {};
  }
  selected_ = index;
  lucent::info("menu", "picker: on {}{}", titleOf(selected_),
               sides_[selected_].known ? "" : ", without a dump");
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

FolderSetup::Answer TitlePicker::askFolder(For what) {
  const FolderSetup::Behind behind = [this](const std::string &doing) {
    drawDoing(doing);
  };
  const Note before = std::exchange(note_, {});
  const FolderSetup::Answer answer =
      what == For::Data
          ? folders_->askData(canvas_, behind)
          : folders_->askGames(canvas_, what == For::Dump ? sides_[selected_].game : nullptr,
                               behind);
  note_ = answer == FolderSetup::Answer::Refused ? Note{folders_->why(), true} : before;
  return answer;
}

OptionsMenu::Left TitlePicker::openOptions() {
  const Side &side = sides_[selected_];
  OptionsMenu menu(canvas_, window_, pad_, side.known ? &options_[*side.known] : nullptr,
                   titleOf(selected_), std::string(side.game->menuFont),
                   {.folders = folders_,
                    .plain = side.known && install_.plain(game().setup),
                    .language = language_,
                    .update = update_,
                    .achievements = side.known && achievements_ != nullptr
                                        ? achievements_->named(std::string(side.game->name))
                                        : nullptr});
  return menu.run();
}

std::optional<TitlePicker::Picked> TitlePicker::run() {
  (void)window_.takeMenuRequest();
  (void)window_.takeSettingsRequest();
  // What is held when the picker opens (the A that chose it, say) is not a press.
  Held before = Held::from(pad_.menu());
  // After another screen: what closed it, Esc or a button still held, is not a press here.
  const auto takeAfresh = [&] {
    (void)window_.takeSettingsRequest();
    before = Held::from(pad_.menu());
  };
  select(selected_);
  std::optional<MenuMeter> meter;
  meter.emplace(canvas_, "picker");
  uint64_t pickedAt = 0;
  size_t clickedSide = sides_.size();
  uint64_t clickedAt = 0;
  while (!window_.closeRequested()) {
    const std::vector<SDL_FPoint> clicks = window_.pollMenu();
    (void)window_.takeMenuRequest();
    // Esc, or Android's Back; the pad's button for a game's options is not one.
    const bool left = window_.takeSettingsRequest() && window_.settingsByKey();
    if (picking_) {
      if (static_cast<float>(SDL_GetTicks() - pickedAt) / 1000.0F >= kPickSeconds) {
        return Picked{sides_[selected_].known};
      }
      advance();
      draw({});
      meter->frame();
      continue;
    }
    bool chosen = false;
    for (const SDL_FPoint &click : clicks) {
      // One click only picks the game out: the hint line's Play starts it (its tap target is A's),
      // or a second click soon after. A box asks for its folder.
      const size_t side = sideAt(canvas_.size(), click);
      const uint64_t now = SDL_GetTicks();
      const bool again = side == clickedSide && now - clickedAt <= kDoubleClick &&
                         click.y < canvas_.size().y * kBoxFoot;
      clickedSide = side;
      clickedAt = now;
      if (side != selected_) {
        select(side);
      } else if (again || (!sides_[side].known && click.y < canvas_.size().y * kBoxFoot)) {
        chosen = true;
      }
    }
    const Held now = Held::from(pad_.menu());
    if (left || (now.quit && !before.quit)) {
      lucent::info("menu", "picker: quit");
      window_.close();
      break;
    }
    if (now.left && !before.left) {
      select(0);
    }
    if (now.right && !before.right) {
      select(sides_.size() - 1);
    }
    chosen = chosen || (now.choose && !before.choose);
    std::optional<For> asks;
    if (chosen && wantsFolder()) {
      asks = For::Dump;
    } else if (chosen) {
      if (install_.wanted(game().setup)) {
        if (setUp(*sides_[selected_].known, Failure::Left)) {
          return Picked{sides_[selected_].known};
        }
        takeAfresh();
        select(selected_);
        continue;
      }
      lucent::info("menu", "picker: picked {}", titleOf(selected_));
      picking_ = true;
      pickedAt = SDL_GetTicks();
      continue;
    }
    if (now.options && !before.options && !chosen) {
      meter.reset();
      const OptionsMenu::Left closed = openOptions();
      if (closed == OptionsMenu::Left::ForRestart) {
        return std::nullopt;
      }
      if (closed == OptionsMenu::Left::ForFolders) {
        asks = For::Folder;
      } else if (closed == OptionsMenu::Left::ForData) {
        asks = For::Data;
      }
      takeAfresh();
      ticks_ = SDL_GetTicks();
      meter.emplace(canvas_, "picker");
      if (!asks) {
        select(selected_);
        continue;
      }
    }
    if (asks) {
      switch (askFolder(*asks)) {
      case FolderSetup::Answer::Taken:
        return Picked{};
      case FolderSetup::Answer::Moving:
        return std::nullopt;
      case FolderSetup::Answer::Kept:
      case FolderSetup::Answer::Refused:
        break;
      }
      takeAfresh();
      select(selected_);
      continue;
    }
    before = now;
    advance();
    draw(hints());
    meter->frame();
  }
  return std::nullopt;
}

SDL_FPoint TitlePicker::middleOf(size_t index, SDL_FPoint window) const {
  const float apart = sides_.size() == 1 ? 0.0F : (index == 0 ? -kApart : kApart);
  return {window.x * (0.5F + apart), window.y * kItemMiddle * lift_};
}

size_t TitlePicker::sideAt(SDL_FPoint window, SDL_FPoint at) const {
  return sides_.size() == 1 || at.x < window.x / 2.0F ? 0 : 1;
}

float TitlePicker::radiusOf(SDL_FPoint window, float share) const {
  return std::min(window.y * lift_, window.x * kWidest / kSelected) * share;
}

float TitlePicker::nameTop(SDL_FPoint window) const {
  return window.y * kItemMiddle * lift_ + radiusOf(window, kSelected) * kNameBelow;
}

std::vector<TTF_Text *> TitlePicker::noteLines(SDL_FPoint window) const {
  std::string words = note_.words;
  if (words.empty() && !sides_[selected_].known) {
    if (library_.damaged(sides_[selected_].game->name)) {
      words = kDamaged;
    } else {
      words = library_.games().empty() ? kNoneFound : kNotFound;
    }
  }
  std::vector<TTF_Text *> lines;
  std::istringstream each(words);
  for (std::string line; std::getline(each, line);) {
    TTF_Text *const made = canvas_.label(canvas_.font(textUnit(window) * kNoteShare), line,
                                         note_.refused ? kMenuSelected : kDim);
    TTF_SetTextWrapWidth(made, static_cast<int>(window.x * kTextWidth));
    lines.push_back(made);
  }
  return lines;
}

void TitlePicker::draw(const std::vector<Hint> &line) {
  const SDL_FPoint window = canvas_.size();
  const float unit = textUnit(window);
  const std::vector<TTF_Text *> note = picking_ ? std::vector<TTF_Text *>{} : noteLines(window);
  lift_ = 1.0F;
  if (!note.empty()) {
    float tall = textSize(nameOf(selected_, window)).y;
    for (TTF_Text *const words : note) {
      tall += textSize(words).y;
    }
    const float foot =
        window.y * kHintsFoot - unit * (kTitleShare * MenuCanvas::kHintArtShare + 2.0F * kNoteGap);
    lift_ = std::clamp((foot - tall) / nameTop(window), kLeastLift, 1.0F);
  }

  canvas_.clear();
  for (size_t i = 0; i < sides_.size(); ++i) {
    Side &side = sides_[i];
    const float radius = radiusOf(window, kStill + (kSelected - kStill) * side.chosen);
    const float swell = 0.5F - 0.5F * std::cos(glow_ * kCircle);
    side.item->glow(middleOf(i, window),
                    {radius, side.chosen * (kGlowLeast + (kGlowMost - kGlowLeast) * swell)});
    side.item->draw(middleOf(i, window), radius, {side.turn, i != selected_}, side.shown);
  }
  if (!picking_) {
    const float top = nameTop(window);
    for (size_t i = 0; i < sides_.size(); ++i) {
      // Boxes are all alike: their names tell them apart.
      if (i == selected_ || !sides_[i].known) {
        TTF_Text *const name = nameOf(i, window);
        canvas_.draw(name, middleOf(i, window).x - textSize(name).x / 2.0F, top);
      }
    }
    // Under its item, but inside the window.
    const float margin = window.x * (1.0F - kTextWidth) / 2.0F;
    float widest = 0.0F;
    for (TTF_Text *const words : note) {
      widest = std::max(widest, textSize(words).x);
    }
    const float middle =
        std::clamp(middleOf(selected_, window).x, margin + widest / 2.0F,
                   std::max(margin + widest / 2.0F, window.x - margin - widest / 2.0F));
    float y = top + textSize(nameOf(selected_, window)).y;
    for (TTF_Text *const words : note) {
      const SDL_FPoint size = textSize(words);
      canvas_.draw(words, middle - size.x / 2.0F, y);
      y += size.y;
    }
    hintLine(window, line);
    drawNotice(window);
  }
  canvas_.present();
}

void TitlePicker::drawDoing(const std::string &doing) {
  note_ = {doing, false};
  advance();
  draw({});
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
  TTF_Text *const words = canvas_.label(canvas_.font(textUnit(window) * kNoticeShare), line, kDim);
  TTF_SetTextWrapWidth(words, 0);
  const SDL_FPoint size = textSize(words);
  canvas_.draw(words, (window.x - size.x) / 2.0F, window.y * kNoticeMiddle - size.y / 2.0F);
}

TTF_Text *TitlePicker::nameOf(size_t index, SDL_FPoint window) const {
  TTF_Text *const name = canvas_.label(canvas_.font(textUnit(window) * kNameShare), titleOf(index),
                                       index == selected_ ? kText : kDim);
  TTF_SetTextWrapWidth(name, 0);
  return name;
}

bool TitlePicker::setUp(size_t index, Failure failure) {
  const Game &game = library_.games()[index];
  lucent::info("menu", "picker: setting up {}", game.title);
  selected_ = static_cast<size_t>(std::ranges::find(sides_, std::optional(index), &Side::known) -
                                  sides_.begin());
  const char *const heading =
      install_.state(game.setup) == SetInstall::State::Outdated ? kUpdateHeading : kSetUpHeading;
  install_.start(game.setup);
  while (install_.running()) {
    (void)window_.pollMenu();
    if (window_.closeRequested()) {
      return false;
    }
    const std::string stage = install_.lastLine();
    drawDoing(heading + ("\n" + (stage.empty() ? kSetUpStarting : stage)));
  }
  note_ = {};
  if (install_.succeeded()) {
    return true;
  }
  lucent::error("menu", "picker: setting up {} failed", game.title);
  note_ = {install_.failure(), true, install_.refused()};
  if (failure == Failure::Left) {
    return false;
  }
  Held before = Held::from(pad_.menu());
  while (!window_.closeRequested()) {
    (void)window_.pollMenu();
    const Held now = Held::from(pad_.menu());
    if ((now.choose && !before.choose) || window_.takeMenuRequest()) {
      break;
    }
    before = now;
    advance();
    draw({Hint{{PadInput::menuPrompt(&MenuPad::a)}, kBack}});
  }
  return false;
}

} // namespace z3d::app
