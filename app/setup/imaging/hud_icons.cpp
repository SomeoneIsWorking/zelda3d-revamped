#include "imaging/hud_icons.hpp"

#include "base/work.hpp"
#include "formats/ctxb.hpp"
#include "imaging/channels.hpp"
#include "imaging/compose.hpp"
#include "imaging/filters.hpp"
#include "imaging/png.hpp"
#include "imaging/resize.hpp"
#include "imaging/tables.hpp"

#include <algorithm>
#include <map>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace z3d::setup {
namespace {

// Alpha above this is the pack's ink when telling a cell's art from a neighbour's spill, and how
// far (an odd square, in the pack's pixels) ink reaches to join the ink near it and keep its
// fainter edge.
constexpr int kSpillInk = 8;
constexpr int kSoftEdge = 5;
// Alpha above this is a word's ink.
constexpr int kWordInk = 32;
// An icon's longest side; a HUD button is never drawn larger. And a picture's, which takes a good
// part of the window.
constexpr Size kLargest{256, 256};
constexpr Size kLargestPicture{1024, 1024};
// A picture is solid from this alpha up and clear up to the other: the game paints them for its own
// dark page, which shows through them, and the pack's ink is faint along its pieces' edges.
constexpr int kSolid = 160;
constexpr int kClear = 64;
constexpr std::string_view kLanguage = "{language}";

// The system's numbers of the languages a USA title offers (its CFG module's).
int languageNumber(std::string_view language) {
  static const std::map<std::string_view, int> numbers{{"en", 1}, {"fr", 2}, {"es", 5}};
  return numbers.at(language);
}

Image inked(const Image &image, int above) {
  return mapped(alphaOf(image), [above](int alpha) {
    return alpha > above ? 255 : 0;
  });
}

Bytes iconPng(const Image &icon) {
  return writePng(thumbnail(icon, kLargest, Filter::Lanczos));
}

// Where a cell of `box` in the game's pixels lies in an image `scale` times larger.
Box scaled(Box box, double scale) {
  return {whole(box.left * scale), whole(box.top * scale), whole(box.right * scale),
          whole(box.bottom * scale)};
}

// A sheet of the game's, and the pack's copy when it has one.
struct Sheet {
  Image vanilla;
  Image image;
  // The pack's file name for the sheet; none when the pack has no copy.
  std::optional<std::string> packName;
  // How many of the image's pixels one of the game's is.
  double scale = 1;

  Sheet(const ReadGame &read, const TexturePack *pack, std::string_view name) {
    ctxb::Contents contents = ctxb::image(textureFile(read, name));
    vanilla = std::move(contents.image);
    if (pack != nullptr) {
      if (const auto file = pack->replacement(vanilla, contents.pixels, contents.format)) {
        packName = file->filename().string();
        image = readPng(*file);
        scale = static_cast<double>(image.size.width) / vanilla.size.width;
        return;
      }
    }
    image = vanilla;
  }

  [[nodiscard]] Image cut(Box box) const {
    return crop(image, scaled(box, scale));
  }

  // A cell with only the ink joined to the game's own art in it, and that ink's soft edge.
  [[nodiscard]] Image art(Box box) const {
    Image cell = cut(box);
    if (scale == 1) {
      return cell;
    }
    // The pack's ink, spread over its soft edge; what is found joined is taken out of it.
    Image ink = maxFilter(inked(cell, kSpillInk), kSoftEdge);
    const Image game = alphaOf(crop(vanilla, box));
    Image joined(cell.size, 1);
    std::vector<Place> open;
    const auto join = [&](int x, int y) {
      if (x >= 0 && y >= 0 && x < cell.size.width && y < cell.size.height && *ink.at(x, y) != 0) {
        *ink.at(x, y) = 0;
        *joined.at(x, y) = 255;
        open.push_back({x, y});
      }
    };
    // Each of the game's pixels samples the pack's pixel at its centre.
    const auto sample = [this](int at, int side) {
      return std::min(static_cast<int>((at + 0.5) * scale), side - 1);
    };
    for (int y = 0; y < game.size.height; ++y) {
      for (int x = 0; x < game.size.width; ++x) {
        if (*game.at(x, y) != 0) {
          join(sample(x, cell.size.width), sample(y, cell.size.height));
        }
      }
    }
    while (!open.empty()) {
      const auto [x, y] = open.back();
      open.pop_back();
      join(x - 1, y);
      join(x + 1, y);
      join(x, y - 1);
      join(x, y + 1);
    }
    return composite(cell, Image(cell.size, 4), joined);
  }
};

struct IconGrid {
  Size frame;
  int columns = 1;
  int icons = 0;

