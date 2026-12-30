#include "options_menu.hpp"

#include "app_update.hpp"
#include "debug_tools.hpp"
#include "folder_setup.hpp"
#include "game_options.hpp"
#include "game_window.hpp"
#include "language.hpp"
#include "local_time.hpp"
#include "pad_input.hpp"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <utility>

namespace z3d::app {
namespace {

constexpr const char *kSelect = "Select";
constexpr const char *kChange = "Change";
constexpr const char *kBack = "Back";
constexpr const char *kClose = "Close";
constexpr const char *kFolders = "Games folder";
constexpr const char *kFoldersChange = "Change";
constexpr const char *kFoldersRow = "folders";
constexpr const char *kFoldersNone = "None chosen yet";
constexpr const char *kData = "Saves and settings";
constexpr const char *kDataRow = "data";
constexpr const char *kDumps = "Dumps that work";
constexpr const char *kDumpsRow = "dumps";
constexpr const char *kDumpWords = "The CRC32 of the whole decrypted .3ds or .cci file.";
// The same way out, under Picture for a game without a texture pack.
constexpr size_t kForTextures = 1;
constexpr const char *kTextures = "Texture pack";
constexpr const char *kTexturesNone = "None yet: choose its folder";
constexpr const char *kTexturesRow = "texture_pack";
constexpr const char *kUpdates = "Updates";
constexpr const char *kUpdateWait = "Wait";
// Between the updates' rows and the text under them.
constexpr float kUpdateGap = 3.0F;
constexpr const char *kAchievements = "Achievements";
constexpr const char *kSecret = "Secret";
constexpr const char *kSecretText = "It is told once it is earned.";
// What the selected one asks for, above the footer: two lines.
constexpr float kAskHeight = 26.0F;
constexpr float kIconSize = 13.0F;
constexpr float kIconCell = 15.0F;
constexpr float kIconRoom = 22.0F;
// The art of one not earned yet.
constexpr float kLockedShare = 0.3F;
// Left and right move this many rows.
constexpr size_t kAchievementStride = 6;
constexpr const char *kTitles = "Choose another game";
constexpr const char *kTitlesRow = "titles";
constexpr const char *kQuit = "Quit";
constexpr const char *kQuitRow = "quit";
// Beside the rows that leave a game under way.
constexpr const char *kLeaves = "Unsaved progress is lost";
constexpr const char *kFullscreen = "Fullscreen";
constexpr const char *kFullscreenRow = "fullscreen";
constexpr const char *kLanguage = "Language";
constexpr const char *kLanguageRow = "language";
constexpr const char *kButtonIcons = "Button icons";
constexpr const char *kButtonIconsRow = "button_icons";
constexpr const char *kControls = "Controls";
constexpr const char *kDisplay = "Display";
constexpr const char *kSystem = "System";
constexpr const char *kDebug = "Debug";
constexpr const char *kOpen = "Open";
constexpr const char *kPicture = "Picture";
// The submenus named here come before the others, which keep their options' order.
constexpr std::array<std::string_view, 2> kGroupOrder{kPicture, "HUD and menus"};
constexpr const char *kDebugDo = "Go";
constexpr const char *kDebugSet = "Set";
// The categories in the order they are listed; one not named here comes after them.
constexpr std::array<std::string_view, 5> kCategoryOrder{"Gameplay", kControls, kDisplay, "Sound",
                                                         kSystem};
// The single-screen pause menus' colours and places, in points (tools/z3dmods/menu_atlas.py).
constexpr Rgb kInk{58, 40, 28};
constexpr Rgb kPaper{236, 224, 196};
constexpr Rgb kDark{44, 30, 22};
constexpr Rgb kGold{214, 170, 70};
constexpr Rgb kDim{150, 130, 105};
constexpr Rgb kCellFill{245, 236, 212};
constexpr Rgb kCellEdge{200, 180, 140};
constexpr SDL_FPoint kScreen{400.0F, 240.0F};
constexpr float kPanelInset = 4.0F;
constexpr float kPanelRadius = 8.0F;
constexpr float kPanelBorder = 2.0F;
constexpr float kRuleInset = 10.0F;
constexpr float kHeaderRule = 29.0F;
// The footer's rule and its prompts' middle, up from the screen's foot.
constexpr float kFooterRule = 20.0F;
constexpr float kFooterMiddle = 13.0F;
constexpr float kFooterText = 9.5F;
constexpr float kTabLeft = 22.0F;
constexpr float kTabTop = 8.0F;
constexpr float kTabHeight = 16.0F;
constexpr float kTabWidth = 52.0F;
constexpr float kTabGap = 4.0F;
constexpr float kTabRadius = 4.0F;
constexpr float kTabText = 11.5F;
// The paper either side of a name wider than a tab.
constexpr float kTabRoom = 7.0F;
constexpr float kTabPrompt = 13.0F;
constexpr float kRowInset = 24.0F;
constexpr float kRowsTop = 37.0F;
constexpr float kRowHeight = 17.0F;
constexpr float kRowPitch = 20.0F;
constexpr float kRowGap = kRowPitch - kRowHeight;
constexpr float kEarlierWidth = 26.0F;
constexpr float kRowRadius = 3.0F;
constexpr float kRowText = 11.0F;
constexpr float kRowPad = 9.0F;
// The cursor outside its row, as around an item's cell.
constexpr float kCursorGrow = 2.0F;
constexpr float kPageText = 9.0F;
constexpr float kPageHeight = 13.0F;
// Debug's line above the footer: why the game refuses its asks now.
constexpr float kStatusHeight = 14.0F;
constexpr float kScrollInset = 14.0F;
constexpr float kScrollWidth = 3.0F;
constexpr const char *kEarlier = "\u2039";
constexpr const char *kLater = "\u203A";
// Between a choice and the arrows beside it.
constexpr float kArrowGap = 5.0F;

struct Held {
  bool up = false;
  bool down = false;
  bool left = false;
  bool right = false;
  bool change = false;
  bool back = false;
  bool previous = false;
  bool next = false;

