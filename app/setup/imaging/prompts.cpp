#include "imaging/prompts.hpp"

#include "../../../patch/common/note_colours.hpp"

#include "imaging/channels.hpp"
#include "imaging/png.hpp"
#include "imaging/resize.hpp"
#include "imaging/tables.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace z3d::setup {

// The edges a stick's icon has an arrow at.
struct StickArrows {
  std::string_view name;
  bool left = false;
  bool right = false;
  bool up = false;
  bool down = false;
};

namespace {

constexpr std::string_view kKeyFont = "assets/fonts/NotoSans-Bold-keys.ttf";
constexpr std::string_view kPadSet = "gamepad-xbox360";
constexpr std::string_view kPlayStationSet = "gamepad-playstation";
constexpr std::string_view kKeySet = "keyboard";
constexpr std::string_view kHudSet = "hud";
constexpr std::string_view kTouchSet = "touch-controls";
// The touch set's drawing for a key of the edit table; any other is a tap.
constexpr std::array kTouchDrawings{
    std::pair{std::string_view("mouse sword"), std::string_view("sword")},
    std::pair{std::string_view("mouse shield"), std::string_view("shield")},
    std::pair{std::string_view("play target"), std::string_view("target")},
    std::pair{std::string_view("play first_person"), std::string_view("view")},
    std::pair{std::string_view("play map"), std::string_view("map")},
    std::pair{std::string_view("play item_screen"), std::string_view("bag")},
    std::pair{std::string_view("play pause"), std::string_view("bag")},
    std::pair{std::string_view("name b"), std::string_view("back")},
    std::pair{std::string_view("pause l"), std::string_view("direction_left")},
    std::pair{std::string_view("pause r"), std::string_view("direction_right")},
    std::pair{std::string_view("menu up"), std::string_view("direction_up")},
    std::pair{std::string_view("menu down"), std::string_view("direction_down")},
    std::pair{std::string_view("menu left"), std::string_view("direction_left")},
    std::pair{std::string_view("menu right"), std::string_view("direction_right")},
    std::pair{std::string_view("stick up"), std::string_view("direction_up")},
    std::pair{std::string_view("stick down"), std::string_view("direction_down")},
    std::pair{std::string_view("stick left"), std::string_view("direction_left")},
    std::pair{std::string_view("stick right"), std::string_view("direction_right")}};
// Low to high, as note_colours.hpp has them.
constexpr std::array<std::string_view, z3dmods::kNoteColourCount> kNotes{
    "note l", "note r", "note y", "note x", "note a"};
constexpr Colour kOutline{0, 0, 0, 255};
constexpr Colour kCapInk{40, 40, 40, 255};
// What is drawn here is drawn this many times larger and reduced.
constexpr int kSupersample = 4;
constexpr int kTrialSize = 100;
// A dimmed prompt keeps this share of its brightness.
constexpr double kDimmed = 0.45;
// A label's share of its key's cap: its capitals' height, and the most of the width it takes.
constexpr double kLabelHeight = 0.45;
constexpr double kLabelWidth = 0.7;
// A cell of four one-letter keys (WASD, the D-pad's slots) letters them in two rows, for four in a
// row are too small to read: each row's share of the cap's height and the gap between them.
constexpr size_t kFourKeys = 4;
constexpr double kRowHeight = 0.3;
constexpr double kRowGap = 0.06;
// A symbol's share of the cap's height.
constexpr double kSymbol = 0.55;
// A range's dash: how far each half reaches into its cell and its height, as shares of the cell's
// side, and the parts of that side its outline is one of.
constexpr double kDashReach = 0.55;
constexpr double kDashHeight = 0.24;
constexpr int kDashOutline = 20;
constexpr Colour kDashEdge{235, 235, 235, 255};
// A stick pushed one way, or either of two, is the stick with a slim arrow at each such edge. Of
// the icon's side: how much the stick takes, by its arrows; how far one arrow moves it from the
// middle; and an arrow's length, half its width and its outline.
constexpr std::array kStickArrows{StickArrows{.name = "ls_left", .left = true},
                                  StickArrows{.name = "ls_right", .right = true},
                                  StickArrows{.name = "ls_up", .up = true},
                                  StickArrows{.name = "ls_down", .down = true},
                                  StickArrows{.name = "ls_horizontal", .left = true, .right = true},
                                  StickArrows{.name = "ls_vertical", .up = true, .down = true}};
constexpr double kStickBetween = 0.8;
constexpr double kStickBeside = 0.86;
constexpr double kStickShift = 0.07;
constexpr double kArrowLength = 0.2;
constexpr double kArrowHalf = 0.23;
constexpr double kArrowOutline = 0.04;
constexpr Colour kArrowInk{255, 255, 255, 255};
constexpr Colour kArrowEdge{48, 48, 48, 255};
// A chord's held button takes this much of the cell's height, above the pressed one.
constexpr double kHeld = 0.5;

Size larger(Size size) {
  return {size.width * kSupersample, size.height * kSupersample};
}

// A drawing in white and black with its white in `colour`, 0xRRGGBB.
Image inked(Image drawn, uint32_t colour) {
  for (size_t at = 0; at + 3 < drawn.pixels.size(); at += 4) {
    for (size_t channel = 0; channel < 3; ++channel) {
      uint8_t &value = drawn.pixels[at + channel];
      value = static_cast<uint8_t>(value * ((colour >> (16 - 8 * channel)) & 0xFFU) / 255U);
    }
  }
  return drawn;
}

int dimmedValue(int value) {
  return static_cast<int>(value * kDimmed);
}

void letter(Image &layer, const Font &font, Point at, std::u32string_view text, Colour colour,
            int stroke) {
  if (stroke == 0) {
    font.draw(layer, at, text, colour);
  } else {
    font.drawOutlined(layer, at, text, colour, stroke, kOutline);
  }
}

void layCentred(Image &image, const Image &piece) {
  lay(image, piece,
      {(image.size.width - piece.size.width) / 2, (image.size.height - piece.size.height) / 2});
}

std::string_view mouseCap(std::string_view button) {
  if (button == "1") {
    return "mouse_left";
  }
  if (button == "2") {
    return "mouse_middle";
  }
  if (button == "3") {
    return "mouse_right";
  }
  throw std::runtime_error("no cap for the mouse's button " + std::string(button));
}

// The keyboard's backspace legend, a left-pointing tag with a cross cut out.
Image backspaceSymbol(int side) {
  const double big = side * kSupersample;
  Image layer(larger({side, side}), 4);
  drawPolygon(layer,
              std::array{Point{0, 0.5 * big}, Point{0.32 * big, 0.12 * big}, Point{big, 0.12 * big},
                         Point{big, 0.88 * big}, Point{0.32 * big, 0.88 * big}},
              {.fill = kCapInk, .outline = {}});
  const int stroke = std::max(1, side * kSupersample / 9);
  for (const auto &[from, to] : {std::pair(0.3, 0.7), std::pair(0.7, 0.3)}) {
    drawLine(layer, std::array{Point{0.45 * big, from * big}, Point{0.82 * big, to * big}}, {},
             stroke);
  }
  return resize(layer, {side, side}, Filter::Lanczos);
}

// Half of the dash between the first and the last of a range of keys: from the cell's middle to the
// edge at which it meets the other half, dark with a light edge as the D-pad's glyph is, for a
// light page and a dark box alike.
Image dashHalf(Size size, bool starts) {
  const Size large = larger(size);
  const int side = std::min(large.width, large.height);
  const double reach = side * kDashReach;
  const double half = side * kDashHeight / 2;
  const double middle = large.height / 2.0;
  Image layer(large, 4);
  // Past the edge it is cut, so no outline stands where the halves meet.
  const Edges box =
      starts ? Edges{large.width - reach, middle - half, large.width + reach, middle + half}
             : Edges{-reach, middle - half, reach, middle + half};
  drawRectangle(layer, box,
                {.fill = kCapInk, .outline = kDashEdge, .width = std::max(1, side / kDashOutline)});
  return resize(layer, size, Filter::Lanczos);
}

} // namespace

