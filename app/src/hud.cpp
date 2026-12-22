#include "hud.hpp"

#include "emulator.hpp"
#include "game_window.hpp"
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
constexpr float kLookShare = 0.5F;
constexpr float kWordShare = 0.76F;
constexpr float kWordTall = 0.36F;
constexpr uint32_t kPressedTint = 0xFFD35A;
// Fingers press this far outside a button too, in points.
constexpr float kZoneRoom = 3.0F;
// The knob against the stick's reach, and how long the buttons outside play stay after a touch.
constexpr float kKnobShare = 0.5F;
constexpr uint64_t kOutsideFor = 5000;
// They wait out a room's change, which is over sooner.
constexpr uint64_t kOutsideAfter = 1500;

uint32_t integer(const lucent::json::Value &object, std::string_view key, uint32_t otherwise) {
  const lucent::json::Value *value = object.find(key);
  if (value == nullptr) {
    return otherwise;
  }
  if (!value->integer()) {
    throw std::runtime_error("hud: \"" + std::string(key) + "\" is a whole number");
  }
  return static_cast<uint32_t>(*value->integer());
}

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

// A song's note (hud set), white for the song's colour to tint.
constexpr const char *kNote = "note";
// How many arcs a filling hold is drawn in.
constexpr int kChargeSteps = 24;
// Frames a chord flip takes: 10 at 60 a second is 167 ms.
constexpr float kFlipFrames = 10.0F;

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
    std::pair{std::string_view("start"), uint8_t{Settings::NativeButton::Start}}};

// Where the touch buttons lie, for the input test's fingers (tools/z3dmods/input_test.py).
constexpr lucent::Channel kZonesChannel{"touch-zones"};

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

} // namespace