  static Held from(const MenuPad &pad) {
    // E is both the next tab and A.
    return {pad.up,         pad.down,     pad.left, pad.right, pad.a && !pad.next,
            pad.b || pad.x, pad.previous, pad.next};
  }
};

} // namespace

OptionsMenu::OptionsMenu(const MenuCanvas &canvas, GameWindow &window, PadInput &pad,
                         GameOptions *options, std::string title, std::string face,
                         const Extra &extra)
    : canvas_(canvas), renderer_(canvas.renderer()), window_(window), pad_(pad), options_(options),
      title_(std::move(title)), face_(std::move(face)), folders_(extra.folders),
      language_(extra.language), update_(extra.update), debug_(extra.debug),
      achievements_(extra.achievements) {
  const auto add = [this](std::string_view name, Row row, const std::string &group = {}) {
    auto found = std::ranges::find(categories_, name, &Category::name);
    if (found == categories_.end()) {
      categories_.push_back({std::string(name), {}});
      found = categories_.end() - 1;
    }
    if (group.empty()) {
      found->rows.push_back(row);
      return;
    }
    const auto same = std::ranges::find_if(found->rows, [&](const Row &each) {
      return each.kind == Row::Kind::Group && groups_[each.option].name == group;
    });
    if (same != found->rows.end()) {
      groups_[same->option].rows.push_back(row);
      return;
    }
    found->rows.push_back({Row::Kind::Group, groups_.size()});
    groups_.push_back({group, {row}});
  };
  for (size_t i = 0; options_ != nullptr && i < options_->items().size(); ++i) {
    const Option &item = options_->items()[i];
    if (!item.hidden) {
      add(item.category, {Row::Kind::Option, i}, item.group);
    }
  }
  add(kDisplay, {Row::Kind::Fullscreen, 0}, kPicture);
  if (folders_ != nullptr && extra.plain) {
    add(kDisplay, {Row::Kind::Folders, kForTextures}, kPicture);
  }
  add(kControls, {Row::Kind::ButtonIcons});
  if (language_ != nullptr) {
    add(kSystem, {Row::Kind::Language});
  }
  if (achievements_ != nullptr) {
    add(kSystem, {Row::Kind::Achievements});
  }
  if (folders_ != nullptr) {
    dumps_ = folders_->knownDumps();
    add(kSystem, {Row::Kind::Folders, 0});
    if (folders_->data()) {
      add(kSystem, {Row::Kind::Data});
    }
    add(kSystem, {Row::Kind::Dumps});
  }
  if (update_ != nullptr) {
    add(kSystem, {Row::Kind::Updates});
  }
  if (extra.titles) {
    add(kSystem, {Row::Kind::Titles, 0});
  }
  add(kSystem, {Row::Kind::Quit});
  if (debug_ != nullptr) {
    if (debug_->asks()) {
      if (!debug_->areas().empty()) {
        add(kDebug, {Row::Kind::Warp});
      }
      add(kDebug, {Row::Kind::Refill});
      if (!debug_->times().empty()) {
        add(kDebug, {Row::Kind::Time});
      }
    }
    add(kDebug, {Row::Kind::SaveState});
    add(kDebug, {Row::Kind::LoadState});
  }
  for (Category &category : categories_) {
    for (Row &row : category.rows) {
      if (row.kind == Row::Kind::Group && groups_[row.option].rows.size() == 1) {
        row = groups_[row.option].rows.front();
      }
    }
    std::ranges::stable_sort(category.rows, {}, [this](const Row &row) {
      return row.kind == Row::Kind::Group
                 ? std::ranges::find(kGroupOrder, groups_[row.option].name) - kGroupOrder.begin()
                 : std::ssize(kGroupOrder);
    });
  }
  std::ranges::stable_sort(categories_, {}, [](const Category &category) {
    return std::ranges::find(kCategoryOrder, category.name) - kCategoryOrder.begin();
  });
}

std::string OptionsMenu::rowId(const Row &row) const {
  switch (row.kind) {
  case Row::Kind::Group: {
    // As one word, for the input tests.
    std::string id = "group:" + groups_[row.option].name;
    std::ranges::replace(id, ' ', '_');
    return id;
  }
  case Row::Kind::Fullscreen:
    return kFullscreenRow;
  case Row::Kind::Language:
    return kLanguageRow;
  case Row::Kind::ButtonIcons:
    return kButtonIconsRow;
  case Row::Kind::Folders:
    return row.option == kForTextures ? kTexturesRow : kFoldersRow;
  case Row::Kind::Data:
    return kDataRow;
  case Row::Kind::Dumps:
    return kDumpsRow;
  case Row::Kind::Dump:
    return "dump";
  case Row::Kind::Updates:
    return "updates";
  case Row::Kind::Update:
    return "update";
  case Row::Kind::UpdateCheck:
    return "update_check";
  case Row::Kind::Achievements:
    return "achievements";
  case Row::Kind::Achievement:
    return "achievement:" + achievements_->list[row.option].id;
  case Row::Kind::Titles:
    return kTitlesRow;
  case Row::Kind::Quit:
    return kQuitRow;
  case Row::Kind::Warp:
    return "warp";
  case Row::Kind::Area:
    return "area:" + debug_->areas()[row.option].name;
  case Row::Kind::Place:
    return "place:" + debug_->areas()[row.option].places[row.place].name;
  case Row::Kind::Refill:
    return "refill";
  case Row::Kind::Time:
    return "time";
  case Row::Kind::SaveState:
    return "save_state";
  case Row::Kind::LoadState:
    return "load_state";
  case Row::Kind::Option:
    break;
  }
  return options_->items()[row.option].id;
}

std::pair<std::string, std::string> OptionsMenu::rowText(const Row &row) const {
  switch (row.kind) {
  case Row::Kind::Option: {
    const Option &item = options_->items()[row.option];
    return {item.label, item.choices[item.value]};
  }
  case Row::Kind::Group:
    return {groups_[row.option].name, {}};
  case Row::Kind::Fullscreen:
    return {kFullscreen, window_.fullscreen() ? "On" : "Off"};
  case Row::Kind::Language:
    return {kLanguage, std::string(language_->name())};
  case Row::Kind::ButtonIcons:
    return {kButtonIcons, std::string(pad_.icons().name())};
  case Row::Kind::Folders:
    if (row.option == kForTextures) {
      return {kTextures, kTexturesNone};
    }
    return {kFolders, kFoldersChange};
  case Row::Kind::Data:
    return {kData, kFoldersChange};
  case Row::Kind::Dumps:
    return {kDumps, {}};
  case Row::Kind::Dump:
    return dumps_[row.option];
  case Row::Kind::Updates:
    return {kUpdates, update_->shown().line};
  case Row::Kind::Update: {
    const AppUpdate::Shown shown = update_->shown();
    return {shown.line, shown.action};
  }
  case Row::Kind::UpdateCheck:
    return {"Look for new versions by itself", update_->automatic() ? "On" : "Off"};
  case Row::Kind::Achievements: {
    const auto have = std::ranges::count_if(achievements_->list, [this](const Achievement &one) {
      return achievements_->earned.contains(one.id);
    });
    return {kAchievements,
            std::to_string(have) + " of " + std::to_string(achievements_->list.size())};
  }
  case Row::Kind::Achievement: {
    const Achievement &one = achievements_->list[row.option];
    const Earned *const have = earned(row);
    if (have == nullptr) {
      return {one.secret ? kSecret : one.title, {}};
    }
    return {one.title, have->at == 0  ? "Had earlier"
                       : have->casual ? "With the Debug menu"
                                      : localTime(static_cast<std::time_t>(have->at), "%Y-%m-%d")};
  }
  case Row::Kind::Titles:
    return {kTitles, kLeaves};
  case Row::Kind::Quit:
    // The debug tools are a running game's.
    return {kQuit, debug_ != nullptr ? kLeaves : ""};
  case Row::Kind::Warp:
    return {"Warp", {}};
  case Row::Kind::Area: {
    const DebugArea &area = debug_->areas()[row.option];
    return {area.name, std::to_string(area.places.size()) + " places"};
  }
  case Row::Kind::Place:
    return {debug_->areas()[row.option].places[row.place].name, {}};
  case Row::Kind::Refill:
    return {"Refill hearts, magic and rupees", {}};
  case Row::Kind::Time:
    return {"Time", debug_->times()[time_].label};
  case Row::Kind::SaveState:
    return {"Save state", {}};
  case Row::Kind::LoadState:
    return {"Load state", debug_->savedState().value_or("None saved")};
  }
  return {};
}

std::string OptionsMenu::changeWord() const {
  switch (row().kind) {
  case Row::Kind::Group:
  case Row::Kind::Updates:
  case Row::Kind::Achievements:
  case Row::Kind::Warp:
  case Row::Kind::Area:
  case Row::Kind::Dumps:
    return kOpen;
  case Row::Kind::Achievement:
  case Row::Kind::Dump:
    return {};
  case Row::Kind::Update: {
    // Nothing to do while it works.
    const std::string action = update_->shown().action;
    return action.empty() ? kUpdateWait : action;
  }
  case Row::Kind::Time:
    return kDebugSet;
  case Row::Kind::Titles:
  case Row::Kind::Quit:
  case Row::Kind::Place:
  case Row::Kind::Refill:
  case Row::Kind::SaveState:
  case Row::Kind::LoadState:
    return kDebugDo;
  case Row::Kind::Option:
  case Row::Kind::Fullscreen:
  case Row::Kind::Language:
  case Row::Kind::ButtonIcons:
  case Row::Kind::Folders:
  case Row::Kind::Data:
  case Row::Kind::UpdateCheck:
    break;
  }
  return kChange;
}

void OptionsMenu::openPage(std::string name, std::vector<Row> rows) {
  pages_.push_back({std::move(name), std::move(rows), selected_});
  first_ = 0;
  status_.clear();
  std::string ids;
  for (const Row &each : pages_.back().rows) {
    ids += " " + rowId(each);
  }
  lucent::info("menu", "options: page {}:{}", pages_.back().name, ids);
  select(0);
}

void OptionsMenu::closePage() {
  const size_t from = pages_.back().from;
  pages_.pop_back();
  first_ = 0;
  status_.clear();
  lucent::info("menu", "options: page closed");
  select(from);
}

bool OptionsMenu::act() {
  const Row chosen = row();
  bool done = false;
  switch (chosen.kind) {
  case Row::Kind::Warp: {
    std::vector<Row> areas;
    areas.reserve(debug_->areas().size());
    for (size_t i = 0; i < debug_->areas().size(); ++i) {
      areas.push_back({Row::Kind::Area, i});
    }
    openPage("Warp", std::move(areas));
    return false;
  }
  case Row::Kind::Area: {
    std::vector<Row> places;
    const DebugArea &area = debug_->areas()[chosen.option];
    places.reserve(area.places.size());
    for (size_t i = 0; i < area.places.size(); ++i) {
      places.push_back({Row::Kind::Place, chosen.option, i});
    }
    openPage(area.name, std::move(places));
    return false;
  }
  case Row::Kind::Place:
    done = debug_->warp(debug_->areas()[chosen.option].places[chosen.place]);
    break;
  case Row::Kind::Refill:
    done = debug_->refill();
    break;
  case Row::Kind::Time:
    done = debug_->setTime(debug_->times()[time_]);
    break;
  case Row::Kind::SaveState:
    done = debug_->saveState();
    status_ = done ? std::string() : "The state could not be saved";
    return done;
  case Row::Kind::LoadState:
    done = debug_->loadState();
    status_ = done                   ? std::string()
              : debug_->savedState() ? "That state is from another install of this game"
                                     : "No state saved yet";
    return done;
  case Row::Kind::Group:
    openPage(groups_[chosen.option].name, groups_[chosen.option].rows);
    return false;
  case Row::Kind::Updates:
    openPage(kUpdates, {{Row::Kind::Update}, {Row::Kind::UpdateCheck}});
    return false;
  case Row::Kind::Dumps: {
    std::vector<Row> all;
    all.reserve(dumps_.size());
    for (size_t i = 0; i < dumps_.size(); ++i) {
      all.push_back({Row::Kind::Dump, i});
    }
    openPage(kDumps, std::move(all));
    return false;
  }
  case Row::Kind::Achievements: {
    std::vector<Row> all;
    all.reserve(achievements_->list.size());
    for (size_t i = 0; i < achievements_->list.size(); ++i) {
      all.push_back({Row::Kind::Achievement, i});
    }
    openPage(kAchievements, std::move(all));
    return false;
  }
  case Row::Kind::Option:
  case Row::Kind::Fullscreen:
  case Row::Kind::Language:
  case Row::Kind::ButtonIcons:
  case Row::Kind::Folders:
  case Row::Kind::Data:
  case Row::Kind::Dump:
  case Row::Kind::Update:
  case Row::Kind::UpdateCheck:
  case Row::Kind::Achievement:
  case Row::Kind::Titles:
  case Row::Kind::Quit:
    return false;
  }
  status_ = done ? std::string() : "Not now: " + std::string(DebugTools::refusal(debug_->state()));
  return done;
}

void OptionsMenu::pickCategory(size_t index) {
  category_ = index;
  selected_ = 0;
  first_ = 0;
  pages_.clear();
  status_.clear();
  std::string rows;
  for (const Row &each : categories_[category_].rows) {
    rows += " " + rowId(each);
    if (each.kind == Row::Kind::Group) {
      for (const Row &inside : groups_[each.option].rows) {
        rows += "/" + rowId(inside);
      }
    }
  }
  lucent::info("menu", "options: category {}:{}", categories_[category_].name, rows);
  select(0);
}

bool OptionsMenu::steps(const Row &row) const {
  return row.kind == Row::Kind::Option || row.kind == Row::Kind::Fullscreen ||
         row.kind == Row::Kind::Language || row.kind == Row::Kind::ButtonIcons ||
         row.kind == Row::Kind::Time || row.kind == Row::Kind::UpdateCheck;
}

bool OptionsMenu::opens(const Row &row) {
  return row.kind == Row::Kind::Group || row.kind == Row::Kind::Updates ||
         row.kind == Row::Kind::Achievements || row.kind == Row::Kind::Dumps ||
         row.kind == Row::Kind::Warp || row.kind == Row::Kind::Area;
}

OptionsMenu::Did OptionsMenu::press() {
  if (row().kind == Row::Kind::Folders) {
    return Did::Folders;
  }
  if (row().kind == Row::Kind::Data) {
    return Did::Data;
  }
  if (row().kind == Row::Kind::Update) {
    update_->act();
    return Did::Stay;
  }
  if (row().kind == Row::Kind::Achievement || row().kind == Row::Kind::Dump) {
    return Did::Stay;
  }
  if (row().kind == Row::Kind::Titles) {
    return Did::Titles;
  }
  if (row().kind == Row::Kind::Quit) {
    lucent::info("menu", "options: quit");
    window_.close();
    return Did::Close;
  }
  // Debug's rows act on A; the Time row's choice is stepped by left and right alone.
  if (opens(row()) || (debug_ != nullptr && categories_[category_].name == kDebug)) {
    return act() ? Did::Close : Did::Stay;
  }
  step(1);
  return Did::Stay;
}

OptionsMenu::Did OptionsMenu::click(SDL_FPoint at) {
  const auto under = [&at](const SDL_FRect &box) {
    return SDL_PointInRectFloat(&at, &box);
  };
  if (const auto tab = std::ranges::find_if(tabBoxes_, under); tab != tabBoxes_.end()) {
    pickCategory(static_cast<size_t>(tab - tabBoxes_.begin()));
    return Did::Stay;
  }
  if (under(earlierBox_)) {
    step(-1);
    return Did::Stay;
  }
  const auto box = std::ranges::find_if(rowBoxes_, under);
  if (box == rowBoxes_.end()) {
    return Did::Stay;
  }
  const size_t index = first_ + static_cast<size_t>(box - rowBoxes_.begin());
  if (index == selected_) {
    return press();
  }
  select(index);
  return Did::Stay;
}

void OptionsMenu::scroll(float down) {
  dragged_ += down;
  const float pitch = kRowPitch * screen().scale;
  const size_t shown = std::max<size_t>(rowBoxes_.size(), 1);
  const size_t last = rows().size() > shown ? rows().size() - shown : 0;
  while (std::abs(dragged_) >= pitch) {
    const bool earlier = dragged_ > 0.0F;
    dragged_ += earlier ? -pitch : pitch;
    if (earlier ? first_ == 0 : first_ >= last) {
      continue;
    }
    first_ = earlier ? first_ - 1 : first_ + 1;
    // The cursor stays among the rows on show.
    if (const size_t held = std::clamp(selected_, first_, first_ + shown - 1); held != selected_) {
      select(held);
    }
  }
}

void OptionsMenu::select(size_t index) {
  selected_ = index;
  lucent::info("menu", "options: row {}", rowId(row()));
}

void OptionsMenu::step(int direction) {
  switch (row().kind) {
  case Row::Kind::Folders:
  case Row::Kind::Data:
  case Row::Kind::Dump:
  case Row::Kind::Titles:
  case Row::Kind::Quit:
  case Row::Kind::Update:
    return;
  case Row::Kind::UpdateCheck:
    update_->setAutomatic(!update_->automatic());
    lucent::info("menu", "options: update_check = {}", update_->automatic() ? "On" : "Off");
    return;
  case Row::Kind::Fullscreen:
    window_.setFullscreen(!window_.fullscreen());
    return;
  case Row::Kind::Language:
    language_->step(direction);
    lucent::info("menu", "options: {} = {}", kLanguageRow, language_->name());
    return;
  case Row::Kind::ButtonIcons:
    pad_.icons().step(direction);
    lucent::info("menu", "options: {} = {}", kButtonIconsRow, pad_.icons().name());
    return;
  case Row::Kind::Achievement:
    select(direction < 0 ? selected_ - std::min(selected_, kAchievementStride)
                         : std::min(selected_ + kAchievementStride, rows().size() - 1));
    return;
  case Row::Kind::Time: {
    const size_t count = debug_->times().size();
    time_ = (time_ + count + (direction < 0 ? count - 1 : 1)) % count;
    lucent::info("menu", "options: time = {}", debug_->times()[time_].label);
    return;
  }
  case Row::Kind::Group:
  case Row::Kind::Updates:
  case Row::Kind::Achievements:
  case Row::Kind::Dumps:
  case Row::Kind::Warp:
  case Row::Kind::Area:
    if (direction > 0) {
      (void)act();
    }
    return;
  case Row::Kind::Place:
  case Row::Kind::Refill:
  case Row::Kind::SaveState:
  case Row::Kind::LoadState:
    return;
  case Row::Kind::Option:
    break;
  }
  options_->step(row().option,
                 direction < 0 ? GameOptions::Step::Previous : GameOptions::Step::Next);
  const Option &item = options_->items()[row().option];
  lucent::info("menu", "options: {} = {}", item.id, item.choices[item.value]);
}

OptionsMenu::Left OptionsMenu::run() {
  (void)window_.takeMenuRequest();
  (void)window_.takeSettingsRequest();
  Held before = Held::from(pad_.menu());
  lucent::info("menu", "options: open for {}", title_);
  MenuMeter meter(canvas_, "options");
  pickCategory(category_);
  Did did = Did::Stay;
  bool restart = false;
  while (!window_.closeRequested() && did == Did::Stay) {
    if (onUpdates()) {
      if (const AppUpdate::Shown shown = update_->shown(); shown.line != updateLine_) {
        updateLine_ = shown.line;
        lucent::info("menu", "options: update: {}", shown.line);
        if (!shown.refusal.empty()) {
          lucent::info("menu", "options: update: not from here: {}", shown.refusal);
        }
      }
      if (update_->restarts()) {
        restart = true;
        break;
      }
    } else if (update_ != nullptr) {
      update_->leave();
    }
    const std::vector<SDL_FPoint> clicks = window_.pollMenu();
    const Held now = Held::from(pad_.menu());
    const auto pressed = [&](bool Held::*button) {
      return now.*button && !(before.*button);
    };
    if (window_.takeMenuRequest() || window_.takeSettingsRequest()) {
      break;
    }
    const size_t tabs = categories_.size();
    if (pressed(&Held::previous)) {
      pickCategory((category_ + tabs - 1) % tabs);
    }
    if (pressed(&Held::next)) {
      pickCategory((category_ + 1) % tabs);
    }
    const size_t count = rows().size();
    if (pressed(&Held::up)) {
      select((selected_ + count - 1) % count);
    }
    if (pressed(&Held::down)) {
      select((selected_ + 1) % count);
    }
    if (pressed(&Held::left)) {
      step(-1);
    }
    if (pressed(&Held::right)) {
      step(1);
    }
    if (pressed(&Held::change)) {
      did = press();
    }
    if (const float down = window_.takeMenuDrag(); down != 0.0F) {
      scroll(down);
    }
    if (!clicks.empty() && did == Did::Stay) {
      // One a frame: what is under the next may have moved.
      did = click(clicks.front());
    }
    if (pressed(&Held::back) && did == Did::Stay) {
      if (pages_.empty()) {
        break;
      }
      closePage();
    }
    before = now;
    draw();
    meter.frame();
  }
  if (update_ != nullptr) {
    update_->leave();
  }
  if (restart) {
    lucent::info("menu", "options: closed for the new version");
    return Left::ForRestart;
  }
  if (did == Did::Folders || did == Did::Data) {
    lucent::info("menu", "options: closed for the folders");
    return did == Did::Data ? Left::ForData : Left::ForFolders;
  }
  lucent::info("menu", "options: closed");
  return did == Did::Titles ? Left::ForTitles : Left::Back;
}

OptionsMenu::Screen OptionsMenu::screen() const {
  const SDL_FPoint pixels = canvas_.size();
  const float scale = std::min(pixels.x / kScreen.x, pixels.y / kScreen.y);
  return {{pixels.x / scale, pixels.y / scale}, scale};
}

float OptionsMenu::text(const Screen &screen, const std::string &line, float size, SDL_FPoint at,
                        Rgb ink, Align align) {
  TTF_Text *made = canvas_.label(canvas_.font(std::round(size * screen.scale), face_), line, ink);
  const SDL_FPoint lettering = textSize(made);
  const float share = align == Align::Left ? 0.0F : align == Align::Middle ? 0.5F : 1.0F;
  canvas_.draw(made, std::round(at.x * screen.scale - lettering.x * share),
               std::round(at.y * screen.scale - lettering.y / 2.0F));
  return lettering.x / screen.scale;
}

void OptionsMenu::drawTabs(const Screen &screen) {
  const float s = screen.scale;
  const float middle = kTabTop + kTabHeight / 2.0F;
  const InUse use = pad_.inUse();
  const auto prompt = [&](bool MenuPad::*held, float x) {
    const Prompt by = PadInput::menuPrompt(held);
    const float tall = std::round(kTabPrompt * s);
    const float wide = canvas_.prompt(by, use, {}, tall, false);
    canvas_.prompt(by, use, {std::round(x * s - wide / 2.0F), std::round(middle * s - tall / 2.0F)},
                   tall, true);
  };
  // Each tab as wide as its name asks; all of them narrower when the row is too long.
  std::vector<float> widths;
  float total = 0.0F;
  TTF_Font *font = canvas_.font(std::round(kTabText * s), face_);
  for (const Category &category : categories_) {
    const float name = textSize(canvas_.label(font, category.name, kInk)).x / s;
    widths.push_back(std::max(kTabWidth, name + 2.0F * kTabRoom));
    total += widths.back() + kTabGap;
  }
  const float fit = std::min((screen.size.x - 2.0F * kTabLeft) / total, 1.0F);
  tabBoxes_.clear();
  prompt(&MenuPad::previous, (kPanelInset + kPanelBorder + kTabLeft) / 2.0F);
  float x = kTabLeft;
  for (size_t i = 0; i < categories_.size(); ++i) {
    const bool chosen = i == category_;
    const float wide = widths[i] * fit;
    const SDL_FRect box{x * s, kTabTop * s, wide * s, kTabHeight * s};
    canvas_.box(box, {kTabRadius * s, chosen ? kInk : kPaper, kInk, std::max(s, 1.0F)});
    text(screen, categories_[i].name, kTabText * fit, {x + wide / 2.0F, middle},
         chosen ? kPaper : kInk, Align::Middle);
    tabBoxes_.push_back(box);
    x += wide + kTabGap * fit;
  }
  prompt(&MenuPad::next, x + (kTabLeft - kPanelInset) / 2.0F - kTabGap);
}

void OptionsMenu::drawRow(const Screen &screen, const Row &row, const SDL_FRect &box,
                          bool selected) {
  const float s = screen.scale;
  const SDL_FRect pixels{box.x * s, box.y * s, box.w * s, box.h * s};
  if (selected) {
    const float grow = kCursorGrow * s;
    canvas_.box({pixels.x - grow, pixels.y - grow, pixels.w + 2.0F * grow, pixels.h + 2.0F * grow},
                {(kRowRadius + kCursorGrow) * s, kGold, kGold, 0.0F});
  }
  canvas_.box(pixels, {kRowRadius * s, kCellFill, kCellEdge, selected ? 0.0F : std::max(s, 1.0F)});
  const auto [label, value] = rowText(row);
  const float middle = box.y + box.h / 2.0F;
  float left = box.x + kRowPad;
  const bool locked = row.kind == Row::Kind::Achievement && earned(row) == nullptr;
  if (row.kind == Row::Kind::Achievement) {
    const Achievement &one = achievements_->list[row.option];
    // On the ink: some of the art is white.
    const SDL_FRect cell{left * s, (middle - kIconCell / 2.0F) * s, kIconCell * s, kIconCell * s};
    canvas_.box(cell, {kRowRadius * s, kInk, kInk, 0.0F});
    if (!locked || !one.secret) {
      const float inset = (kIconCell - kIconSize) / 2.0F * s;
      canvas_.picture(
          achievements_->icons / (one.art + ".png"),
          {cell.x + inset, cell.y + inset, cell.w - 2.0F * inset, cell.h - 2.0F * inset},
          locked ? kLockedShare : 1.0F);
    }
    left += kIconRoom;
  }
  text(screen, label, kRowText, {left, middle}, locked && !selected ? kDim : kInk, Align::Left);
  float right = box.x + box.w - kRowPad;
  // The arrows' room is kept on every row, so a choice stays put as the cursor comes.
  const bool stepped = steps(row);
  const float arrow =
      textSize(canvas_.label(canvas_.font(std::round(kRowText * s), face_), kLater, kInk)).x / s;
  if (stepped || opens(row)) {
    if (selected || opens(row)) {
      text(screen, kLater, kRowText, {right, middle}, selected ? kInk : kDim, Align::Right);
    }
    right -= arrow + kArrowGap;
  }
  if (value.empty()) {
    return;
  }
  const float wide =
      text(screen, value, kRowText, {right, middle}, selected ? kInk : kDim, Align::Right);
  if (stepped && selected) {
    text(screen, kEarlier, kRowText, {right - wide - kArrowGap, middle}, kInk, Align::Right);
    // A finger's width about the arrow, not over the choice.
    const float x = right - wide - kArrowGap;
    earlierBox_ = {(x - kEarlierWidth) * s, (box.y - kRowGap / 2.0F) * s,
                   (kEarlierWidth + kArrowGap) * s, kRowPitch * s};
  }
}

void OptionsMenu::drawRows(const Screen &screen) {
  float top = kRowsTop;
  if (!pages_.empty()) {
    std::string path;
    for (const Page &page : pages_) {
      path += (path.empty() ? "" : " / ") + page.name;
    }
    text(screen, path, kPageText, {kRowInset, top + kPageHeight / 2.0F - kCursorGrow}, kDim,
         Align::Left);
    top += kPageHeight;
  }
  float bottom = screen.size.y - kFooterRule - kCursorGrow;
  const std::vector<Row> &rows = this->rows();
  if (debug_ != nullptr && categories_[category_].name == kDebug) {
    bottom -= kStatusHeight;
    // What was refused, or why the game would refuse a warp now.
    std::string line = status_;
    if (const std::string_view why = DebugTools::refusal(debug_->state());
        line.empty() && !why.empty() && debug_->asks()) {
      line = "Warp, Refill and Time wait: " + std::string(why);
    }
    if (!line.empty()) {
      text(screen, line, kPageText, {kRowInset, bottom + kStatusHeight / 2.0F}, kDim, Align::Left);
    }
  }
  if (const std::string words = wordsBelow(); !words.empty()) {
    bottom -= kAskHeight;
    drawWords(screen, words, bottom + kUpdateGap, bottom + kAskHeight);
  }
  // The rows that fit; the list scrolls to keep the selected one among them.
  const auto shown =
      std::max<size_t>(static_cast<size_t>((bottom - top + kRowPitch - kRowHeight) / kRowPitch), 1);
  first_ = std::min(first_, rows.size() > shown ? rows.size() - shown : 0);
  first_ = std::clamp(first_, selected_ + 1 > shown ? selected_ + 1 - shown : 0, selected_);
  const size_t last = std::min(rows.size(), first_ + shown);
  rowBoxes_.clear();
  earlierBox_ = {};
  float y = top;
  for (size_t i = first_; i < last; ++i) {
    const SDL_FRect box{kRowInset, y, screen.size.x - 2.0F * kRowInset, kRowHeight};
    drawRow(screen, rows[i], box, i == selected_);
    const float s = screen.scale;
    // Down to the next row, so a tap between two is one's.
    rowBoxes_.push_back({box.x * s, (box.y - kRowGap / 2.0F) * s, box.w * s, kRowPitch * s});
    y += kRowPitch;
  }
  if (onUpdates()) {
    drawWords(screen, update_->shown().text, y + kUpdateGap, bottom);
  }
  if (last - first_ < rows.size()) {
    const float s = screen.scale;
    const float tall = static_cast<float>(shown) * kRowPitch - (kRowPitch - kRowHeight);
    const auto share = [&](size_t count) {
      return tall * static_cast<float>(count) / static_cast<float>(rows.size());
    };
    const float x = screen.size.x - kScrollInset - kScrollWidth;
    const float radius = kScrollWidth / 2.0F * s;
    canvas_.box({x * s, top * s, kScrollWidth * s, tall * s}, {radius, kCellEdge, kCellEdge, 0.0F});
    canvas_.box({x * s, (top + share(first_)) * s, kScrollWidth * s, share(shown) * s},
                {radius, kGold, kGold, 0.0F});
  }
}

bool OptionsMenu::onUpdates() const {
  return !pages_.empty() && rows().front().kind == Row::Kind::Update;
}

std::string OptionsMenu::wordsBelow() const {
  switch (row().kind) {
  case Row::Kind::Achievement: {
    const Achievement &one = achievements_->list[row().option];
    return one.secret && earned(row()) == nullptr ? kSecretText : one.text;
  }
  case Row::Kind::Folders: {
    const std::string folders = folders_->shown();
    return folders.empty() ? kFoldersNone : folders;
  }
  case Row::Kind::Data:
    return folders_->data().value_or(std::string());
  case Row::Kind::Dump:
    return kDumpWords;
  default:
    return {};
  }
}

const Earned *OptionsMenu::earned(const Row &row) const {
  const auto found = achievements_->earned.find(achievements_->list[row.option].id);
  return found != achievements_->earned.end() ? &found->second : nullptr;
}

void OptionsMenu::drawWords(const Screen &screen, const std::string &words, float top,
                            float bottom) {
  if (words.empty()) {
    return;
  }
  const float s = screen.scale;
  TTF_Text *const made = canvas_.label(canvas_.font(std::round(kPageText * s), face_), words, kInk);
  TTF_SetTextWrapWidth(made, static_cast<int>((screen.size.x - 2.0F * kRowInset) * s));
  // What does not fit is left out: the release's page has it all.
  const SDL_Rect room{0, static_cast<int>(top * s), static_cast<int>(screen.size.x * s),
                      static_cast<int>((bottom - top) * s)};
  SDL_SetRenderClipRect(renderer_, &room);
  canvas_.draw(made, std::round(kRowInset * s), std::round(top * s));
  SDL_SetRenderClipRect(renderer_, nullptr);
}

void OptionsMenu::drawFooter(const Screen &screen) {
  // Back is Esc on the keyboard, the key that opens the options over a game; in a page Esc still
  // leaves them all, so its Back is Backspace.
  Prompt back = PadInput::menuPrompt(&MenuPad::b);
  if (pages_.empty()) {
    back.key = kSettingsKey;
  }
  std::vector<Hint> hints{
      {{PadInput::menuPrompt(&MenuPad::up), PadInput::menuPrompt(&MenuPad::down)}, kSelect}};
  if (const std::string word = changeWord(); !word.empty()) {
    hints.push_back({{PadInput::menuPrompt(&MenuPad::a)}, word});
  }
  hints.push_back({{back}, pages_.empty() ? kClose : kBack});
  const float size = std::round(kFooterText * screen.scale);
  const float tall = std::round(size * MenuCanvas::kHintArtShare);
  canvas_.hintsFromRight(hints, pad_.inUse(),
                         {(screen.size.x - kRuleInset - kPanelInset) * screen.scale,
                          std::round((screen.size.y - kFooterMiddle) * screen.scale - tall / 2.0F)},
                         size, kInk, face_);
}

void OptionsMenu::draw() {
  const Screen screen = this->screen();
  const float s = screen.scale;
  SDL_SetRenderDrawColor(renderer_, kDark.r, kDark.g, kDark.b, SDL_ALPHA_OPAQUE);
  SDL_RenderClear(renderer_);
  canvas_.box({kPanelInset * s, kPanelInset * s, (screen.size.x - 2.0F * kPanelInset) * s,
               (screen.size.y - 2.0F * kPanelInset) * s},
              {kPanelRadius * s, kPaper, kGold, kPanelBorder * s});
  for (const float y : {kHeaderRule, screen.size.y - kFooterRule}) {
    canvas_.fill(kGold, {std::round(kRuleInset * s), std::round(y * s),
                         std::round((screen.size.x - 2.0F * kRuleInset) * s),
                         std::max(std::round(s), 1.0F)});
  }
  drawTabs(screen);
  drawRows(screen);
  drawFooter(screen);
  canvas_.present();
}

} // namespace z3d::app