const std::string &firstKey(const json::Value &cell) {
  return json::string(json::array(json::at(cell, "key")).at(0));
}

Image Prompts::shown(PromptDevice device, Size size, const json::Value &cell,
                     const AppKeys &keys) const {
  const bool keyed = cell.find("key") != nullptr;
  if (device == PromptDevice::Touch) {
    return touch(size, cell);
  }
  if (keyed && device == PromptDevice::Keyboard) {
    return key(size, cell, keys);
  }
  return pad(size, cell, device == PromptDevice::PlayStation ? kPlayStationSet : kPadSet);
}

const Image &Prompts::drawing(std::string_view set, std::string_view name) const {
  const std::scoped_lock lock(mutex_);
  const std::string key = std::string(set) + "/" + std::string(name);
  const auto found = drawings_.find(key);
  return found != drawings_.end()
             ? found->second
             : drawings_.emplace(key, readPng(kit_.glyph(set, name))).first->second;
}

Image Prompts::lettering(Size size, std::u32string_view text, Colour colour, int stroke) const {
  const Size large = larger(size);
  stroke *= kSupersample;
  const auto file = kit_.path(kKeyFont);
  const int trialStroke = stroke * kTrialSize / std::max(1, large.height);
  const Edges trial = Font(file, kTrialSize).inkOf(text, Anchor::AscenderLeft, trialStroke);
  const int points =
      static_cast<int>(kTrialSize * std::min(large.width / (trial.right - trial.left),
                                             large.height / (trial.bottom - trial.top)));
  const Font font(file, std::max(1, points));
  const Edges ink = font.inkOf(text, Anchor::AscenderLeft, stroke);
  const Point at{(large.width - (ink.right - ink.left)) / 2 - ink.left,
                 (large.height - (ink.bottom - ink.top)) / 2 - ink.top};
  Image layer(large, 4);
  letter(layer, font, at, text, colour, stroke);
  return resize(layer, size, Filter::Lanczos);
}