  explicit IconGrid(const json::Value &table)
      : columns(static_cast<int>(json::integer(json::at(table, "columns")))),
        icons(static_cast<int>(json::integer(json::at(table, "icons")))) {
    const std::vector<double> size = numbers(json::at(table, "frame"));
    frame = {whole(size.at(0)), whole(size.at(1))};
  }

  [[nodiscard]] Box cell(int icon) const {
    const int left = icon % columns * frame.width;
    const int top = icon / columns * frame.height;
    return {left, top, left + frame.width, top + frame.height};
  }
};

// Left and right exchanged.
Image mirrored(const Image &image) {
  Image out(image.size, image.channels);
  for (int y = 0; y < image.size.height; ++y) {
    for (int x = 0; x < image.size.width; ++x) {
      std::copy_n(image.at(image.size.width - 1 - x, y), image.channels, out.at(x, y));
    }
  }
  return out;
}

// A picture the game puts together from pieces of a sheet.
void makePicture(const Sheet &sheet, const json::Value &table, const PutImage &put) {
  struct Piece {
    Image art;
    Box place;
  };
  std::vector<Piece> pieces;
  Size size;
  for (const json::Value &entry : json::array(json::at(table, "pieces"))) {
    const std::vector<double> at = numbers(entry);
    const int wide = whole(at.at(2));
    const int tall = whole(at.at(3));
    const int left = whole(at.at(0)) + std::min(wide, 0);
    const int top = whole(at.at(1));
    const Image art = sheet.art({left, top, left + std::abs(wide), top + tall});
    const int x = whole(at.at(4));
    const int y = whole(at.at(5));
    const Box place = scaled({x, y, x + std::abs(wide), y + tall}, sheet.scale);
    pieces.push_back({wide < 0 ? mirrored(art) : art, place});
    size = {std::max(size.width, place.right), std::max(size.height, place.bottom)};
  }
  Image picture(size, 4);
  for (const Piece &piece : pieces) {
    paste(picture, piece.art, {piece.place.left, piece.place.top});
  }
  picture = withAlpha(picture, mapped(alphaOf(picture), [](int alpha) {
                        return (alpha - kClear) * 255.0 / (kSolid - kClear);
                      }));
  put(json::string(json::at(table, "name")),
      writePng(thumbnail(picture, kLargestPicture, Filter::Lanczos)));
}

// The items each icon of the sheet shows, by their ids.
std::vector<std::vector<std::string>> itemsOf(const json::Value &table, const IconGrid &grid,
                                              const Symbols &symbols, View code) {
  std::vector<std::vector<std::string>> items(static_cast<size_t>(grid.icons));
  const json::Value *frames = table.find("frames");
  if (frames == nullptr) {
    for (size_t icon = 0; icon < items.size(); ++icon) {
      items[icon].push_back(std::to_string(icon));
    }
    return items;
  }
  const View listed =
      slice(code, symbols.global(json::string(*frames)) - kCodeBase,
            static_cast<size_t>(symbols.define(json::string(json::at(table, "count")))));
  const int64_t none = symbols.define(json::string(json::at(table, "none")));
  for (size_t item = 0; item < listed.size(); ++item) {
    if (listed[item] != none && listed[item] < items.size()) {
      items[listed[item]].push_back(std::to_string(item));
    }
  }
  return items;
}

void makeIcons(Sheet sheet, const PutImage &putSheet, const json::Value &table,
               const Symbols &symbols, View code, const PutImage &putIcon) {
  const IconGrid grid(table);
  const auto items = itemsOf(table, grid, symbols, code);
  // The cells share no pixel, so each is cut and put back while others are.
  forEach(items.size(), [&](size_t index) {
    const Box cell = grid.cell(static_cast<int>(index));
    const Image art = sheet.art(cell);
    if (!items[index].empty()) {
      const Bytes png = iconPng(art);
      for (const std::string &item : items[index]) {
        putIcon(item, png);
      }
    }
    if (sheet.packName) {
      const Box place = scaled(cell, sheet.scale);
      paste(sheet.image, art, {place.left, place.top});
    }
  });
  if (sheet.packName) {
    putSheet(*sheet.packName, writePng(sheet.image));
  }
}

// A word of the sheet: its cell, and the action's number it is drawn for.
struct Word {
  int cell;
  int64_t number;
};

std::vector<Word> wordsOf(const json::Value &table, const Symbols &symbols) {
  const auto define = [&](const json::Value &of, std::string_view key) {
    return symbols.define(json::string(json::at(of, key)));
  };
  std::vector<Word> words;
  const int64_t none = define(table, "none");
  for (int cell = 0; cell < define(table, "count"); ++cell) {
    if (cell != none) {
      words.push_back({cell, cell});
    }
  }
  if (const json::Value *others = table.find("others")) {
    for (const json::Value &run : json::array(*others)) {
      const auto cell = static_cast<int>(json::integer(json::at(run, "cell")));
      for (int i = 0; i < json::integer(json::at(run, "cells")); ++i) {
        words.push_back({cell + i, define(run, "number") + i});
      }
    }
  }
  return words;
}

// Each action word of a language's sheet, its cell cut to the ink's width at the cell's height.
void makeWords(const Sheet &sheet, const json::Value &table, const Symbols &symbols,
               const std::string &prefix, const PutImage &put) {
  const std::vector<double> first = numbers(json::at(table, "first"));
  const std::vector<double> cell = numbers(json::at(table, "cell"));
  const auto rows = static_cast<int>(json::integer(json::at(table, "rows")));
  const std::vector<Word> words = wordsOf(table, symbols);
  forEach(words.size(), [&](size_t index) {
    const Word &word = words[index];
    const int column = word.cell / rows;
    const int left = whole(first.at(0) + column * cell.at(0));
    const int top = whole(first.at(1) + word.cell % rows * cell.at(1));
    // Without the ink of the words around it, which would count as part of its width.
    const Image art = sheet.art({left, top, left + whole(cell[0]), top + whole(cell[1])});
    // Its width where every letter has ink: a speck of the word above can hang into the cell's top.
    const int margin = art.size.height / 6;
    const Image middle = crop(art, {0, margin, art.size.width, art.size.height - margin});
    if (const auto ink = inkBox(inked(middle, kWordInk))) {
      put(prefix + std::to_string(word.number),
          iconPng(crop(art, {ink->left, 0, ink->right, art.size.height})));
    }
  });
}

json::Value hudTable(const Kit &kit, std::string_view game) {
  const std::string file = "patch/" + std::string(game) + "/hud.json";
  return kit.has(file) ? kit.table(file) : json::Value();
}

} // namespace

