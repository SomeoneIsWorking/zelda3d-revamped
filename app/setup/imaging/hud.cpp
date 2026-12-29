#include "imaging/hud.hpp"

#include "base/file.hpp"
#include "base/work.hpp"
#include "formats/ctxb.hpp"
#include "formats/pica_texture.hpp"
#include "imaging/channels.hpp"
#include "imaging/draw.hpp"
#include "imaging/filters.hpp"
#include "imaging/menu_art.hpp"
#include "imaging/png.hpp"
#include "imaging/prompts.hpp"
#include "imaging/resize.hpp"
#include "imaging/tables.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <functional>
#include <map>
#include <stdexcept>
#include <utility>
#include <vector>
#include <iterator>
#include <cmath>

namespace z3d::setup {
namespace {

// A premultiplied channel difference above this is an edit, not the mod's re-encoding.
constexpr int kEditThreshold = 24;
// Without a texture pack the edits are drawn on the game's own texture at this many times its size.
constexpr int kNoPackScale = 4;
constexpr int kSupersample = 4;
constexpr int kOpaque = 128;
constexpr std::string_view kLanguage = "{language}";

// A menu texture: the vanilla one, the mod's edit of it, and the pack's copy of the vanilla.
struct Texture {
  ctxb::Contents vanilla;
  // As the game holds it, which Azahar may name the replacement by.
  ctxb::Contents modded;
  Image hires;

