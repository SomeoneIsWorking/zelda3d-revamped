#include "hud.hpp"

#include "achievements.hpp"
#include "emulator.hpp"
#include "fast_forward.hpp"
#include "game_window.hpp"
#include "ocarina_screen.hpp"
#include "prompt_art.hpp"
#include "texture_variants.hpp"

#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_timer.h>
#include <lucent/json.h>
#include <lucent/log.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <fstream>
#include <iterator>
#include <numbers>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace z3d::app {
namespace {

constexpr const char *kHudSet = "hud";
// Touch buttons' marks, painted as the games' icons are.
constexpr const char *kMarkSet = "touch-painted";
// A key's capital against its cap.
constexpr float kKeyLabelShare = 0.45F;
// Shares of a button's size: the item icon in its middle and the glyph on its top left corner.
constexpr float kIconShare = 0.68F;
constexpr float kGlyphShare = 0.46F;
// The smallest glyph that still reads, in top-screen pixels.
constexpr float kGlyphLeast = 11.0F;
// An item's count against its button, and a disabled item's opacity.
constexpr float kCountShare = 0.3F;
constexpr float kDimmed = 0.4F;
// A counter's digits against its icon's height, and the gap before them.
constexpr float kDigitShare = 0.62F;
constexpr float kCounterGap = 0.3F;
// A meter's art is this many times as long as it is tall (port-assets hud/bar).
constexpr float kMeterAspect = 9.0F;
// The game's word art for an action is word_<system language>_<number>; its cell's height
// against the button.
constexpr const char *kWordArt = "word_";
constexpr float kLabelShare = 0.5F;
// On touch: a button's silhouette and the game's icon in its ring, the most of it its word is wide
// and tall, and the ring's tint while a finger holds it.
constexpr float kMarkShare = 0.58F;
constexpr float kWordShare = 0.76F;
constexpr float kWordTall = 0.36F;
constexpr uint32_t kPressedTint = 0xFFD35A;
// Fingers press this far outside a button too, in points.
constexpr float kZoneRoom = 3.0F;
// Where a stick nobody holds is drawn, in points from the corner's two sides.
constexpr float kStickHome = 96.0F;
// A question's answers: a button's height, the least width, the way between two and to the screen's
// side, in points; the letters' share of it; and on the view's 240, where they end over a box at
// the foot and start under one at the top.
constexpr float kAnswerTall = 48.0F;
constexpr float kAnswerWide = 128.0F;
constexpr float kAnswerGap = 10.0F;
constexpr float kAnswerSide = 24.0F;
constexpr float kAnswerLetters = 0.32F;
constexpr float kAnswerFoot = 134.0F;
constexpr float kAnswerHead = 106.0F;
// A text's box at the foot, on the top screen's 400x240.
constexpr ViewRect kTextBox{50.0F, 154.0F, 300.0F, 80.0F};
// The knob against the stick's reach, and how long the buttons outside play stay after a touch.
constexpr float kKnobShare = 0.5F;
constexpr uint64_t kOutsideFor = 5000;
// They wait out a room's change, which is over sooner.
constexpr uint64_t kOutsideAfter = 1500;

std::string text(const lucent::json::Value &object, std::string_view key) {
  const lucent::json::Value *value = object.find(key);
  return value != nullptr && value->string() != nullptr ? *value->string() : std::string();
}

// The word art of `language` where the install cut it ("words": the languages, the first for any
// other); empty when it cut none.
std::string wordsPrefix(const lucent::json::Value &hud, uint8_t language) {
  const lucent::json::Value *words = hud.find("words");
  if (words == nullptr || words->array() == nullptr || words->array()->empty()) {
    return {};
  }
  const lucent::json::Value &first = words->array()->front();
  int64_t chosen = first.integer() ? *first.integer() : 0;
  for (const lucent::json::Value &entry : *words->array()) {
    if (entry.integer() && *entry.integer() == language) {
      chosen = language;
    }
  }
  return kWordArt + std::to_string(chosen) + "_";
}

// The manifest's key for what is said in a 3DS's system language.
std::string_view languageKey(uint8_t language) {
  constexpr uint8_t kFrench = 2;
  constexpr uint8_t kSpanish = 5;
  return language == kFrench ? "fr" : language == kSpanish ? "es" : "en";
}

// A song's note (hud set), white for the song's colour to tint.
constexpr const char *kNote = "note";
// How many arcs a filling hold is drawn in.
constexpr int kChargeSteps = 24;
// Frames a chord flip takes: 10 at 60 a second is 167 ms.
constexpr float kFlipFrames = 10.0F;

// The notice of an achievement: its place on the top screen, under the hearts and the meter, as
// wide as its words need; the share of its time it moves in or out for; and shares of its height.
constexpr ViewRect kNotice{8.0F, 66.0F, 0.0F, 34.0F};
constexpr float kNoticeMove = 0.06F;
constexpr const char *kNoticeKind = "Achievement";
constexpr float kNoticeKindShare = 0.17F;
constexpr float kNoticeKindMiddle = 0.31F;
constexpr float kNoticeTitle = 0.23F;
constexpr float kNoticeTitleMiddle = 0.66F;
constexpr float kNoticeIcon = 0.72F;

// Fast-forward's button, left of the others along the top, and its speed's height in it; without
// touch, the plate that says it is on, on the top screen, and its letters' share.
constexpr TouchPlace kFastPlace{.right = true, .row = 0.0F, .x = 230.0F, .y = 28.0F, .size = 42.0F};
constexpr float kFastLetters = 0.32F;
constexpr ViewRect kFastPlate{189.0F, 4.0F, 22.0F, 13.0F};
constexpr float kFastPlateLetters = 0.5F;

// `at` squashed to `share` of its height about its middle row.
ViewRect squashed(const ViewRect &at, float share) {
  const float height = at.h * share;
  return {at.x, at.y + (at.h - height) / 2.0F, at.w, height};
}

std::optional<Verb> verbNamed(const std::string &name) {
  for (const auto &[text, verb] : kVerbNames) {
    if (text == name) {
      return verb;
    }
  }
  return std::nullopt;
}

// The 3DS buttons a touch button can press by name.
constexpr std::array kTouchButtons{
    std::pair{std::string_view("a"), uint8_t{Settings::NativeButton::A}},
    std::pair{std::string_view("b"), uint8_t{Settings::NativeButton::B}},
    std::pair{std::string_view("x"), uint8_t{Settings::NativeButton::X}},
    std::pair{std::string_view("y"), uint8_t{Settings::NativeButton::Y}},
    std::pair{std::string_view("l"), uint8_t{Settings::NativeButton::L}},
    std::pair{std::string_view("r"), uint8_t{Settings::NativeButton::R}},
    std::pair{std::string_view("start"), uint8_t{Settings::NativeButton::Start}}};

// Where the touch buttons lie, for the input test's fingers (tools/z3dmods/input_test.py).
constexpr lucent::Channel kZonesChannel{"touch-zones"};

// Whether the box that asks is in the picture's lower half.
bool answersAtFoot(const SlotLink::Answers &answers) {
  const float middle =
      answers.first + (static_cast<float>(answers.count) - 1.0F) * answers.pitch / 2.0F;
  return middle > kViewHeight / 2.0F;
}

// A touch button by name; nothing for the free areas.
std::string zoneName(TouchTarget target) {
  switch (target.use) {
  case TouchUse::Verb:
    return std::string(kVerbNames.at(target.which).first);
  case TouchUse::Slot:
    return "slot" + std::to_string(target.which);
  case TouchUse::Button:
    return std::string(std::ranges::find(kTouchButtons, target.which,
                                         &std::pair<std::string_view, uint8_t>::second)
                           ->first);
  case TouchUse::Options:
    return "options";
  case TouchUse::FastForward:
    return "fast_forward";
  case TouchUse::Answer:
    return "answer" + std::to_string(target.which);
  case TouchUse::Ocarina:
    return "ocarina" + std::to_string(target.which);
  default:
    return {};
  }
}

// `rect` grown by `size` about the top screen's corner nearest its middle, so a corner's group
// stays in its corner.
ViewRect aboutCorner(const ViewRect &rect, float size) {
  const float x = rect.x + rect.w / 2.0F <= kViewWidth / 2.0F ? 0.0F : kViewWidth;
  const float y = rect.y + rect.h / 2.0F <= kViewHeight / 2.0F ? 0.0F : kViewHeight;
  return {x + (rect.x - x) * size, y + (rect.y - y) * size, rect.w * size, rect.h * size};
}

// The texture pack's variant whose prompts show what is in use; the pack's own are an Xbox pad's.
const char *variantFor(const InUse &use) {
  switch (use.device) {
  case HostDevice::Keyboard:
    return kKeyTextureVariant;
  case HostDevice::Touch:
    return kTouchTextureVariant;
  case HostDevice::Pad:
    break;
  }
  return use.art == PadArt::PlayStation ? kPlayStationTextureVariant : "";
}

} // namespace