void hudIcons(const Kit &kit, std::string_view game, const ReadGame &read, const TexturePack *pack,
              View code, const PutImage &icon, const PutImage &sheet) {
  const json::Value tables = hudTable(kit, game);
  if (tables.is_null()) {
    return;
  }
  const Symbols symbols = kit.symbols(game);
  if (const json::Value *art = tables.find("art")) {
    const Sheet pieces(read, pack, json::string(json::at(*art, "sheet")));
    for (const auto &[name, place] : json::object(*art)) {
      if (name != "sheet") {
        const std::vector<double> box = numbers(place);
        icon(name,
             iconPng(pieces.art({whole(box.at(0)), whole(box.at(1)), whole(box.at(0) + box.at(2)),
                                 whole(box.at(1) + box.at(3))})));
      }
    }
  }
  if (const json::Value *pictures = tables.find("picture")) {
    for (const json::Value &picture : json::array(*pictures)) {
      makePicture(Sheet(read, pack, json::string(json::at(picture, "sheet"))), picture, icon);
    }
  }
  if (const json::Value *icons = tables.find("icons")) {
    makeIcons(Sheet(read, pack, json::string(json::at(*icons, "sheet"))), sheet, *icons, symbols,
              code, icon);
  }
  if (const json::Value *words = tables.find("words")) {
    for (const auto &[language, folder] : json::object(json::at(*words, "languages"))) {
      std::string file = json::string(json::at(*words, "sheet"));
      if (const size_t at = file.find(kLanguage); at != std::string::npos) {
        file.replace(at, kLanguage.size(), json::string(folder));
      }
      makeWords(Sheet(read, pack, file), *words, symbols,
                "word_" + std::to_string(languageNumber(language)) + "_", icon);
    }
  }
}

} // namespace z3d::setup