  [[nodiscard]] int scale() const {
    return hires.size.width / vanilla.image.size.width;
  }
};

Image visible(const Image &image) {
  const Image alpha = alphaOf(image);
  const Image full(image.size, 1, 255);
  return multiply(image, merged({&alpha, &alpha, &alpha, &full}));
}

// Where the mod changed the vanilla texture, as a mask.
Image edited(const Texture &texture) {
  const Image change = difference(visible(texture.modded.image), visible(texture.vanilla.image));
  Image mask(change.size, 1);
  for (size_t at = 0; at < change.pixels.size(); ++at) {
    if (change.pixels[at] > kEditThreshold) {
      mask.pixels[at / 4] = 255;
    }
  }
  return mask;
}

// `values` (RGB) with the `unknown` pixels filled from smaller and smaller copies of the known
// ones.
Image pulled(const Image &values, const Image &unknown) {
  std::vector<Image> levels{withAlpha(values, inverted(unknown))};
  while (std::min(levels.back().size.width, levels.back().size.height) > 1) {
    const Size size = levels.back().size;
    levels.push_back(
        resize(levels.back(), {(size.width + 1) / 2, (size.height + 1) / 2}, Filter::Box));
  }
  Image filled = std::move(levels.back());
  levels.pop_back();
  for (; !levels.empty(); levels.pop_back()) {
    filled = resize(filled, levels.back().size, Filter::Bilinear);
    lay(filled, levels.back());
  }
  return filled;
}

// `image` with the `unknown` pixels filled smoothly from the known ones around them.
Image filledIn(const Image &image, const Image &unknown) {
  const Image alpha = channel(pulled(toRgb(alphaOf(image)), unknown), 0);
  Image out = image;
  paste(out, withAlpha(pulled(toRgb(image), unknown), alpha), {}, unknown);
  return out;
}

Image grown(const Image &mask, int pixels) {
  return maxFilter(mask, 2 * pixels + 1);
}

// The pixels of the letter painted on a plain face: those far from the face's own tone.
Image letterMask(const Image &region) {
  const Image grey = toGrey(region);
  std::vector<uint8_t> tones = grey.pixels;
  const auto face = tones.begin() + static_cast<std::ptrdiff_t>(tones.size() * 3 / 4);
  std::nth_element(tones.begin(), face, tones.end());
  return mapped(grey, [tone = *face](int value) {
    return std::abs(value - tone) > 48 ? 255 : 0;
  });
}

Image yellowMask(const Image &region) {
  const Image hsv = toHsv(toRgb(region));
  Image mask(region.size, 1);
  for (size_t at = 0; at < mask.pixels.size(); ++at) {
    const uint8_t hue = hsv.pixels[at * 3];
    if (hue >= 25 && hue <= 50 && hsv.pixels[at * 3 + 1] > 90 && region.pixels[at * 4 + 3] > 32) {
      mask.pixels[at] = 255;
    }
  }
  return mask;
}

Colour pixelOf(const Image &image, size_t index) {
  Colour colour{};
  std::copy_n(image.pixels.begin() + static_cast<std::ptrdiff_t>(index * 4), 4, colour.begin());
  return colour;
}

// The middle one of the opaque pixels.
Colour dominant(const Image &image) {
  std::vector<Colour> opaque;
  for (size_t at = 0; at < image.pixels.size() / 4; ++at) {
    if (const Colour colour = pixelOf(image, at); colour[3] > kOpaque) {
      opaque.push_back(colour);
    }
  }
  if (opaque.empty()) {
    return {255, 255, 255, 255};
  }
  const auto middle = opaque.begin() + static_cast<std::ptrdiff_t>(opaque.size() / 2);
  std::nth_element(opaque.begin(), middle, opaque.end());
  return *middle;
}

// The letter's ink: its darkest opaque pixel. `mask` has a byte a pixel, 0 beside the letter.
Colour darkest(const Image &image, View mask) {
  const auto light = [](const Colour &colour) {
    return colour[0] + colour[1] + colour[2];
  };
  std::optional<Colour> ink;
  for (size_t at = 0; at < mask.size(); ++at) {
    const Colour colour = pixelOf(image, at);
    if (mask[at] != 0 && colour[3] > kOpaque && (!ink || light(colour) < light(*ink))) {
      ink = colour;
    }
  }
  Colour found = ink.value_or(Colour{});
  found[3] = 255;
  return found;
}

// The +Control Pad's cross as an outline.
Image cross(Size size, Colour colour, int scale) {
  const Size large{size.width * kSupersample, size.height * kSupersample};
  const int stroke = scale * kSupersample;
  const int arm = large.width * 2 / 7;
  const auto half = [](int length) {
    return length / 2;
  };
  const double inset = stroke;
  const double left = half(large.width - arm);
  const double right = half(large.width + arm);
  const double top = half(large.height - arm);
  const double bottom = half(large.height + arm);
  const double farX = large.width - stroke;
  const double farY = large.height - stroke;
  Image layer(large, 4);
  drawPolygon(layer,
              std::array<Point, 12>{{{left, inset},
                                     {right, inset},
                                     {right, top},
                                     {farX, top},
                                     {farX, bottom},
                                     {right, bottom},
                                     {right, farY},
                                     {left, farY},
                                     {left, bottom},
                                     {inset, bottom},
                                     {inset, top},
                                     {left, top}}},
              {.fill = {}, .outline = colour, .width = stroke});
  return resize(layer, size, Filter::Lanczos);
}

// The art under a prompt drawn on a button face: each row of `box` blended between the art just
// left and just right of it.
Image inlayGround(const Image &image, Box box, int scale) {
  const int height = box.size().height;
  Image edges({2, height}, 4);
  const auto edge = [&](int left, int right) {
    return resizeApart(premultiplied(crop(image, {left, box.top, right, box.bottom})), {1, height},
                       Filter::Box);
  };
  paste(edges, edge(std::max(0, box.left - scale), box.left), {0, 0});
  paste(edges, edge(box.right, std::min(image.size.width, box.right + scale)), {1, 0});
  return unmultiplied(resizeApart(edges, box.size(), Filter::Bilinear));
}

// How far around the pixels that differ the words reach: a letter's outline and its soft edge, and
// what two words' letters share where they cross.
constexpr int kWordReach = 3;

// A texture at the scale of another language's pack copy: that copy where the two textures are the
// same, the texture's own pixels enlarged in its words: around the pixels that differ and in
// `words`, for one that starts with the other language's letters.
Image stoodIn(const Image &vanilla, const Image &other, const Image &otherHires,
              const std::vector<Box> &words) {
  if (other.size != vanilla.size) {
    throw std::runtime_error("its stand-in is another size");
  }
  Image out = resize(vanilla, otherHires.size, Filter::Lanczos);
  const Image apart = difference(vanilla, other);
  Image own = channel(apart, 0);
  for (int at = 1; at < apart.channels; ++at) {
    own = lighter(own, channel(apart, at));
  }
  own = grown(mapped(own,
                     [](int value) {
                       return value == 0 ? 0 : 255;
                     }),
              kWordReach);
  for (const Box &word : words) {
    fill(own, word, {255});
  }
  paste(out, otherHires, {}, resize(inverted(own), otherHires.size, Filter::Nearest));
  return out;
}

std::string replaced(std::string path, std::string_view language) {
  if (const size_t at = path.find(kLanguage); at != std::string::npos) {
    path.replace(at, kLanguage.size(), language);
  }
  return path;
}

// What the pack's old art of a cell left outside it, taken off: its artists drew some cells up to a
// game pixel over their edges, which showed as thin lines beside the new prompt. A line out of the
// cell that is still inked a game pixel away is the art beside it and stays.
void clearOverhang(Image &out, const Box &cell, int reach) {
  // Fainter than this is the pack's noise.
  constexpr uint8_t kInk = 8;
  constexpr int kAlpha = 3;
  const auto clearLine = [&](int x, int y, int stepX, int stepY) {
    const int endX = x + stepX * (reach - 1);
    const int endY = y + stepY * (reach - 1);
    if (x < 0 || y < 0 || x >= out.size.width || y >= out.size.height || endX < 0 || endY < 0 ||
        endX >= out.size.width || endY >= out.size.height || out.at(endX, endY)[kAlpha] >= kInk) {
      return;
    }
    for (int i = 0; i < reach; ++i) {
      std::fill_n(out.at(x + stepX * i, y + stepY * i), out.channels, uint8_t{0});
    }
  };
  for (int y = cell.top; y < cell.bottom; ++y) {
    clearLine(cell.left - 1, y, -1, 0);
    clearLine(cell.right, y, 1, 0);
  }
  for (int x = cell.left; x < cell.right; ++x) {
    clearLine(x, cell.top - 1, 0, -1);
    clearLine(x, cell.bottom, 0, 1);
  }
}

// Whether an edit empties its cell before it draws.
bool emptiesCell(const json::Value &edit, std::string_view kind) {
  if (kind == "glyph" || kind == "chord") {
    return !json::boolean(edit, "inlay", false) && !json::boolean(edit, "badge", false);
  }
  return kind == "clear" || kind == "label" || kind == "row" || kind == "art" || kind == "ui" ||
         kind == "dpad";
}

// The place of an edit, in the texture's own pixels.
const json::Value &boxOf(const json::Value &edit, std::string_view kind) {
  const json::Value *boxed = edit.find("box");
  return boxed != nullptr ? *boxed : json::at(edit, kind);
}

// Where a colour of the table's lettering styles is.
Colour styleOf(std::string_view style) {
  if (style == "white") {
    return {255, 255, 255, 255};
  }
  if (style == "yellow") {
    return {255, 255, 0, 255};
  }
  if (style == "green") {
    // A full count's, as the app's HUD draws it (app/src/hud_atlas.cpp).
    return {120, 255, 80, 255};
  }
  throw std::runtime_error("no lettering style " + std::string(style));
}

// What an edit does, which names its value too.
std::string_view kindOf(const json::Value &edit) {
  for (const std::string_view kind : {"keep", "copy", "clear", "label", "row", "relabel", "shell",
                                      "dpad", "glyph", "chord", "art", "ui", "touch"}) {
    if (edit.find(kind) != nullptr) {
      return kind;
    }
  }
  throw std::runtime_error("an edit of a menu texture names nothing to do");
}

// What the edit table's cells show for one device.
struct DeviceCells {
  // Whose prompts its cells show.
  PromptDevice device;
  const AppKeys &keys;
  // The letters of a cell that letters the game's own art, given the pad's.
  std::function<std::string(const json::Value &cell, const std::string &pad)> letters;
};

// Whether a texture's prompt cells name their keys; some but not all is a table's error.
bool keyed(const json::Array &cells) {
  size_t prompts = 0;
  size_t named = 0;
  size_t padOnly = 0;
  bool lettered = false;
  for (const json::Value &cell : cells) {
    if (cell.find("glyph") != nullptr) {
      ++prompts;
      named += cell.find("key") != nullptr ? 1 : 0;
      padOnly += json::boolean(cell, "pad_only", false) ? 1 : 0;
    } else if (cell.find("label") != nullptr || cell.find("relabel") != nullptr) {
      lettered = lettered || cell.find("key") != nullptr;
    }
  }
  if (named != 0 && named + padOnly != prompts) {
    throw std::runtime_error(
        "some of its prompt cells name a key and some are neither keyed nor pad_only");
  }
  return named != 0 || lettered;
}

// Whether a texture shows something else on touch.
bool touched(const json::Array &cells) {
  return keyed(cells) || std::ranges::any_of(cells, [](const json::Value &cell) {
           return cell.find("touch") != nullptr;
         });
}

class Menus {
public:
  Menus(const Kit &kit, std::string_view table, const ReadGame &read,
        const std::optional<std::filesystem::path> &baseRomfs, const TexturePack *pack)
      : prompts_(kit), document_(kit.table("sets/" + std::string(table))), read_(read),
        baseRomfs_(baseRomfs), pack_(pack) {
    for (const auto &[path, cells] : json::object(document_)) {
      if (path == "about" || path == "languages" || path == "stand_in" || path == "words") {
        continue;
      }
      const bool each = path.find(kLanguage) != std::string::npos;
      const json::Array &languages = entries(document_, "languages");
      if (!each || languages.empty()) {
        edits_[replaced(path, "")] = &json::array(cells);
      } else {
        for (const json::Value &language : languages) {
          edits_[replaced(path, json::string(language))] = &json::array(cells);
        }
      }
      const json::Value *others = document_.find("stand_in");
      if (each && others != nullptr) {
        for (const auto &[language, other] : json::object(*others)) {
          standIns_[replaced(path, language)] = {replaced(path, json::string(other)),
                                                 wordsOf(path)};
        }
      }
    }
  }