Image Prompts::row(Size size, std::u32string_view text, Colour colour, int stroke) const {
  const Size large = larger(size);
  stroke *= kSupersample;
  const double step = static_cast<double>(large.width) / static_cast<double>(text.size());
  for (int points = large.height; points > 0; --points) {
    const Font font(kit_.path(kKeyFont), points);
    std::vector<Edges> inks;
    double width = 0;
    double top = std::numeric_limits<double>::max();
    double bottom = std::numeric_limits<double>::lowest();
    for (const char32_t &character : text) {
      const Edges ink = font.inkOf({&character, 1}, Anchor::AscenderLeft, stroke);
      width = std::max(width, ink.right - ink.left);
      top = std::min(top, ink.top);
      bottom = std::max(bottom, ink.bottom);
      inks.push_back(ink);
    }
    if (width > step || bottom - top > large.height) {
      continue;
    }
    Image layer(large, 4);
    const double y = std::floor((large.height - (bottom - top)) / 2) - top;
    for (size_t index = 0; index < text.size(); ++index) {
      const Edges &ink = inks[index];
      const double left =
          step * static_cast<double>(index) + (step - (ink.right - ink.left)) / 2 - ink.left;
      letter(layer, font, {std::nearbyint(left), y}, text.substr(index, 1), colour, stroke);
    }
    return resize(layer, size, Filter::Lanczos);
  }
  throw std::runtime_error("a row of letters fits its cell at no size");
}

