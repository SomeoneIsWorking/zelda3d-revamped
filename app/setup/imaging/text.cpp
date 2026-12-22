#include "imaging/text.hpp"

#include "formats/ctxb.hpp"
#include "formats/gmsg.hpp"
#include "formats/gzf.hpp"
#include "formats/pica_texture.hpp"
#include "formats/qbf.hpp"
#include "formats/qm.hpp"
#include "imaging/channels.hpp"
#include "imaging/message_edits.hpp"
#include "imaging/outlined_font.hpp"
#include "imaging/png.hpp"
#include "imaging/resize.hpp"
#include "imaging/text_font.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <stdexcept>
#include <utility>

namespace z3d::setup {
namespace {

// What a part of a message leaves out (MenuText::messages). GMSG's (decomp/mm3d docs/message.md):
// colour, instant text and the box's end. QM's (decomp/oot3d docs/message.md): the end, its line
// indent, instant text on and off, the box's wait, the item's icon, unskippable, colour and the
// centred line.
constexpr std::array<uint8_t, 4> kGmsgDropped{0x3A, 0x37, 0x2C, 0x00};
constexpr std::array<uint8_t, 9> kQmDropped{0x00, 0x02, 0x04, 0x05, 0x06, 0x0F, 0x19, 0x1D, 0x1E};
constexpr std::string_view kEnd = "{00}";

// An outline font a table names: its file, weight and the scale of the pack's images.
struct Outline {
  std::filesystem::path file;
  std::optional<int> weight;
  int scale = 1;
};

Outline outlineOf(const Kit &kit, const json::Value &entry) {
  Outline outline{.file = kit.path("sets/fonts/" + json::string(json::at(entry, "outline"))),
                  .weight = {},
                  .scale = static_cast<int>(json::integer(json::at(entry, "scale")))};
  if (const json::Value *weight = entry.find("weight")) {
    outline.weight = static_cast<int>(json::integer(*weight));
  }
  return outline;
}

// A 4-bit alpha texture as the game's decodes: black under the glyphs' coverage.
Image black(const Image &alpha) {
  return withAlpha(Image(alpha.size, 3), alpha);
}

Image white(const Image &alpha) {
  return withAlpha(Image(alpha.size, 3, 255), alpha);
}

// The pack's image `large` of a 4-bit alpha texture.
void addAlphaTexture(Files &images, const Image &alpha, const Image &large, bool newHash) {
  images[pica::packName(black(alpha), pica::encodeA4(alpha), pica::kA4, newHash)] =
      writePng(black(large));
}

struct DrawnFont {
  DrawnGlyphs small;
  std::map<uint32_t, Image> large;
};

// Every glyph of the bitmap font with an advance, drawn from the outline; the others' own cells
// enlarged, and those of characters the outline font lacks.
DrawnFont drawFont(const Outline &outline, const DrawnGlyphs &cells) {
  const FittedFont fitted(outline.file, outline.weight, cells, outline.scale);
  DrawnFont drawn;
  for (const auto &[code, cell] : cells) {
    auto glyph = cell.advance != 0 ? fitted.draw(code) : std::nullopt;
    if (glyph) {
      drawn.small.emplace(code, std::move(glyph->drawn));
      drawn.large.emplace(code, std::move(glyph->large));
    } else {
      const Size size = cell.cell.size;
      drawn.large.emplace(code, resize(cell.cell,
                                       {size.width * outline.scale, size.height * outline.scale},
                                       Filter::Bicubic));
    }
  }
  return drawn;
}

void drawQbf(GameText &made, const std::string &path, View data, const Outline &outline,
             const std::string *menuSheet, bool newHash) {
  const qbf::Font font = qbf::Font::parse(data);
  DrawnGlyphs cells;
  for (const qbf::Glyph &glyph : font.glyphs) {
    if (glyph.cell < font.cells.size()) {
      cells[glyph.code] = {glyph.left, glyph.advance, font.cells[glyph.cell]};
    }
  }
  const DrawnFont drawn = drawFont(outline, cells);
  const qbf::Font redrawn = font.redrawn(drawn.small);
  std::vector<Image> large(
      font.cells.size(),
      Image({font.cell.width * outline.scale, font.cell.height * outline.scale}, 1));
  for (const qbf::Glyph &glyph : font.glyphs) {
    if (const auto cell = drawn.large.find(glyph.code); cell != drawn.large.end()) {
      large[glyph.cell] = cell->second;
    }
  }
  const Image texture = qbf::staticTexture(redrawn);
  const Image largeTexture = qbf::staticTexture(redrawn, large);
  addAlphaTexture(made.images, texture, largeTexture, newHash);
  made.files[path] = redrawn.build();
  if (menuSheet != nullptr) {
    const Bytes pixels = pica::encodeRgba4(white(texture));
    made.files[*menuSheet] = ctxb::single(pixels, texture.size, pica::kRgba4);
    made.images[pica::packName(pica::decode(pixels, texture.size, pica::kRgba4), pixels,
                               pica::kRgba4, newHash)] = writePng(white(largeTexture));
  }
}

void drawGzf(GameText &made, const std::string &path, View data, const Outline &outline,
             bool newHash) {
  const gzf::Font font = gzf::Font::parse(data);
  DrawnGlyphs cells;
  for (const gzf::Glyph &glyph : font.glyphs) {
    cells[glyph.code] = {glyph.left, glyph.advance, font.cell(glyph)};
  }
  const DrawnFont drawn = drawFont(outline, cells);
  const gzf::Font redrawn = font.redrawn(drawn.small);
  std::vector<Image> sheets;
  sheets.reserve(font.sheets.size());
  for (const Image &sheet : font.sheets) {
    sheets.emplace_back(Size{sheet.size.width * outline.scale, sheet.size.height * outline.scale},
                        1);
  }
  for (const gzf::Glyph &glyph : font.glyphs) {
    const Box box = font.box(glyph, outline.scale);
    paste(sheets.at(glyph.sheet), drawn.large.at(glyph.code), {box.left, box.top});
  }
  for (size_t index = 0; index < sheets.size(); ++index) {
    addAlphaTexture(made.images, redrawn.sheets[index], sheets[index], newHash);
  }
  made.files[path] = redrawn.build();
}

void drawOutlined(GameText &made, View data, const Outline &outline, bool newHash) {
  const qbf::Font font = qbf::Font::parse(data);
  const Image game = qbf::staticTexture(font);
  const Image large =
      qbf::staticTexture(font, outlinedCells(font, outline.file, outline.weight, outline.scale));
  made.images[pica::packName(toRgba(game), pica::encodeIa4(game), pica::kIa4, newHash)] =
      writePng(toRgba(large));
}

// The text with the edits for its message made; none when they change nothing.
std::optional<Bytes> reworded(MessageEdits &edits, uint32_t number, const Bytes &text,
                              const std::string &markup, Bytes (*fromMarkup)(std::string_view)) {
  const std::string edited = edits.apply(number, markup);
  if (edited == markup) {
    return std::nullopt;
  }
  if (fromMarkup(markup) != text) {
    throw std::runtime_error("message " + std::to_string(number) +
                             " does not read back from its markup");
  }
  return fromMarkup(edited);
}

// The entry whose bytes after its number ours copy.
template <typename Message>
const Message &entryLike(const std::vector<Message> &entries, uint32_t number) {
  const auto found = std::ranges::find(entries, number, &Message::number);
  if (found == entries.end()) {
    throw std::runtime_error("the file has no message " + std::to_string(number));
  }
  return *found;
}

// The game finds a message by a binary search of the numbers, so they rise.
template <typename Message> void checkPast(const std::vector<Message> &entries, uint32_t number) {
  if (std::ranges::any_of(entries, [number](const Message &entry) {
        return entry.number >= number;
      })) {
    throw std::runtime_error("the file already has a message from " + std::to_string(number) +
                             " on");
  }
}

// `menuLanguage` is empty where our menus' messages are not added.
Bytes rewordQm(View data, int language, MessageEdits &edits, const MenuText &menus,
               const std::string &menuLanguage) {
  qm::Messages messages = qm::Messages::parse(data);
  Markups markups;
  for (const qm::Message &message : messages.entries) {
    if (const auto text = message.texts.find(language); text != message.texts.end()) {
      markups.emplace(message.number, qm::toMarkup(text->second));
    }
  }
  // Ours are read from the game's own messages before the edits, as the menus show them.
  const Markups ours =
      menuLanguage.empty() ? Markups() : menus.messages(menuLanguage, markups, kQmDropped);
  for (qm::Message &message : messages.entries) {
    const auto text = message.texts.find(language);
    if (text == message.texts.end()) {
      continue;
    }
    if (auto edited = reworded(edits, message.number, text->second, markups.at(message.number),
                               qm::fromMarkup)) {
      text->second = *std::move(edited);
    }
  }
  if (!ours.empty()) {
    const auto words = entryLike(messages.entries, menus.like()).words;
    for (const auto &[number, markup] : ours) {
      // A number another language added already gets this language's text.
      auto held = std::ranges::find(messages.entries, number, &qm::Message::number);
      if (held == messages.entries.end()) {
        checkPast(messages.entries, number);
        held = messages.entries.insert(held, {.number = number, .words = words, .texts = {}});
      }
      held->texts[language] = qm::fromMarkup(markup + std::string(kEnd));
    }
  }
  return messages.build();
}

// The messages that read; some of the game's own do not.
std::map<size_t, std::string> readable(const gmsg::Messages &messages) {
  std::map<size_t, std::string> out;
  for (size_t index = 0; index < messages.entries.size(); ++index) {
    try {
      out.emplace(index, gmsg::toMarkup(messages.entries[index].text));
    } catch (const std::runtime_error &) {
      continue;
    }
  }
  return out;
}

Bytes rewordGmsg(View data, MessageEdits &edits, const MenuText &menus,
                 const std::string &menuLanguage) {
  gmsg::Messages messages = gmsg::Messages::parse(data);
  for (const auto &[index, markup] : readable(messages)) {
    gmsg::Message &message = messages.entries[index];
    if (auto edited = reworded(edits, message.number, message.text, markup, gmsg::fromMarkup)) {
      message.text = *std::move(edited);
    }
  }
  if (!menuLanguage.empty()) {
    Markups markups;
    for (const auto &[index, markup] : readable(messages)) {
      markups.emplace(messages.entries[index].number, markup);
    }
    const Markups ours = menus.messages(menuLanguage, markups, kGmsgDropped);
    checkPast(messages.entries, ours.begin()->first);
    const auto rest = entryLike(messages.entries, menus.like()).rest;
    for (const auto &[number, markup] : ours) {
      messages.entries.push_back({.number = static_cast<uint16_t>(number),
                                  .rest = rest,
                                  .text = gmsg::fromMarkup(markup + std::string(kEnd))});
    }
  }
  return messages.build();
}

} // namespace

GameText makeText(const Kit &kit, std::string_view table, const ReadGame &read,
                  const MenuText &menus, bool newHash) {
  const std::filesystem::path place = std::filesystem::path("sets") / table;
  const json::Value document = kit.table(place.generic_string());
  GameText made;
  if (const json::Value *font = document.find("font")) {
    const std::string &path = json::string(json::at(*font, "file"));
    const json::Value *sheet = document.find("menu_sheet");
    if (path.ends_with(".qbf")) {
      drawQbf(made, path, read(path), outlineOf(kit, *font),
              sheet == nullptr ? nullptr : &json::string(*sheet), newHash);
    } else if (path.ends_with(".gzf") && sheet == nullptr) {
      drawGzf(made, path, read(path), outlineOf(kit, *font), newHash);
    } else {
      throw std::runtime_error(path + ": a font is a .qbf or a .gzf, the menu sheet a .qbf's");
    }
  }
  if (const json::Value *fonts = document.find("outlined_fonts")) {
    for (const json::Value &font : json::array(*fonts)) {
      drawOutlined(made, read(json::string(json::at(font, "file"))), outlineOf(kit, font), newHash);
    }
  }
  if (const json::Value *files = document.find("messages")) {
    for (const json::Value &messages : json::array(*files)) {
      const std::string &path = json::string(json::at(messages, "file"));
      const std::string &edited = json::string(json::at(messages, "edits"));
      const auto before = made.files.find(path);
      const Bytes data = before == made.files.end() ? read(path) : before->second;
      try {
        MessageEdits edits(
            json::at(kit.table((place.parent_path() / edited).generic_string()), "edits"));
        const bool qm = path.ends_with(".qm");
        const std::string language =
            menus.empty() ? "" : json::string(messages, qm ? "menu_language" : "language", "");
        made.files[path] =
            qm ? rewordQm(data, static_cast<int>(json::integer(json::at(messages, "language"))),
                          edits, menus, language)
               : rewordGmsg(data, edits, menus, language);
        edits.check();
      } catch (const std::exception &error) {
        throw std::runtime_error(edited + ": " + error.what());
      }
    }
  }
  return made;
}

} // namespace z3d::setup