Hud::Hud(GameWindow &window, Emulator &emulator, const PadInput &pad, const SlotLink &link,
         const GameScreens &screens, const GameOptions &options, const Files &files)
    : window_(window), emulator_(emulator), pad_(pad), link_(link), screens_(screens),
      options_(options) {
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
  const auto valueOf = [](const lucent::json::Value &value) {
    GuestValue found{
        integer(value, "address", 0),       static_cast<uint8_t>(integer(value, "bytes", 0)),
        integer(value, "pointer", 0),       static_cast<uint8_t>(integer(value, "shift", 0)),
        integer(value, "mask", UINT32_MAX), std::nullopt};
    if (value.find("hop") != nullptr) {
      found.hop = integer(value, "hop", 0);
    }
    return found;
  };
  const auto guest = [&](const lucent::json::Value &object, std::string_view key) {
    const lucent::json::Value *value = object.find(key);
    return value != nullptr ? valueOf(*value) : GuestValue{};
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
  // { address, bytes, equals } or { address, bytes, least, most }; `equals` may list values, and
  // `except` lists the ones it does not hold for.
  const auto listed = [](const lucent::json::Value &list) {
    std::vector<uint32_t> values;
    for (const lucent::json::Value &value : *list.array()) {
      const std::optional<int64_t> number = value.integer();
      if (!number) {
        throw std::runtime_error("hud: a condition's \"equals\" and \"except\" list whole numbers");
      }
      values.push_back(static_cast<uint32_t>(*number));
    }
    return values;
  };
  const auto conditions = [&](const lucent::json::Value &object, std::string_view key) {
    std::vector<Condition> found;
    const lucent::json::Value *list = object.find(key);
    if (list == nullptr || list->array() == nullptr) {
      return found;
    }
    for (const lucent::json::Value &entry : *list->array()) {
      Condition condition{valueOf(entry), 0, UINT32_MAX, {}, {}};
      if (const lucent::json::Value *except = entry.find("except");
          except != nullptr && except->array() != nullptr) {
        condition.except = listed(*except);
      }
      if (const lucent::json::Value *equals = entry.find("equals");
          equals != nullptr && equals->array() != nullptr) {
        condition.among = listed(*equals);
      } else {
        condition.least = integer(entry, "equals", integer(entry, "least", 0));
        condition.most = integer(entry, "equals", integer(entry, "most", UINT32_MAX));
      }
      found.push_back(std::move(condition));
    }
    return found;
  };
  show_ = conditions(*hud, "show");
  ammo_ = guest(*hud, "ammo");
  status_ = guest(*hud, "status");
  disabled_ = integer(*hud, "disabled", 0xFF);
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
                           ? std::optional<uint32_t>(integer(entry, "item", 0))
                           : std::nullopt,
                       guest(entry, "count"), integer(entry, "over", 0)});
    }
  }
  upgrades_ = guest(*hud, "upgrades");
  upgradeMasks_ = guest(*hud, "upgrade_masks");
  upgradeShifts_ = guest(*hud, "upgrade_shifts");
  upgradeCapacities_ = guest(*hud, "upgrade_capacities");
  upgradeLevels_ = integer(*hud, "upgrade_levels", 0);
  if (const lucent::json::Value *list = hud->find("ammo_full");
      list != nullptr && list->array() != nullptr) {
    for (const lucent::json::Value &entry : *list->array()) {
      FullAt at{integer(entry, "item", 0), std::nullopt, integer(entry, "most", 0)};
      if (entry.find("upgrade") != nullptr) {
        at.upgrade = integer(entry, "upgrade", 0);
      }
      if (entry.find("item") == nullptr || (at.upgrade.has_value() == (at.most != 0)) ||
          (at.upgrade && upgradeLevels_ == 0)) {
        throw std::runtime_error(manifest.string() +
                                 ": hud ammo_full holds an item with an upgrade or a most");
      }
      ammoFull_.push_back(at);
    }
  }
  if (const lucent::json::Value *colours = hud->find("song_colours");
      colours != nullptr && colours->array() != nullptr) {
    for (const lucent::json::Value &colour : *colours->array()) {
      songColours_.push_back(colour.integer() ? static_cast<uint32_t>(*colour.integer())
                                              : HudAtlas::kNoTint);
    }
  }
  const auto slotOf = [&](const lucent::json::Value &object,
                          std::string_view key) -> std::optional<size_t> {
    if (object.find(key) == nullptr) {
      return std::nullopt;
    }
    const uint32_t slot = integer(object, key, 0);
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
    element.unit = integer(entry, "unit", 1);
    element.columns = integer(entry, "columns", 10);
    element.full = integer(entry, "full", 0);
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
        element.looks.push_back({conditions(look, "when"), text(look, "art")});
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
      element.none = integer(entry, "none", 0);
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
  frameObservation_ = emulator_.onFrame([this] {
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
  bool buttons = false;
  for (const Element &element : elements_) {
    std::ranges::for_each(element.art, piece);
    std::ranges::for_each(element.looks, piece, &Look::art);
    if (!element.mark.empty()) {
      atlas().requireSvg(kTouchSet, element.mark);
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
        atlas().requireSvg(kPadSet, element.glyph);
      }
      break;
    }
  }
  if (buttons) {
    atlas().requireSvg(kHudSet, kNote);
    atlas().requireSvg(kKeySet, kKeyCap);
    for (const auto &[pad, glyph] : kPadGlyphs) {
      atlas().requireSvg(kPadSet, std::string(glyph));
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
  if (value.pointer != 0) {
    std::optional<uint32_t> base = read({value.pointer, sizeof(uint32_t)});
    if (value.hop && base && *base != 0) {
      base = read({*base + *value.hop, sizeof(uint32_t)});
    }
    return base && *base != 0
               ? read({*base + value.address, value.bytes, 0, value.shift, value.mask})
               : std::nullopt;
  }
  std::array<uint8_t, sizeof(uint32_t)> bytes{};
  if (value.bytes == 0 || value.bytes > bytes.size() ||
      !emulator_.read(value.address, std::span(bytes).first(value.bytes))) {
    return std::nullopt;
  }
  uint32_t result = 0;
  for (size_t i = 0; i < value.bytes; ++i) {
    result |= static_cast<uint32_t>(bytes[i]) << (8 * i);
  }
  return (result & value.mask) >> value.shift;
}

bool Hud::hold(const std::vector<Condition> &conditions) const {
  return std::ranges::all_of(conditions, [this](const Condition &condition) {
    const std::optional<uint32_t> value = read(condition.value);
    if (!value || std::ranges::find(condition.except, *value) != condition.except.end()) {
      return false;
    }
    return condition.among.empty()
               ? *value >= condition.least && *value <= condition.most
               : std::ranges::find(condition.among, *value) != condition.among.end();
  });
}

bool Hud::laneDisabled(uint32_t lane) const {
  return status_.bytes != 0 && read({status_.address + lane * status_.bytes, status_.bytes,
                                     status_.pointer}) == disabled_;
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
  quads_.clear();
  zones_.clear();
  const View view = this->view();
  if (view != View::None) {
    const auto [width, height] = window_.pixelSize();
    const HudLook look = options_.hudLook();
    if (width != width_ || height != height_ || look.size != look_.size) {
      width_ = width;
      height_ = height;
      atlas().clear();
    }
    look_ = look;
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
  layTouch(view);
  Settings::values.overlay_image = atlas().image();
  Settings::values.overlay_quads = quads_;
  constexpr std::array kVariants{"", kKeyTextureVariant, kTouchTextureVariant};
  selectTextureVariant(TextureVariantOwner::Hud,
                       kVariants.at(static_cast<size_t>(pad_.lastDevice())));
}

// A screen that assigns slots shows the slots; play shows the rest.
Hud::View Hud::view() {
  if (link_.mode() == PadMode::Assign) {
    return View::Assign;
  }
  if (screens_.hudShown() || (!show_.empty() && hold(show_))) {
    played_ = SDL_GetTicks();
    return View::Play;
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
    box = places_.box(*element.place,
                      {width_, height_, window_.safeArea(), window_.point() * look_.size});
  } else {
    // A place the game draws at is as it is.
    box = viewWindowRect(width_, height_,
                         element.byGame ? element.rect : aboutCorner(element.rect, look_.size));
  }
  // Whole window pixels, so a sprite is drawn pixel for pixel.
  return {std::round(box.x), std::round(box.y), std::round(box.w), std::round(box.h)};
}

void Hud::layTouch(View view) {
  TouchControls &touch = window_.touch();
  const auto [width, height] = window_.pixelSize();
  const auto wide = static_cast<float>(width);
  const auto tall = static_cast<float>(height);
  if (kZonesChannel) {
    reportZones(wide, tall);
  }
  const SDL_FRect left{0.0F, 0.0F, wide / 2.0F, tall};
  const SDL_FRect right{wide / 2.0F, 0.0F, wide / 2.0F, tall};
  const bool talk =
      link_.textUp() && !link_.stylusUp() && !link_.screenUp() && view != View::Assign;
  std::string_view use = "stylus";
  if (talk) {
    // A tap anywhere goes on; the left side's stick still moves a choice.
    use = "text";
    zones_.push_back({{TouchUse::Stick, 0}, left});
    zones_.push_back({{TouchUse::Button, Settings::NativeButton::A}, right});
  } else if (link_.mode() == PadMode::Play && !link_.stylusUp() && !link_.screenUp()) {
    use = "play";
    zones_.push_back({{TouchUse::Stick, 0}, left});
    zones_.push_back({{TouchUse::Look, 0}, right});
  } else {
    zones_.push_back({{TouchUse::Stylus, 0}, {0.0F, 0.0F, wide, tall}});
  }
  touch.setZones(zones_, window_.point(), talk);
  if (use != touchFor_) {
    touchFor_ = use;
    lucent::info("touch", "the screen is for {}", use);
  }
  if (pad_.lastDevice() == HostDevice::Touch) {
    touchStick();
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

void Hud::touchStick() {
  const std::optional<TouchControls::Stick> stick = window_.touch().stick();
  if (!stick) {
    return;
  }
  const auto ring = [this](SDL_FPoint middle, float radius) {
    const float size = std::round(radius * 2.0F);
    quad(atlas().svg(kHudSet, "ring", static_cast<int>(size), static_cast<int>(size)),
         {std::round(middle.x - radius), std::round(middle.y - radius), size, size});
  };
  const float reach = TouchControls::kStickRadius * window_.point();
  ring(stick->middle, reach);
  // The knob stands out by its darker glass.
  ring(stick->at, reach * kKnobShare);
  ring(stick->at, reach * kKnobShare);
}

void Hud::touchButton(const Element &element, const ViewRect &box) {
  const std::optional<TouchTarget> presses = target(element);
  if (!presses || !usable(element)) {
    return;
  }
  const float room = kZoneRoom * window_.point();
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
  const float dim = read(element.dim).value_or(0) != 0 ? kDimmed : 1.0F;
  if (const auto look = std::ranges::find_if(element.looks,
                                             [this](const Look &each) {
                                               return hold(each.when);
                                             });
      look != element.looks.end()) {
    const HudSprite icon = art(look->art, 0.0F, std::round(box.h * kLookShare));
    quad(icon, middle(icon), dim);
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
  const std::optional<uint32_t> number =
      element.slot || words_.empty() ? std::nullopt : action(element);
  if (number && art_.contains(words_ + std::to_string(*number))) {
    const std::string name = words_ + std::to_string(*number);
    HudSprite word = art(name, 0.0F, std::round(box.h * kWordTall));
    if (const float room = box.w * kWordShare; word.w > room) {
      word = art(name, 0.0F, std::floor(word.h * room / word.w));
    }
    ViewRect at = middle(word);
    if (shown.item) {
      // Under the item, across the ring's foot.
      at.y = std::round(box.y + box.h - word.h);
    }
    quad(word, at);
  } else if (!element.slot && !shown.item && !element.mark.empty()) {
    const auto size = static_cast<int>(std::round(box.w * kMarkShare));
    const HudSprite mark = atlas().svg(kTouchSet, element.mark, size, size);
    quad(mark, middle(mark), dim);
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
  return atlas().image(icons_ / (name + ".png"), static_cast<int>(width), static_cast<int>(height));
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
      quad(sized(kPadSet, element.glyph, box.w, box.h), box);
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

void Hud::prompt(const Prompt &by, float x, float y, float size) {
  const ViewRect at{x, y, size, size};
  const auto sized = [&](const char *set, std::string_view name) {
    return atlas().svg(set, std::string(name), static_cast<int>(size), static_cast<int>(size));
  };
  if (pad_.lastDevice() != HostDevice::Keyboard) {
    if (by.pad && !glyphOf(*by.pad).empty()) {
      quad(sized(kPadSet, glyphOf(*by.pad)), at);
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
  quad(sized(kKeySet, kKeyCap), at);
  const float capital = std::round(size * kKeyLabelShare);
  const HudSprite label =
      atlas().text(SDL_GetScancodeName(*by.key), static_cast<int>(capital), HudInk::Dark);
  quad(label, {at.x + std::round((size - label.w) / 2.0F),
               at.y + std::round((size + capital) / 2.0F) - label.base, label.w, label.h});
}

} // namespace z3d::app