Image Prompts::glyph(Size size, std::string_view set, std::string_view name, bool dimmed) const {
  const int side = std::min(size.width, size.height);
  Image drawn = resize(drawing(set, name), {side, side}, Filter::Lanczos);
  if (dimmed) {
    drawn = withAlpha(mapped(toRgb(drawn), dimmedValue), alphaOf(drawn));
  }
  Image layer(size, 4);
  layCentred(layer, drawn);
  return layer;
}

Image Prompts::stick(Size size, std::string_view set, const StickArrows &arrows) const {
  const int side = std::min(size.width, size.height) * kSupersample;
  const double big = side;
  Image icon({side, side}, 4);
  const auto arrow = [&](double x, double y) {
    // (x, y) is the edge it points to, from the middle; the corners are turned to it.
    const double edge = big * (0.5 - kArrowOutline / 2);
    const double base = edge - big * kArrowLength;
    const double half = big * kArrowHalf;
    const double middle = big / 2;
    const std::array corners{Point{middle + x * edge, middle + y * edge},
                             Point{middle + x * base - y * half, middle + y * base + x * half},
                             Point{middle + x * base + y * half, middle + y * base - x * half}};
    drawPolygon(icon, corners, {.fill = kArrowInk, .outline = {}});
    const int width = std::max(1, whole(big * kArrowOutline));
    drawLine(icon, std::array{corners[0], corners[1], corners[2], corners[0]}, kArrowEdge, width);
  };
  double x = 0;
  double y = 0;
  const auto point = [&](bool shown, double toX, double toY) {
    if (shown) {
      arrow(toX, toY);
      x -= toX;
      y -= toY;
    }
  };
  point(arrows.left, -1, 0);
  point(arrows.right, 1, 0);
  point(arrows.up, 0, -1);
  point(arrows.down, 0, 1);
  const bool beside = x != 0 || y != 0;
  const int across = whole(big * (beside ? kStickBeside : kStickBetween));
  const Image drawn = resize(drawing(set, set == kPlayStationSet ? "stick_l" : "ls"),
                             {across, across}, Filter::Lanczos);
  const int corner = (side - across) / 2;
  lay(icon, drawn, {corner + whole(x * big * kStickShift), corner + whole(y * big * kStickShift)});
  Image layer(size, 4);
  layCentred(layer, resize(icon, {side / kSupersample, side / kSupersample}, Filter::Lanczos));
  return layer;
}

Image Prompts::pad(Size size, const json::Value &cell, std::string_view set) const {
  Image layer(size, 4);
  // One of the touch controls alone.
  if (cell.find("glyph") == nullptr && cell.find("chord") == nullptr) {
    return layer;
  }
  if (const json::Value *chord = cell.find("chord")) {
    const json::Array &names = json::array(*chord);
    const int top = whole(size.height * kHeld);
    // A bumper's pill is half as tall as its cell, so the full-width glyph is cut to its middle.
    const Image held = glyph({size.width, size.width}, set, json::string(names.at(0)));
    const int start = (size.width - top) / 2;
    lay(layer, crop(held, {0, start, size.width, start + top}));
    lay(layer, glyph({size.width, size.height - top}, set, json::string(names.at(1))), {0, top});
    return layer;
  }
  // What the pads name apart: a stick is LS on one, pushed or clicked, and L3 on the other clicked.
  const json::Value *own = set == kPlayStationSet ? cell.find("playstation") : nullptr;
  const json::Value &named = own != nullptr ? *own : json::at(cell, "glyph");
  if (named.array() == nullptr) {
    const auto *arrows =
        std::ranges::find(kStickArrows, std::string_view(json::string(named)), &StickArrows::name);
    if (arrows != kStickArrows.end()) {
      return stick(size, set, *arrows);
    }
    return glyph(size, set, json::string(named), json::boolean(cell, "dimmed", false));
  }
  const Size half{size.width / 2, size.height / 2};
  const std::array<Place, 4> places{{{size.width / 4, 0},
                                     {0, size.height / 4},
                                     {size.width - half.width, size.height / 4},
                                     {size.width / 4, size.height - half.height}}};
  const json::Array &names = json::array(named);
  if (names.size() != places.size()) {
    throw std::runtime_error("a cell of face buttons wants four glyphs");
  }
  for (size_t index = 0; index < places.size(); ++index) {
    lay(layer, glyph(half, set, json::string(names[index])), places[index]);
  }
  return layer;
}