  // Each texture of the table and its edits.
  [[nodiscard]] const std::map<std::string, const json::Array *> &edits() const {
    return edits_;
  }
  [[nodiscard]] Texture texture(const std::string &path) const;
  // The pack's vanilla copy with the edits made at its scale, its cells as `device` has them.
  [[nodiscard]] Image composed(const Texture &texture, const json::Array &edits,
                               const DeviceCells &device) const;

private:
  [[nodiscard]] std::optional<Image> packCopy(const ctxb::Contents &vanilla) const {
    const auto file = pack_->replacement(vanilla.image, vanilla.pixels, vanilla.format);
    return file ? std::optional(readPng(*file)) : std::nullopt;
  }
  void make(Image &out, const Texture &texture, const json::Value &edit, std::string_view kind,
            Box place, const DeviceCells &device) const;
  [[nodiscard]] Image shell(const json::Value &from, Size cell, Size size, int scale) const;

  Prompts prompts_;
  json::Value document_;
  const ReadGame &read_;
  const std::optional<std::filesystem::path> &baseRomfs_;
  const TexturePack *pack_;
  std::map<std::string, const json::Array *> edits_;
  // The texture of the language that stands in, and the boxes its words take there (stoodIn).
  struct StandIn {
    std::string path;
    std::vector<Box> words;
  };
  // The table's boxes under "words" for a texture, in its own pixels; most have none.
  [[nodiscard]] std::vector<Box> wordsOf(const std::string &path) const {
    std::vector<Box> boxes;
    const json::Value *words = document_.find("words");
    const json::Value *listed = words == nullptr ? nullptr : words->find(path);
    if (listed != nullptr) {
      for (const json::Value &box : json::array(*listed)) {
        const std::vector<double> edges = numbers(box);
        boxes.push_back(
            {whole(edges.at(0)), whole(edges.at(1)), whole(edges.at(2)), whole(edges.at(3))});
      }
    }
    return boxes;
  }