Hud::Hud(GameWindow &window, Emulator &emulator, PadInput &pad, const Shown &shown,
         const GameOptions &options, const Files &files)
    : window_(window), emulator_(emulator), pad_(pad), link_(shown.link), screens_(shown.screens),
      achievements_(shown.achievements), fast_(shown.fast), options_(options) {
  places_.add(kFastPlace);
  const std::filesystem::path &manifest = files.manifest;
  std::ifstream file(manifest);
  if (files.assets.empty() || !file) {
    return;
  }
  const std::string json((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  std::string error;
  const auto document = lucent::json::parse(json, error);
  if (!document) {
    throw std::runtime_error(manifest.string() + " is not JSON " + error);
  }
  const lucent::json::Value *hud = document->find("hud");
  if (hud == nullptr) {
    return;
  }
  const lucent::json::Value *elements = hud->find("elements");
  if (elements == nullptr || elements->array() == nullptr) {
    throw std::runtime_error(manifest.string() + ": \"hud\" wants elements");
  }
  const auto guest = [](const lucent::json::Value &object, std::string_view key) {
    return GuestValue::parse(object, key);
  };
  const auto strings = [](const lucent::json::Value &object, std::string_view key) {
    std::vector<std::string> found;
    if (const lucent::json::Value *list = object.find(key);
        list != nullptr && list->array() != nullptr) {
      for (const lucent::json::Value &entry : *list->array()) {
        found.push_back(entry.string() != nullptr ? *entry.string() : std::string());
      }
    }
    return found;
  };
  const auto conditions = [](const lucent::json::Value &object, std::string_view key) {
    return GuestCondition::parse(object, key);
  };
  show_ = conditions(*hud, "show");
  ammo_ = guest(*hud, "ammo");
  status_ = guest(*hud, "status");
  disabled_ = tableInteger(*hud, "disabled", 0xFF);
  if (const lucent::json::Value *lanes = hud->find("status_lanes");
      lanes != nullptr && lanes->array() != nullptr) {
    for (const lucent::json::Value &lane : *lanes->array()) {
      if (!lane.integer()) {
        throw std::runtime_error(manifest.string() + ": hud status_lanes lists button indices");
      }
      statusLanes_.push_back(static_cast<uint32_t>(*lane.integer()));
    }
  }
  if (const lucent::json::Value *indices = hud->find("ammo_index");
      indices != nullptr && indices->array() != nullptr) {
    for (const lucent::json::Value &pair : *indices->array()) {
      const lucent::json::Array *both = pair.array();
      const bool isPair = both != nullptr && both->size() == 2;
      const std::optional<int64_t> item = isPair ? both->front().integer() : std::nullopt;
      const std::optional<int64_t> index = isPair ? both->back().integer() : std::nullopt;
      if (!item || !index) {
        throw std::runtime_error(manifest.string() + ": hud ammo_index holds [item, index] pairs");
      }
      ammoIndex_.emplace_back(static_cast<uint32_t>(*item), static_cast<uint32_t>(*index));
    }
  }
  if (const lucent::json::Value *list = hud->find("lent");
      list != nullptr && list->array() != nullptr) {
    for (const lucent::json::Value &entry : *list->array()) {
      lent_.push_back({conditions(entry, "when"),
                       entry.find("item") != nullptr
                           ? std::optional<uint32_t>(tableInteger(entry, "item", 0))
                           : std::nullopt,
                       guest(entry, "count"), tableInteger(entry, "over", 0)});
    }
  }
  upgrades_ = guest(*hud, "upgrades");
  upgradeMasks_ = guest(*hud, "upgrade_masks");
  upgradeShifts_ = guest(*hud, "upgrade_shifts");
  upgradeCapacities_ = guest(*hud, "upgrade_capacities");
  upgradeLevels_ = tableInteger(*hud, "upgrade_levels", 0);
  if (const lucent::json::Value *list = hud->find("ammo_full");
      list != nullptr && list->array() != nullptr) {
    for (const lucent::json::Value &entry : *list->array()) {
      FullAt at{tableInteger(entry, "item", 0), std::nullopt, tableInteger(entry, "most", 0)};
      if (entry.find("upgrade") != nullptr) {
        at.upgrade = tableInteger(entry, "upgrade", 0);
      }
      if (entry.find("item") == nullptr || (at.upgrade.has_value() == (at.most != 0)) ||
          (at.upgrade && upgradeLevels_ == 0)) {
        throw std::runtime_error(manifest.string() +
                                 ": hud ammo_full holds an item with an upgrade or a most");
      }
      ammoFull_.push_back(at);
    }
  }
  if (const lucent::json::Value *list = hud->find("songs");
      list != nullptr && list->array() != nullptr) {
    const uint8_t language = emulator_.systemLanguage();
    std::vector<OcarinaScreen::Song> songs;
    for (const lucent::json::Value &entry : *list->array()) {
      const std::string named = text(entry, languageKey(language));
      songs.push_back({static_cast<uint8_t>(tableInteger(entry, "row", 0)),
                       tableInteger(entry, "colour", HudAtlas::kNoTint),
                       named.empty() ? text(entry, "en") : named});
      songColours_.push_back(songs.back().colour);
    }
    ocarina_ = std::make_unique<OcarinaScreen>(window_, pad_, link_, language, std::move(songs));
  }
  if (const lucent::json::Value *instrument = hud->find("instrument")) {
    instrument_ = guest(*instrument, "value");
    instruments_ = strings(*instrument, "art");
    const auto points = [&manifest](const lucent::json::Value &list) {
      std::vector<SDL_FPoint> found;
      for (const lucent::json::Value &point : *list.array()) {
        const lucent::json::Array *both = point.array();
        if (both == nullptr || both->size() != 2 || !both->front().real() || !both->back().real()) {
          throw std::runtime_error(manifest.string() + ": hud instrument notes are [x, y] pairs");
        }
        found.push_back(
            {static_cast<float>(*both->front().real()), static_cast<float>(*both->back().real())});
      }
      return found;
    };
    if (const lucent::json::Value *notes = instrument->find("notes");
        notes != nullptr && notes->array() != nullptr) {
      for (const lucent::json::Value &list : *notes->array()) {
        instrumentNotes_.push_back(list.array() != nullptr ? points(list)
                                                           : std::vector<SDL_FPoint>{});
      }
    }
    if (instrumentNotes_.size() != instruments_.size() ||
        !std::ranges::all_of(instrumentNotes_, [](const std::vector<SDL_FPoint> &each) {
          return each.size() == PadInput::kNotes;
        })) {
      throw std::runtime_error(manifest.string() + ": hud instrument wants a place for each note");
    }
  }
  const auto slotOf = [&](const lucent::json::Value &object,
                          std::string_view key) -> std::optional<size_t> {
    if (object.find(key) == nullptr) {
      return std::nullopt;
    }
    const uint32_t slot = tableInteger(object, key, 0);
    if (slot >= kSlotCount) {
      throw std::runtime_error(manifest.string() + ": hud \"" + std::string(key) +
                               "\" is a slot below " + std::to_string(kSlotCount));
    }
    return slot;
  };
  constexpr std::array kKinds{std::pair{std::string_view("hearts"), Kind::Hearts},
                              std::pair{std::string_view("meter"), Kind::Meter},
                              std::pair{std::string_view("counter"), Kind::Counter},
                              std::pair{std::string_view("button"), Kind::Button},
                              std::pair{std::string_view("prompt"), Kind::Prompt},
                              std::pair{std::string_view("panel"), Kind::Panel}};
  for (const lucent::json::Value &entry : *elements->array()) {
    const std::string kind = text(entry, "kind");
    const auto *known = std::ranges::find(kKinds, std::string_view(kind),
                                          &std::pair<std::string_view, Kind>::first);
    if (known == kKinds.end()) {
      throw std::runtime_error(manifest.string() + ": no hud element kind " + kind);
    }
    Element element;
    element.kind = known->second;
    if (const lucent::json::Value *place = entry.find("touch")) {
      element.place = parseTouchPlace(*place, "hud " + kind + ": \"touch\"");
      places_.add(*element.place);
    } else {
      element.rect = parseViewRect(entry.find("rect"), "hud " + kind + ": \"rect\"");
    }
    element.value = guest(entry, "value");
    element.capacity = guest(entry, "capacity");
    element.unit = tableInteger(entry, "unit", 1);
    element.columns = tableInteger(entry, "columns", 10);
    element.full = tableInteger(entry, "full", 0);
    element.icon = text(entry, "icon");
    element.frame = text(entry, "frame");
    element.slot = slotOf(entry, "slot");
    element.chordSlot = slotOf(entry, "chord_slot");
    element.verb = verbNamed(text(entry, "verb"));
    const auto flag = [&entry](std::string_view key) {
      const lucent::json::Value *value = entry.find(key);
      return value != nullptr && value->boolean() != nullptr && *value->boolean();
    };
    element.chord = flag("chord");
    element.assign = flag("assign");
    element.byGame = flag("by_game");
    element.outside = flag("outside");
    element.bare = flag("bare");
    if (const std::string device = text(entry, "device"); !device.empty()) {
      const auto *named = std::ranges::find(kDeviceNames, std::string_view(device),
                                            &std::pair<std::string_view, HostDevice>::first);
      if (named == kDeviceNames.end()) {
        throw std::runtime_error(manifest.string() + ": no hud \"device\" " + device);
      }
      element.device = named->second;
    }
    element.mark = text(entry, "mark");
    if (flag("options")) {
      element.presses = {TouchUse::Options, 0};
    } else if (const std::string button = text(entry, "button"); !button.empty()) {
      const auto *named = std::ranges::find(kTouchButtons, std::string_view(button),
                                            &std::pair<std::string_view, uint8_t>::first);
      if (named == kTouchButtons.end()) {
        throw std::runtime_error(manifest.string() + ": no hud \"button\" " + button);
      }
      element.presses = {TouchUse::Button, named->second};
    }
    element.glyph = text(entry, "glyph");
    if (const lucent::json::Value *looks = entry.find("looks");
        looks != nullptr && looks->array() != nullptr) {
      for (const lucent::json::Value &look : *looks->array()) {
        element.looks.push_back(
            {conditions(look, "when"), text(look, "art"), text(look, "mark"), text(look, "word")});
      }
    }
    element.dim = guest(entry, "dim");
    element.when = conditions(entry, "when");
    element.index = guest(entry, "index");
    element.label = guest(entry, "label");
    element.labelWhen = conditions(entry, "label_when");
    element.valueWhen = conditions(entry, "value_when");
    element.art = strings(entry, "art");
    element.tier = guest(entry, "tier");
    element.limit = guest(entry, "limit");
    if (entry.find("none") != nullptr) {
      element.none = tableInteger(entry, "none", 0);
    }
    if (element.kind == Kind::Hearts && element.art.size() < 2) {
      throw std::runtime_error(manifest.string() +
                               ": hud hearts want \"art\", a heart from empty to full");
    }
    element.longer = guest(entry, "longer");
    element.status = guest(entry, "status");
    elements_.push_back(std::move(element));
  }
  icons_ = manifest.parent_path() / text(*hud, "icons");
  words_ = wordsPrefix(*hud, emulator_.systemLanguage());
  atlas_.emplace(files.assets);
  requireArt();
  frameObservation_ = emulator_.onFrameShown([this] {
    update();
  });
}

HudAtlas &Hud::atlas() {
  if (!atlas_) {
    throw std::logic_error("the HUD has no art to draw with");
  }
  return *atlas_;
}

// Everything the elements name is read once here, so a frame never finds art missing. The game's
// art that depends on its state (an item's icon, an action's word) is what the install cut.
void Hud::requireArt() {
  std::error_code error;
  for (const std::filesystem::directory_entry &file :
       std::filesystem::directory_iterator(icons_, error)) {
    if (file.path().extension() == ".png") {
      HudAtlas::requireImage(file.path());
      art_.insert(file.path().stem().string());
    }
  }
  if (error) {
    throw std::runtime_error("the HUD's game art is not installed: " + icons_.string() + " (" +
                             error.message() + "); install the game's set again");
  }
  const auto piece = [this](const std::string &name) {
    if (!art_.contains(name)) {
      HudAtlas::requireImage(icons_ / (name + ".png"));
    }
  };
  std::ranges::for_each(instruments_, piece);
  bool buttons = false;
  for (const Element &element : elements_) {
    std::ranges::for_each(element.art, piece);
    for (const Look &look : element.looks) {
      if (!look.mark.empty()) {
        atlas().requireSvg(kMarkSet, look.mark);
      } else if (look.word.empty()) {
        piece(look.art);
      }
    }
    if (!element.mark.empty()) {
      atlas().requireSvg(kMarkSet, element.mark);
    }
    switch (element.kind) {
    case Kind::Hearts:
      break;
    case Kind::Meter:
      atlas().requireSvg(kHudSet, "bar");
      atlas().requireSvg(kHudSet, "bar_fill");
      break;
    case Kind::Counter:
      if (element.art.empty()) {
        piece(element.icon);
      }
      break;
    case Kind::Button:
      buttons = true;
      [[fallthrough]];
    case Kind::Panel:
      if (!element.frame.empty()) {
        atlas().requireSvg(kHudSet, element.frame);
      }
      break;
    case Kind::Prompt:
      buttons = true;
      if (!element.glyph.empty()) {
        for (const char *set : kPadSets) {
          atlas().requireSvg(set, element.glyph);
        }
      }
      break;
    }
  }
  if (buttons) {
    atlas().requireSvg(kHudSet, kNote);
    atlas().requireSvg(kKeySet, kKeyCap);
    atlas().requireSvg(kKeySet, kWideCap);
    for (const char *set : kPadSets) {
      for (const auto &[pad, glyph] : kPadGlyphs) {
        atlas().requireSvg(set, std::string(glyph));
      }
      for (const SDL_GamepadAxis trigger :
           {SDL_GAMEPAD_AXIS_LEFT_TRIGGER, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) {
        atlas().requireSvg(set, std::string(glyphOf(trigger)));
      }
    }
    for (const auto &[mouse, cap] : kMouseCaps) {
      atlas().requireSvg(kKeySet, std::string(cap));
    }
  }
}

Hud::~Hud() {
  Settings::values.overlay_quads.clear();
  Settings::values.overlay_image.reset();
  window_.touch().setZones({}, 1.0F, false);
}

std::optional<uint32_t> Hud::read(const GuestValue &value) const {
  return value.read(emulator_);
}

bool Hud::hold(const std::vector<GuestCondition> &conditions) const {
  return allHold(conditions, emulator_);
}

bool Hud::laneDisabled(uint32_t lane) const {
  return status_.bytes != 0 && read({status_.address + lane * status_.bytes, status_.bytes,
                                     status_.pointer}) == disabled_;
}

bool Hud::lending() const {
  return std::ranges::any_of(lent_, [this](const Lent &entry) {
    return hold(entry.when);
  });
}

const Hud::Lent *Hud::lent(const Element &element) const {
  if (element.value.bytes == 0) {
    return nullptr;
  }
  const auto found = std::ranges::find_if(lent_, [this](const Lent &entry) {
    return hold(entry.when);
  });
  return found != lent_.end() ? &*found : nullptr;
}

std::optional<uint32_t> Hud::item(const Element &element, const Lent *lend) const {
  if (lend != nullptr && lend->item) {
    return lend->item;
  }
  return hold(element.valueWhen) ? read(element.value) : std::nullopt;
}

std::optional<uint32_t> Hud::action(const Element &element) const {
  return hold(element.labelWhen) ? read(element.label) : std::nullopt;
}

// Only what is drawn counts: an item without an icon (the game's "none") is an empty ring.
Hud::Face Hud::face(const Element &element, std::optional<size_t> slot) const {
  const auto drawn = [this](std::optional<uint32_t> value, std::string_view prefix) {
    return value && art_.contains(std::string(prefix) + std::to_string(*value)) ? value
                                                                                : std::nullopt;
  };
  if (slot) {
    const SlotLink::Slot &held = link_.slot(*slot);
    if (held.song) {
      return {std::nullopt, held.song, std::nullopt};
    }
    return {drawn(held.item ? std::optional<uint32_t>(*held.item) : std::nullopt, ""), std::nullopt,
            std::nullopt};
  }
  return {drawn(item(element, lent(element)), ""), std::nullopt, drawn(action(element), kWordArt)};
}

void Hud::turn() {
  const uint64_t shown = window_.framesShown();
  const auto frames = static_cast<float>(shown - std::min(flipFrame_, shown));
  flipFrame_ = shown;
  const float step = frames / kFlipFrames;
  flip_ = pad_.chordHeld() ? std::min(1.0F, flip_ + step) : std::max(0.0F, flip_ - step);
}

void Hud::update() {
  turn();
  pad_.lendItem(lending());
  quads_.clear();
  zones_.clear();
  const auto [width, height] = window_.pixelSize();
  const HudLook look = options_.hudLook();
  const ViewPlace &before = screen_.view;
  if (width != before.window.width || height != before.window.height ||
      window_.view() != before.view || look.size != look_.size) {
    atlas().clear();
  }
  screen_ = {{{width, height}, window_.view()}, window_.safeArea(), window_.point()};
  look_ = look;
  if (over_) {
    over_(
        {atlas(), screen_.safe, [this](const HudSprite &sprite, const ViewRect &at, float opacity) {
           if (sprite.w > 0.0F) {
             quads_.push_back(
                 {sprite.x, sprite.y, sprite.w, sprite.h, at.x, at.y, at.w, at.h, opacity});
           }
         }});
  } else {
    showGame();
  }
  Settings::values.overlay_image = atlas().image();
  Settings::values.overlay_quads = quads_;
  selectTextureVariant(TextureVariantOwner::Hud, variantFor(pad_.inUse()));
}

void Hud::showGame() {
  if (ocarina_) {
    ocarina_->update();
  }
  const View view = this->view();
  if (view != View::None) {
    const HostDevice device = pad_.lastDevice();
    for (const Element &element : elements_) {
      // A text box may lie under anything but the counters in the bottom corner.
      if (view == View::Play && link_.textUp() && element.kind != Kind::Counter) {
        continue;
      }
      if (isUp(element, view) && element.device.value_or(device) == device && hold(element.when)) {
        draw(element);
      }
    }
  }
  if (ocarina_) {
    showOcarina();
  }
  showFast(view);
  layTouch(view);
  notice();
}

void Hud::showOcarina() {
  const SDL_FRect &safe = screen_.safe;
  const ViewRect box = viewWindowRect(screen_.view, kTextBox);
  // The games count one played freely as a text, which has no box.
  const bool text = link_.textUp() && link_.ocarina().state != SlotLink::OcarinaState::Free;
  ocarina_->draw({atlas(), safe, screen_.point, text ? box.y : safe.y + safe.h,
                  text ? box.x : safe.x + safe.w, text ? box.x + box.w : safe.x,
                  [this](const HudSprite &sprite, const ViewRect &at, float opacity) {
                    quad(sprite, at, opacity);
                  },
                  [this](const Prompt &by, SDL_FPoint at, float size) {
                    prompt(by, at.x, at.y, size);
                  },
                  [this](const Prompt &by, float size) {
                    return promptWide(by, size);
                  },
                  [this](float tall) {
                    HudPen::Instrument found;
                    const size_t which = instrument_.bytes != 0 ? read(instrument_).value_or(0) : 0;
                    if (which < instruments_.size()) {
                      found.art = art(instruments_[which], 0.0F, tall);
                      std::ranges::copy(instrumentNotes_[which], found.notes.begin());
                    }
                    return found;
                  },
                  [this](size_t slot, const ViewRect &at) {
                    slotContent(slot, at);
                  },
                  [this](size_t slot) -> std::optional<ViewRect> {
                    const auto button =
                        std::ranges::find_if(elements_, [slot](const Element &element) {
                          return element.place && element.slot == slot;
                        });
                    return button != elements_.end() ? std::optional(boxOf(*button)) : std::nullopt;
                  },
                  [this](TouchTarget target, const ViewRect &at) {
                    zones_.push_back({target, {at.x, at.y, at.w, at.h}});
                  }});
}

// A screen that assigns slots shows the slots; play shows the rest.
Hud::View Hud::view() {
  if (link_.ocarina().state == SlotLink::OcarinaState::Free) {
    return View::None;
  }
  if (link_.mode() == PadMode::Assign) {
    return View::Assign;
  }
  if (screens_.hudShown() || (!show_.empty() && hold(show_))) {
    played_ = SDL_GetTicks();
    return View::Play;
  }
  if (link_.tapSkips()) {
    return View::Outside;
  }
  const std::optional<uint64_t> touched = window_.touch().lastTouched();
  const uint64_t now = SDL_GetTicks();
  const bool lately =
      touched && now - *touched < kOutsideFor && (!played_ || now - *played_ >= kOutsideAfter);
  return lately && link_.mode() != PadMode::Menu && !link_.screenUp() ? View::Outside : View::None;
}

bool Hud::isUp(const Element &element, View view) const {
  if (element.assign) {
    // Unless the game draws them itself, where they are only pressed.
    return view == View::Assign && element.byGame == link_.slotsDrawn();
  }
  return view == (element.outside ? View::Outside : View::Play);
}

std::optional<TouchTarget> Hud::target(const Element &element) {
  if (element.device != HostDevice::Touch) {
    return std::nullopt;
  }
  if (element.presses) {
    return element.presses;
  }
  if (element.slot) {
    return TouchTarget{TouchUse::Slot, static_cast<uint8_t>(*element.slot)};
  }
  if (element.verb) {
    return TouchTarget{TouchUse::Verb, static_cast<uint8_t>(*element.verb)};
  }
  return std::nullopt;
}

bool Hud::usable(const Element &element) const {
  // An empty slot is nothing to press in play, and would only cover the picture.
  return element.assign || !element.slot || face(element, element.slot) != Face{};
}

ViewRect Hud::boxOf(const Element &element) const {
  ViewRect box;
  if (element.place) {
    box = places_.box(*element.place, {screen_.view, screen_.safe, screen_.point * look_.size});
  } else if (element.byGame) {
    // The game's own screens lie in the view's middle, and the column of slots it draws at the
    // view's side (patch/oot3d/slot_column.cpp).
    box = viewWindowRect(screen_.view, element.rect);
    box.x = cornerWindowRect(screen_.view, screen_.safe, element.rect).x;
  } else if (element.assign) {
    box = viewWindowRect(screen_.view, aboutCorner(element.rect, look_.size));
  } else {
    box = cornerWindowRect(screen_.view, screen_.safe, aboutCorner(element.rect, look_.size));
  }
  // Whole window pixels, so a sprite is drawn pixel for pixel.
  return {std::round(box.x), std::round(box.y), std::round(box.w), std::round(box.h)};
}

void Hud::layTouch(View view) {
  TouchControls &touch = window_.touch();
  const auto wide = static_cast<float>(screen_.view.window.width);
  const auto tall = static_cast<float>(screen_.view.window.height);
  const SDL_FRect left{0.0F, 0.0F, wide / 2.0F, tall};
  const SDL_FRect right{wide / 2.0F, 0.0F, wide / 2.0F, tall};
  const bool plays = ocarina_ && ocarina_->up();
  const bool talk = link_.textUp() && !plays && !link_.screenUp() && view != View::Assign;
  std::string_view use = "stylus";
  const SlotLink::Answers &answers = link_.answers();
  const bool asked = talk && answers.count != 0;
  if (asked) {
    touchAnswers(pad_.lastDevice() == HostDevice::Touch);
    // A tap on its row in the box gives it too.
    for (uint8_t i = 0; answers.pitch > 0.0F && i < answers.count; ++i) {
      const float middle = answers.first + static_cast<float>(i) * answers.pitch;
      const ViewRect row = viewWindowRect(
          screen_.view, {0.0F, middle - answers.pitch / 2.0F, kViewWidth, answers.pitch});
      zones_.push_back({{TouchUse::Answer, i}, {row.x, row.y, row.w, row.h}});
    }
  }
  if (kZonesChannel) {
    reportZones(wide, tall);
  }
  if (plays) {
    use = "the ocarina";
  } else if (talk) {
    // A tap anywhere else goes on, and gives the answer the left side's stick has moved to.
    use = asked ? "answers" : "text";
    zones_.push_back({{TouchUse::Stick, 0}, left});
    zones_.push_back({{TouchUse::Button, Settings::NativeButton::A}, right});
  } else if (link_.tapSkips()) {
    use = "the skip";
    zones_.push_back({{TouchUse::Button, Settings::NativeButton::Start}, {0.0F, 0.0F, wide, tall}});
  } else if (link_.mode() == PadMode::Play && !link_.screenUp()) {
    use = "play";
    zones_.push_back({{TouchUse::Stick, 0}, left});
    zones_.push_back({{TouchUse::Look, 0}, right});
  } else {
    zones_.push_back({{TouchUse::Stylus, 0}, {0.0F, 0.0F, wide, tall}});
  }
  touch.setZones(zones_, screen_.point, talk);
  if (const auto given = touch.takeAnswer()) {
    link_.answer(*given);
  }
  if (use != touchFor_) {
    touchFor_ = use;
    lucent::info("touch", "the screen is for {}", use);
  }
  if (pad_.lastDevice() == HostDevice::Touch) {
    touchStick(asked);
  }
}

void Hud::touchAnswers(bool drawn) {
  const SlotLink::Answers &answers = link_.answers();
  const auto points = [this](float size) {
    return std::round(size * screen_.point);
  };
  const SDL_FRect &safe = screen_.safe;
  const auto count = static_cast<float>(answers.count);
  const float gap = points(kAnswerGap);
  const float side = points(kAnswerSide);
  // Beside the game's box: over one at the foot, under one at the top.
  const bool foot = answersAtFoot(answers);
  const float edge =
      viewWindowRect(screen_.view, {0.0F, foot ? kAnswerFoot : kAnswerHead, 0.0F, 0.0F}).y;
  const float room = foot ? edge - safe.y - gap : safe.y + safe.h - edge - gap;
  const float tall = std::min(points(kAnswerTall), std::floor((room + gap) / count) - gap);
  if (tall <= 0.0F) {
    return;
  }
  const auto letters = static_cast<int>(std::round(tall * kAnswerLetters));
  std::vector<HudSprite> words;
  float wide = points(kAnswerWide);
  for (const std::string &text : answers.words) {
    words.push_back(text.empty() ? HudSprite{} : atlas().text(text, letters, HudInk::Light));
    wide = std::max(wide, words.back().w + 2.0F * side);
  }
  wide = std::min(wide, safe.w - 2.0F * side);
  const float left = std::round(safe.x + safe.w - side - wide);
  const float top = std::round(foot ? edge - count * (tall + gap) + gap : edge);
  for (uint8_t i = 0; i < answers.count; ++i) {
    const ViewRect box{left, top + static_cast<float>(i) * (tall + gap), wide, tall};
    zones_.push_back({{TouchUse::Answer, i}, {box.x, box.y, box.w, box.h}});
    if (!drawn) {
      continue;
    }
    quad(atlas().plate(static_cast<int>(wide), static_cast<int>(tall), i == answers.on), box);
    const HudSprite &text = words[i];
    const float shrink = text.w > 0.0F ? std::min(1.0F, (wide - side) / text.w) : 1.0F;
    quad(text, {std::round(left + (wide - text.w * shrink) / 2.0F),
                std::round(box.y + (tall + static_cast<float>(letters) * shrink) / 2.0F -
                           text.base * shrink),
                text.w * shrink, text.h * shrink});
  }
}

void Hud::reportZones(float wide, float tall) {
  std::string zones;
  for (const TouchZone &zone : zones_) {
    zones += std::format(" {}={:.4f},{:.4f}", zoneName(zone.target),
                         (zone.box.x + zone.box.w / 2.0F) / wide,
                         (zone.box.y + zone.box.h / 2.0F) / tall);
  }
  if (zones != reported_) {
    lucent::debug(kZonesChannel, "touch zones:{}", zones);
    reported_ = std::move(zones);
  }
}

void Hud::touchStick(bool shown) {
  std::optional<TouchControls::Stick> stick = window_.touch().stick();
  if (!stick && shown) {
    // At rest in the corner a thumb comes down in.
    const float in = kStickHome * screen_.point;
    // Clear of a box at the foot, whose text it would cover.
    const SlotLink::Answers &answers = link_.answers();
    const float foot = answersAtFoot(answers)
                           ? viewWindowRect(screen_.view, {0.0F, kAnswerFoot, 0.0F, 0.0F}).y
                           : screen_.safe.y + screen_.safe.h;
    const float reach = TouchControls::kStickRadius * screen_.point;
    const SDL_FPoint home{screen_.safe.x + in,
                          std::max(screen_.safe.y + reach,
                                   std::min(screen_.safe.y + screen_.safe.h - in, foot - reach))};
    stick = {home, home};
  }
  if (!stick) {
    return;
  }
  const auto ring = [this](SDL_FPoint middle, float radius) {
    const float size = std::round(radius * 2.0F);
    quad(atlas().svg(kHudSet, "ring", static_cast<int>(size), static_cast<int>(size)),
         {std::round(middle.x - radius), std::round(middle.y - radius), size, size});
  };
  const float reach = TouchControls::kStickRadius * screen_.point;
  ring(stick->middle, reach);
  // The knob stays within the ring, where the thumb may be further out; it stands out by its darker
  // glass.
  const SDL_FPoint out{stick->at.x - stick->middle.x, stick->at.y - stick->middle.y};
  const float share = std::min(1.0F, reach / std::max(std::hypot(out.x, out.y), 1.0F));
  const SDL_FPoint knob{stick->middle.x + out.x * share, stick->middle.y + out.y * share};
  ring(knob, reach * kKnobShare);
  ring(knob, reach * kKnobShare);
}

void Hud::touchButton(const Element &element, const ViewRect &box) {
  const std::optional<TouchTarget> presses = target(element);
  if (!presses || !usable(element)) {
    return;
  }
  const float room = kZoneRoom * screen_.point;
  zones_.push_back(
      {*presses, {box.x - room, box.y - room, box.w + 2.0F * room, box.h + 2.0F * room}});
  if (element.byGame) {
    return;
  }
  quad(atlas().svg(kHudSet, element.frame, static_cast<int>(box.w), static_cast<int>(box.h),
                   window_.touch().pressed(*presses) ? kPressedTint : HudAtlas::kNoTint),
       box);
  const auto middle = [&box](const HudSprite &sprite) {
    return ViewRect{std::round(box.x + (box.w - sprite.w) / 2.0F),
                    std::round(box.y + (box.h - sprite.h) / 2.0F), sprite.w, sprite.h};
  };
  const auto painted = [&](const std::string &name, float opacity) {
    const auto size = static_cast<int>(std::round(box.w * kMarkShare));
    const HudSprite mark = atlas().svg(kMarkSet, name, size, size);
    quad(mark, middle(mark), opacity);
  };
  // One of the game's words, under the item if there is one, across the ring's foot.
  const auto wordOf = [&](const std::string &number, bool below) {
    const std::string name = words_ + number;
    if (words_.empty() || !art_.contains(name)) {
      return false;
    }
    HudSprite word = art(name, 0.0F, std::round(box.h * kWordTall));
    if (const float room = box.w * kWordShare; word.w > room) {
      word = art(name, 0.0F, std::floor(word.h * room / word.w));
    }
    ViewRect at = middle(word);
    if (below) {
      at.y = std::round(box.y + box.h - word.h);
    }
    quad(word, at);
    return true;
  };
  const float dim = read(element.dim).value_or(0) != 0 ? kDimmed : 1.0F;
  if (const auto look = std::ranges::find_if(element.looks,
                                             [this](const Look &each) {
                                               return hold(each.when);
                                             });
      look != element.looks.end()) {
    if (!look->mark.empty()) {
      painted(look->mark, dim);
      return;
    }
    if (!look->word.empty()) {
      (void)wordOf(look->word, false);
      return;
    }
    picture(look->art, box, dim);
    return;
  }
  const Face shown = face(element, element.slot);
  if (element.slot) {
    slotContent(*element.slot, box);
  } else if (shown.item) {
    const Lent *lend = lent(element);
    content(box, shown.item, std::nullopt,
            element.status.bytes != 0 && read(element.status) == disabled_, lend);
  }
  const std::optional<uint32_t> number = element.slot ? std::nullopt : action(element);
  const bool worded = number && wordOf(std::to_string(*number), shown.item.has_value());
  if (!worded && !element.slot && !shown.item && !element.mark.empty()) {
    painted(element.mark, dim);
  }
}

void Hud::showFast(View view) {
  const bool covered = view == View::Assign || link_.mode() == PadMode::Menu || link_.screenUp() ||
                       (ocarina_ && ocarina_->up());
  const bool touch = pad_.lastDevice() == HostDevice::Touch;
  const bool offered = touch && fast_.speed() > 1.0 && view == View::Play && !link_.textUp();
  if (covered || (!fast_.on() && !offered)) {
    return;
  }
  ViewRect box;
  float letters = 0.0F;
  if (touch) {
    box = places_.box(kFastPlace, {screen_.view, screen_.safe, screen_.point * look_.size});
    box = {std::round(box.x), std::round(box.y), std::round(box.w), std::round(box.h)};
    letters = box.h * kFastLetters;
    constexpr TouchTarget kTarget{TouchUse::FastForward, 0};
    const float room = kZoneRoom * screen_.point;
    zones_.push_back(
        {kTarget, {box.x - room, box.y - room, box.w + 2.0F * room, box.h + 2.0F * room}});
    const bool lit = fast_.on() || window_.touch().pressed(kTarget);
    quad(atlas().svg(kHudSet, "ring", static_cast<int>(box.w), static_cast<int>(box.h),
                     lit ? kPressedTint : HudAtlas::kNoTint),
         box);
  } else {
    box = viewWindowRect(screen_.view, kFastPlate);
    box = {std::round(box.x), std::round(box.y), std::round(box.w), std::round(box.h)};
    letters = box.h * kFastPlateLetters;
    quad(atlas().plate(static_cast<int>(box.w), static_cast<int>(box.h)), box);
  }
  const int capital = static_cast<int>(std::round(letters));
  const HudSprite words = atlas().text(std::format("{}x", fast_.speed()), capital, HudInk::Light);
  quad(words, {std::round(box.x + (box.w - words.w) / 2.0F),
               std::round(box.y + (box.h + static_cast<float>(capital)) / 2.0F) - words.base,
               words.w, words.h});
}

void Hud::notice() {
  const Achievements::Notice told = achievements_.notice();
  if (told.achievement == nullptr) {
    return;
  }
  ViewRect box = cornerWindowRect(screen_.view, screen_.safe, kNotice);
  box = {std::round(box.x), std::round(box.y), std::round(box.w), std::round(box.h)};
  const auto capital = [&box](float share) {
    return std::round(box.h * share);
  };
  const HudSprite title =
      atlas().text(told.achievement->title, static_cast<int>(capital(kNoticeTitle)), HudInk::Light);
  const HudSprite kind =
      atlas().text(kNoticeKind, static_cast<int>(capital(kNoticeKindShare)), HudInk::Full);
  const float icon = std::round(box.h * kNoticeIcon);
  const float margin = std::round((box.h - icon) / 2.0F);
  const float left = box.x + margin + icon + margin;
  box.w = std::max(title.w, kind.w) + left - box.x + 2.0F * margin;
  // In from the left and out again.
  const float out =
      std::min({1.0F, told.through / kNoticeMove, (1.0F - told.through) / kNoticeMove});
  const auto line = [&](const HudSprite &words, float middle, float height) {
    quad(words,
         {left, box.y + std::round(box.h * middle + height / 2.0F) - words.base, words.w, words.h},
         out);
  };
  const size_t first = quads_.size();
  quad(atlas().plate(static_cast<int>(box.w), static_cast<int>(box.h)), box, out);
  quad(art(told.achievement->art, icon, icon), {box.x + margin, box.y + margin, icon, icon}, out);
  line(kind, kNoticeKindMiddle, capital(kNoticeKindShare));
  line(title, kNoticeTitleMiddle, capital(kNoticeTitle));
  const float slide = std::round((1.0F - out) * (box.w + box.x));
  for (size_t i = first; i < quads_.size(); ++i) {
    quads_[i].x -= slide;
  }
}

// `sprite` drawn at `at` window pixels.
void Hud::quad(const HudSprite &sprite, const ViewRect &at, float opacity) {
  if (sprite.w <= 0.0F) {
    return;
  }
  quads_.push_back(
      {sprite.x, sprite.y, sprite.w, sprite.h, at.x, at.y, at.w, at.h, opacity * look_.opacity});
}

HudSprite Hud::art(const std::string &name, float width, float height) {
  return atlas().image(icons_, name, static_cast<int>(width), static_cast<int>(height));
}

void Hud::draw(const Element &element) {
  ViewRect box = boxOf(element);
  if (element.device == HostDevice::Touch) {
    touchButton(element, box);
    return;
  }
  const auto sized = [&](const char *set, const std::string &name, float w, float h) {
    return atlas().svg(set, name, static_cast<int>(w), static_cast<int>(h));
  };
  switch (element.kind) {
  case Kind::Hearts: {
    const std::optional<uint32_t> health = read(element.value);
    const std::optional<uint32_t> capacity =
        element.full != 0 ? std::optional(element.full) : read(element.capacity);
    if (!health || !capacity || element.unit == 0 || element.columns == 0) {
      return;
    }
    // The game's parts of a heart: the last art is a whole one, the ones before it equal shares of
    // the rest.
    const auto parts = static_cast<uint32_t>(element.art.size() - 1);
    for (uint32_t i = 0; i < *capacity / element.unit; ++i) {
      const uint32_t row = i / element.columns;
      const ViewRect at{box.x + static_cast<float>(i % element.columns) * box.w,
                        box.y + static_cast<float>(row) * box.h, box.w, box.h};
      const uint32_t before = i * element.unit;
      const uint32_t held = *health <= before ? 0 : std::min(element.unit, *health - before);
      const uint32_t part = held == element.unit || element.unit < 2
                                ? (held != 0 ? parts : 0)
                                : (held * (parts - 1) + element.unit - 2) / (element.unit - 1);
      quad(art(element.art[part], box.w, box.h), at);
    }
    return;
  }
  case Kind::Meter: {
    const std::optional<uint32_t> value = read(element.value);
    const uint32_t lengths = read(element.longer).value_or(0) != 0 ? 2 : 1;
    const uint32_t full =
        element.full != 0 ? element.full * lengths : read(element.capacity).value_or(0);
    if (!value || full == 0) {
      return;
    }
    box.w = std::round(box.h * kMeterAspect * static_cast<float>(lengths));
    quad(sized(kHudSet, "bar", box.w, box.h), box);
    // The fill's left share.
    const float share = std::min(1.0F, static_cast<float>(*value) / static_cast<float>(full));
    const HudSprite fill = sized(kHudSet, "bar_fill", box.w, box.h);
    if (fill.w > 0.0F && share > 0.0F) {
      quads_.push_back(
          {fill.x, fill.y, fill.w * share, fill.h, box.x, box.y, box.w * share, box.h, 1.0F});
    }
    return;
  }
  case Kind::Counter: {
    const uint32_t index = element.index.bytes != 0 ? read(element.index).value_or(0) : 0;
    const std::optional<uint32_t> value = read({element.value.address + index * element.value.bytes,
                                                element.value.bytes, element.value.pointer});
    if (!value || value == element.none) {
      return;
    }
    const uint32_t tier = element.tier.bytes != 0 ? read(element.tier).value_or(0) : 0;
    const std::string &icon = element.art.empty()
                                  ? element.icon
                                  : element.art[std::min<size_t>(tier, element.art.size() - 1)];
    quad(art(icon, box.h, box.h), {box.x, box.y, box.h, box.h});
    std::optional<uint32_t> limit;
    if (element.limit.bytes != 0) {
      limit = read({element.limit.address + tier * element.limit.bytes, element.limit.bytes,
                    element.limit.pointer});
    }
    const float digit = std::round(box.h * kDigitShare);
    const HudSprite number = atlas().text(std::to_string(*value), static_cast<int>(digit),
                                          limit && *value >= *limit ? HudInk::Full : HudInk::Light);
    quad(number, {box.x + box.h + std::round(box.h * kCounterGap),
                  box.y + std::round((box.h + digit) / 2.0F) - number.base, number.w, number.h});
    return;
  }
  case Kind::Button:
    button(element, box);
    return;
  case Kind::Panel:
    quad(sized(kHudSet, element.frame, box.w, box.h), box);
    return;
  case Kind::Prompt: {
    if (!element.glyph.empty()) {
      quad(sized(padSet(pad_.inUse().art), element.glyph, box.w, box.h), box);
      return;
    }
    Prompt by = element.verb ? PadInput::verbPrompt(*element.verb) : Prompt{};
    if (element.chord) {
      by.pad = PadInput::kChord;
    }
    if (element.looks.empty()) {
      prompt(by, box.x, box.y, box.h);
      return;
    }
    const auto look = std::ranges::find_if(element.looks, [this](const Look &l) {
      return hold(l.when);
    });
    if (look == element.looks.end()) {
      return;
    }
    quad(art(look->art, box.w, box.h), box, read(element.dim).value_or(0) != 0 ? kDimmed : 1.0F);
    const float size = std::max(std::round(box.w * kGlyphShare), kGlyphLeast);
    prompt(by, box.x - std::round(size / 4.0F), box.y - std::round(size / 4.0F), size);
    return;
  }
  }
}

// One of the game's pictures in a ring's middle.
void Hud::picture(const std::string &name, const ViewRect &box, float opacity) {
  const float size = std::round(box.w * kIconShare);
  HudSprite icon = art(name, 0.0F, size);
  if (icon.w > size) {
    icon = art(name, 0.0F, std::floor(size * size / icon.w));
  }
  quad(icon,
       {std::round(box.x + (box.w - icon.w) / 2.0F), std::round(box.y + (box.h - icon.h) / 2.0F),
        icon.w, icon.h},
       opacity);
}

void Hud::button(const Element &element, const ViewRect &box) {
  // What it shows: a slot's content (the chord's slot while that is held), else the item it reads.
  // A button whose two pages differ turns over, and shows the chord's page from the turn's middle.
  const std::optional<size_t> chordSlot = element.assign ? std::nullopt : element.chordSlot;
  const bool flips = chordSlot && face(element, element.slot) != face(element, chordSlot);
  const bool chordPage = flips ? flip_ >= 0.5F : chordSlot && pad_.chordHeld();
  const std::optional<size_t> slot = chordPage ? chordSlot : element.slot;
  const float share = flips ? std::abs(std::cos(std::numbers::pi_v<float> * flip_)) : 1.0F;
  // The ring, its icon and its count turn about the ring's middle row, the action's word about
  // its own; the prompt stays whole, so it reads all the way through.
  const size_t card = quads_.size();
  if (!element.frame.empty()) {
    quad(atlas().svg(kHudSet, element.frame, static_cast<int>(box.w), static_cast<int>(box.h)),
         box);
  }
  if (slot) {
    slotContent(*slot, box);
  } else {
    const Lent *lend = lent(element);
    content(box, item(element, lend), std::nullopt,
            element.status.bytes != 0 && read(element.status) == disabled_, lend);
    if (const auto look = std::ranges::find_if(element.looks,
                                               [this](const Look &each) {
                                                 return hold(each.when);
                                               });
        look != element.looks.end()) {
      picture(look->art, box, 1.0F);
    }
  }
  const float middle = box.y + box.h / 2.0F;
  for (size_t i = card; i < quads_.size() && share < 1.0F; ++i) {
    Settings::OverlayQuad &turned = quads_[i];
    turned.y = middle + (turned.y - middle) * share;
    turned.height *= share;
  }
  if (const std::optional<uint32_t> number =
          slot || words_.empty() ? std::nullopt : action(element);
      number && art_.contains(words_ + std::to_string(*number))) {
    // The game's word for the action, centred under the button.
    const float height = std::round(box.h * kLabelShare);
    const HudSprite word = art(words_ + std::to_string(*number), 0.0F, height);
    quad(word,
         squashed({std::round(box.x + (box.w - word.w) / 2.0F), box.y + box.h, word.w, word.h},
                  share));
  }
  if (element.bare) {
    return;
  }
  const float size = std::max(std::round(box.w * kGlyphShare), kGlyphLeast);
  const Prompt by = slot           ? PadInput::slotPrompt(*slot)
                    : element.verb ? PadInput::verbPrompt(*element.verb)
                                   : Prompt{};
  prompt(by, box.x - std::round(size / 4.0F), box.y - std::round(size / 4.0F), size);
}

void Hud::slotContent(size_t slot, const ViewRect &box) {
  const SlotLink::Slot &held = link_.slot(slot);
  // The game keeps a status for its own buttons only: a slot on one has that button's, a slot
  // on none is as usable as the buttons it could take.
  content(box, held.item, held.song,
          held.lane != 0
              ? laneDisabled(held.lane)
              : !statusLanes_.empty() && std::ranges::all_of(statusLanes_, [this](uint32_t lane) {
                  return laneDisabled(lane);
                }));
  if (const int step = static_cast<int>(std::ceil(held.charge * kChargeSteps)); step > 0) {
    quad(atlas().arc(static_cast<int>(box.w), step, kChargeSteps), box);
  }
}

void Hud::content(const ViewRect &box, std::optional<uint32_t> item, std::optional<uint8_t> song,
                  bool dimmed, const Lent *lent) {
  const float size = std::round(box.w * kIconShare);
  const float inset = std::round((box.w - size) / 2.0F);
  const ViewRect at{box.x + inset, box.y + inset, size, size};
  if (song) {
    const uint32_t colour = *song < songColours_.size() ? songColours_[*song] : HudAtlas::kNoTint;
    quad(atlas().svg(kHudSet, kNote, static_cast<int>(size), static_cast<int>(size), colour), at);
    return;
  }
  if (!item || !art_.contains(std::to_string(*item))) {
    return;
  }
  quad(art(std::to_string(*item), size, size), at, dimmed ? kDimmed : 1.0F);
  const auto counted = std::ranges::find(ammoIndex_, *item, &std::pair<uint32_t, uint32_t>::first);
  std::optional<uint32_t> count;
  if (lent != nullptr) {
    if (const std::optional<uint32_t> held = read(lent->count)) {
      count = *held - std::min(*held, lent->over);
    }
  } else if (counted != ammoIndex_.end()) {
    count = read({ammo_.address + counted->second * ammo_.bytes, ammo_.bytes});
  }
  if (count) {
    // Hanging off the ring's bottom, centred: it starts where the icon ends.
    const HudSprite number =
        atlas().text(std::to_string(*count), static_cast<int>(std::round(box.w * kCountShare)),
                     lent == nullptr && full({*item, *count}) ? HudInk::Full : HudInk::Light);
    quad(number,
         {box.x + std::round((box.w - number.w) / 2.0F), box.y + inset + size, number.w, number.h});
  }
}

bool Hud::full(const Stock &stock) const {
  const auto at = std::ranges::find(ammoFull_, stock.item, &FullAt::item);
  if (at == ammoFull_.end()) {
    return false;
  }
  if (!at->upgrade) {
    return stock.count >= at->most;
  }
  const std::optional<uint32_t> held = read(upgrades_);
  const std::optional<uint32_t> mask =
      read({upgradeMasks_.address + *at->upgrade * upgradeMasks_.bytes, upgradeMasks_.bytes});
  const std::optional<uint32_t> shift =
      read({upgradeShifts_.address + *at->upgrade * upgradeShifts_.bytes, upgradeShifts_.bytes});
  if (!held || !mask || !shift) {
    return false;
  }
  const uint32_t level = (*held & *mask) >> *shift;
  if (level >= upgradeLevels_) {
    return false;
  }
  const std::optional<uint32_t> capacity =
      read({upgradeCapacities_.address +
                (*at->upgrade * upgradeLevels_ + level) * upgradeCapacities_.bytes,
            upgradeCapacities_.bytes});
  return capacity && *capacity != 0 && stock.count >= *capacity;
}

float Hud::promptWide(const Prompt &by, float size) {
  if (pad_.lastDevice() != HostDevice::Keyboard || by.mouse || !by.key) {
    return size;
  }
  const std::string name = SDL_GetScancodeName(*by.key);
  if (name.size() <= 1) {
    return size;
  }
  const auto capital = static_cast<int>(std::round(size * kKeyLabelShare));
  return std::max(std::round(size * kWideCapAspect),
                  atlas().text(name, capital, HudInk::Dark).w + std::round(size * kCapWordRoom));
}

void Hud::prompt(const Prompt &by, float x, float y, float size) {
  const ViewRect at{x, y, size, size};
  const auto sized = [&](const char *set, std::string_view name) {
    return atlas().svg(set, std::string(name), static_cast<int>(size), static_cast<int>(size));
  };
  if (pad_.lastDevice() != HostDevice::Keyboard) {
    if (by.trigger) {
      quad(sized(padSet(pad_.inUse().art), glyphOf(*by.trigger)), at);
    } else if (by.pad && !glyphOf(*by.pad).empty()) {
      quad(sized(padSet(pad_.inUse().art), glyphOf(*by.pad)), at);
    }
    return;
  }
  if (by.mouse) {
    if (const auto *cap =
            std::ranges::find(kMouseCaps, *by.mouse, &std::pair<uint8_t, std::string_view>::first);
        cap != kMouseCaps.end()) {
      quad(sized(kKeySet, cap->second), at);
    }
    return;
  }
  if (!by.key) {
    return;
  }
  const float wide = promptWide(by, size);
  if (wide > size) {
    // The cap's ends as they are drawn, its middle as long as the word.
    const float end = std::floor(size / 2.0F);
    const HudSprite cap =
        atlas().svg(kKeySet, kWideCap, static_cast<int>(std::round(size * kWideCapAspect)),
                    static_cast<int>(size));
    const auto part = [&](float from, float length, float to, float drawn) {
      if (length > 0.0F) {
        quad({cap.x + from, cap.y, length, cap.h}, {at.x + to, at.y, drawn, size});
      }
    };
    part(0.0F, end, 0.0F, end);
    part(end, cap.w - 2.0F * end, end, wide - 2.0F * end);
    part(cap.w - end, end, wide - end, end);
  } else {
    quad(sized(kKeySet, kKeyCap), at);
  }
  const float capital = std::round(size * kKeyLabelShare);
  const HudSprite label =
      atlas().text(SDL_GetScancodeName(*by.key), static_cast<int>(capital), HudInk::Dark);
  quad(label, {at.x + std::round((wide - label.w) / 2.0F),
               at.y + std::round((size + capital) / 2.0F) - label.base, label.w, label.h});
}

} // namespace z3d::app