Image Prompts::key(Size size, const json::Value &cell, const AppKeys &keys) const {
  const bool dimmed = json::boolean(cell, "dimmed", false);
  if (const json::Value *dash = cell.find("dash")) {
    return dashHalf(size, json::string(*dash) == "start");
  }
  if (const json::Value *cap = cell.find("cap")) {
    return glyph(size, kKeySet, json::string(*cap), dimmed);
  }
  const json::Array &bindings = json::array(json::at(cell, "key"));
  const std::string &first = json::string(bindings.at(0));
  if (AppKeys::isMouse(first)) {
    return glyph(size, kKeySet, mouseCap(keys.key(first)), dimmed);
  }
  Image layer = glyph(size, kKeySet, "cap", dimmed);
  std::vector<std::u32string> names;
  std::u32string label;
  for (const json::Value &binding : bindings) {
    const std::string &key = keys.key(json::string(binding));
    // The short name keyboards print.
    names.push_back(characters(key == "Escape" ? "Esc" : key));
    label += names.back();
  }
  const auto legend = [dimmed](const Image &drawn) {
    return dimmed ? withAlpha(drawn, mapped(alphaOf(drawn), dimmedValue)) : drawn;
  };
  const int side = std::min(size.width, size.height);
  if (names.size() == kFourKeys && std::ranges::all_of(names, [](const std::u32string &name) {
        return name.size() == 1;
      })) {
    const Size row{whole(side * kLabelWidth), whole(side * kRowHeight)};
    const int gap = whole(side * kRowGap / 2);
    const int left = (size.width - row.width) / 2;
    const std::u32string_view letters = label;
    lay(layer, legend(lettering(row, letters.substr(0, 2), kCapInk, 0)),
        {left, size.height / 2 - row.height - gap});
    lay(layer, legend(lettering(row, letters.substr(2), kCapInk, 0)),
        {left, size.height / 2 + gap});
  } else if (label == U"Backspace") {
    // Its name is too long for a cell.
    layCentred(layer, legend(backspaceSymbol(whole(side * kSymbol))));
  } else {
    layCentred(layer, legend(lettering({whole(side * kLabelWidth), whole(side * kLabelHeight)},
                                       label, kCapInk, 0)));
  }
  return layer;
}

Image Prompts::touch(Size size, const json::Value &cell) const {
  const bool dimmed = json::boolean(cell, "dimmed", false);
  if (const json::Value *named = cell.find("touch")) {
    return glyph(size, kTouchSet, json::string(*named));
  }
  const json::Value *bindings = cell.find("key");
  // A cell without a key is a slot behind the pad's chord.
  if (bindings == nullptr || json::string(json::array(*bindings).at(0)).starts_with("slot")) {
    return glyph(size, kHudSet, "ring", dimmed);
  }
  if (json::array(*bindings).size() > 1) {
    return glyph(size, kTouchSet, "stick", dimmed);
  }
  const std::string &key = json::string(json::array(*bindings).at(0));
  // No button of the touch screen's plays a note, so its colour tells it (note_colours.hpp).
  if (const auto *note = std::ranges::find(kNotes, std::string_view(key)); note != kNotes.end()) {
    return inked(glyph(size, kHudSet, "note", dimmed),
                 z3dmods::kNoteColours[static_cast<size_t>(note - kNotes.begin())]);
  }
  const auto *drawing = std::ranges::find(kTouchDrawings, std::string_view(key),
                                          &std::pair<std::string_view, std::string_view>::first);
  return glyph(size, kTouchSet, drawing != kTouchDrawings.end() ? drawing->second : "tap", dimmed);
}

} // namespace z3d::setup