  // By a texture of a language the pack has no copies of.
  std::map<std::string, StandIn> standIns_;
};

Texture Menus::texture(const std::string &path) const {
  Texture texture;
  texture.vanilla = ctxb::image(textureFile(read_, path));
  texture.modded = texture.vanilla;
  if (baseRomfs_ && std::filesystem::exists(*baseRomfs_ / containerOf(path))) {
    const ReadGame base = [this](std::string_view file) {
      return readFile(*baseRomfs_ / file);
    };
    texture.modded = ctxb::image(textureFile(base, path));
  }
  const Image &vanilla = texture.vanilla.image;
  if (texture.modded.format != texture.vanilla.format ||
      texture.modded.image.size != vanilla.size) {
    throw std::runtime_error("the base mod changed the texture's format or size");
  }
  if (pack_ == nullptr) {
    texture.hires =
        resize(vanilla, {vanilla.size.width * kNoPackScale, vanilla.size.height * kNoPackScale},
               Filter::Bicubic);
    return texture;
  }
  std::optional<Image> hires = packCopy(texture.vanilla);
  if (const auto standIn = standIns_.find(path); !hires && standIn != standIns_.end()) {
    const ctxb::Contents other = ctxb::image(textureFile(read_, standIn->second.path));
    if (const auto otherHires = packCopy(other)) {
      hires = stoodIn(vanilla, other.image, *otherHires, standIn->second.words);
    }
  }
  if (!hires) {
    throw std::runtime_error("the texture pack has no copy of the vanilla texture");
  }
  texture.hires = *std::move(hires);
  return texture;
}

// Another texture's button face without the yellow letter on it: `from` names the texture and the
// face's corner, `cell` is its size there.
Image Menus::shell(const json::Value &from, Size cell, Size size, int scale) const {
  const json::Array &named = json::array(from);
  const Texture source = texture(json::string(named.at(0)));
  const int factor = source.scale();
  const int left = static_cast<int>(json::integer(named.at(1))) * factor;
  const int top = static_cast<int>(json::integer(named.at(2))) * factor;
  const Image region = resize(
      crop(source.hires, {left, top, left + cell.width * factor, top + cell.height * factor}), size,
      Filter::Lanczos);
  // The letter's outline is about one vanilla pixel wide.
  return filledIn(region, grown(yellowMask(region), scale));
}

void Menus::make(Image &out, const Texture &texture, const json::Value &edit, std::string_view kind,
                 Box place, const DeviceCells &device) const {
  const int scale = texture.scale();
  const Size size = place.size();
  const Place corner{place.left, place.top};
  // Most cells are emptied and drawn anew.
  const auto draw = [&](const Image &piece) {
    fill(out, place, {});
    lay(out, piece, corner);
  };
  if (kind == "copy") {
    const std::vector<double> from = numbers(json::at(edit, "from"));
    const int left = whole(from.at(0) * scale);
    const int top = whole(from.at(1) * scale);
    Image part = crop(texture.hires, {left, top, left + size.width, top + size.height});
    if (json::boolean(edit, "flip", false)) {
      part = upsideDown(part);
    }
    // Its first pixels are blended into what is there.
    Image fade(size, 1, 255);
    const int rows = whole(json::real(edit, "feather", 0) * scale);
    for (int row = 0; row < rows; ++row) {
      fill(fade, {0, row, size.width, row + 1},
           {static_cast<uint8_t>(255 * (row + 1) / (rows + 1))});
    }
    paste(out, part, corner, fade);
  } else if (kind == "clear") {
    fill(out, place, {});
  } else if (kind == "label") {
    draw(prompts_.lettering(size,
                            characters(device.letters(edit, json::string(json::at(edit, "label")))),
                            styleOf(json::string(json::at(edit, "style"))), scale));
  } else if (kind == "row") {
    draw(prompts_.row(size, characters(json::string(json::at(edit, "row"))),
                      styleOf(json::string(json::at(edit, "style"))), scale));
  } else if (kind == "relabel") {
    const std::string letters = device.letters(edit, json::string(json::at(edit, "relabel")));
    const Image region = crop(texture.hires, place);
    const Image letter = letterMask(region);
    Image blank = filledIn(region, grown(letter, scale / 4));
    // The new lettering is as tall as the old letter and fits the box's width.
    const Box old = inkBox(letter).value_or(Box{0, 0, 0, size.height});
    lay(blank,
        prompts_.lettering({size.width - scale, old.size().height}, characters(letters),
                           darkest(region, letter.pixels), 0),
        {scale / 2, old.top});
    paste(out, blank, corner);
  } else if (kind == "shell") {
    const Box cell =
        scaledBox(edit.find("box") != nullptr ? *edit.find("box") : *edit.find(kind), 1);
    paste(out, shell(json::at(edit, "from"), cell.size(), size, scale), corner);
  } else if (kind == "glyph" || kind == "chord") {
    if (kind == "glyph" && json::boolean(edit, "inlay", false)) {
      paste(out, inlayGround(texture.hires, place, scale), corner);
    } else if (!json::boolean(edit, "badge", false)) {
      fill(out, place, {});
    }
    lay(out, prompts_.shown(device.device, size, edit, device.keys), corner);
  } else if (kind == "touch") {
    lay(out, prompts_.shown(device.device, size, edit, device.keys), corner);
  } else if (kind == "art") {
    draw(prompts_.glyph(size, "hud", json::string(json::at(edit, "art"))));
  } else if (kind == "ui") {
    draw(menuPiece(json::string(json::at(edit, "ui")), size, scale));
  } else if (kind == "dpad") {
    draw(cross(size, dominant(crop(texture.modded.image, scaledBox(json::at(edit, "dpad"), 1))),
               scale));
  }
}

Image Menus::composed(const Texture &texture, const json::Array &edits,
                      const DeviceCells &device) const {
  Image out = texture.hires;
  // Before any is drawn, so that a prompt is not cut by its neighbour's.
  for (const json::Value &edit : edits) {
    if (const std::string_view kind = kindOf(edit); emptiesCell(edit, kind)) {
      clearOverhang(out, scaledBox(boxOf(edit, kind), texture.scale()), texture.scale());
    }
  }
  Image uncovered = edited(texture);
  for (const json::Value &edit : edits) {
    const std::string_view kind = kindOf(edit);
    const json::Value &box = boxOf(edit, kind);
    const std::vector<double> edges = numbers(box);
    drawRectangle(uncovered, {edges.at(0), edges.at(1), edges.at(2) - 1, edges.at(3) - 1},
                  {.fill = Colour{}, .outline = {}});
    make(out, texture, edit, kind, scaledBox(box, texture.scale()), device);
  }
  if (const auto stray = inkBox(uncovered)) {
    throw std::runtime_error("the base mod edited " + std::to_string(stray->left) + ", " +
                             std::to_string(stray->top) + " to " + std::to_string(stray->right) +
                             ", " + std::to_string(stray->bottom) +
                             " of this texture, which its edit table does not cover");
  }
  return out;
}

} // namespace

void menuImages(const Kit &kit, std::string_view table, const ReadGame &read,
                const std::optional<std::filesystem::path> &baseRomfs, const TexturePack *pack,
                const AppKeys &keys, const PutMenus &put, size_t atOnce) {
  const auto keyLetters = [&keys](const json::Value &cell, const std::string &letters) {
    return cell.find("key") != nullptr ? keys.key(firstKey(cell)) : letters;
  };
  const DeviceCells pad{.device = PromptDevice::Pad,
                        .keys = keys,
                        .letters = [](const json::Value &, const std::string &letters) {
                          return letters;
                        }};
  const DeviceCells keyboard{.device = PromptDevice::Keyboard, .keys = keys, .letters = keyLetters};
  const DeviceCells touch{.device = PromptDevice::Touch, .keys = keys, .letters = keyLetters};
  const Menus menus(kit, table, read, baseRomfs, pack);
  const auto make = [&](const std::string &path, const json::Array &edits) {
    try {
      const Texture texture = menus.texture(path);
      const ctxb::Contents &named = texture.modded;
      const std::string name = pica::packName(named.image, named.pixels, named.format,
                                              pack != nullptr && pack->newHash());
      put.pad(name, writePng(menus.composed(texture, edits, pad)));
      if (keyed(edits)) {
        put.keyboard(name, writePng(menus.composed(texture, edits, keyboard)));
      }
      if (touched(edits)) {
        put.touch(name, writePng(menus.composed(texture, edits, touch)));
      }
    } catch (const std::exception &error) {
      throw std::runtime_error(path + ": " + error.what());
    }
  };
  std::atomic<size_t> next = 0;
  forEach(std::min(atOnce, menus.edits().size()), [&](size_t) {
    for (size_t index = next++; index < menus.edits().size(); index = next++) {
      const auto &[path, edits] =
          *std::next(menus.edits().begin(), static_cast<std::ptrdiff_t>(index));
      make(path, *edits);
    }
  });
}

} // namespace z3d::setup
