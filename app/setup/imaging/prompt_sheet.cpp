#include "imaging/prompt_sheet.hpp"

#include "formats/ctxb.hpp"
#include "formats/pica_texture.hpp"
#include "imaging/channels.hpp"
#include "imaging/font.hpp"
#include "imaging/png.hpp"
#include "imaging/prompts.hpp"
#include "imaging/tables.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace z3d::setup {
namespace {

// The sheet's place in the game's files (patch/<game>/prompts.cpp reads it there).
constexpr const char *kSheetFile = "prompts/sheet.ctxb";
// Pixels to one of the game's: of the sheet the game itself draws, for a picture up to twice the
// 3DS's size, and of the image shown for it, for a prompt in a line of text on a 4K screen.
constexpr int kGameScale = 2;
constexpr int kImageScale = 8;
// Left clear around each drawing, so that no filtering of a cell reaches its neighbour: a pixel, or
// more on a larger sheet.
constexpr int clearAt(int scale) {
  return std::max(1, scale / 4);
}
constexpr Colour kWhite{255, 255, 255, 255};
// A prompt's cells from left to right (tools/z3dmods/prompt_sheet.py, COLUMNS).
constexpr std::array kDevices{PromptDevice::Pad, PromptDevice::Keyboard, PromptDevice::Touch,
                              PromptDevice::PlayStation};

Size scaled(const json::Value &list, int scale) {
  const std::vector<double> sides = numbers(list);
  return {whole(sides.at(0) * scale), whole(sides.at(1) * scale)};
}

Image drawn(const json::Value &document, const Prompts &prompts, const AppKeys &keys, int scale) {
  const int clear = clearAt(scale);
  const int cell = static_cast<int>(json::integer(json::at(document, "cell"))) * scale;
  Image sheet(scaled(json::at(document, "size"), scale), 4);
  const auto put = [&](const json::Value &entry, int across, const Image &prompt) {
    const Size at = scaled(json::at(entry, "at"), scale);
    lay(sheet, prompt, {at.width + across + clear, at.height + clear});
  };
  const Size inside{cell - 2 * clear, cell - 2 * clear};
  for (const json::Value &entry : entries(document, "prompts")) {
    int across = 0;
    for (const PromptDevice device : kDevices) {
      const json::Value *dash = entry.find("dash");
      if (dash != nullptr && device == PromptDevice::Keyboard) {
        // Its half reaches the cell's own edge, where the other half goes on.
        const Size joined{cell - clear, inside.height};
        put(entry, json::string(*dash) == "start" ? across : across - clear,
            prompts.shown(device, joined, entry, keys));
      } else {
        put(entry, across, prompts.shown(device, inside, entry, keys));
      }
      across += cell;
    }
  }
  for (const json::Value &entry : entries(document, "shared")) {
    const Size box = scaled(json::at(entry, "size"), scale);
    const Size size{box.width - 2 * clear, box.height - 2 * clear};
    const json::Value *label = entry.find("label");
    put(entry, 0,
        label != nullptr ? prompts.lettering(size, characters(json::string(*label)), kWhite, scale)
                         : prompts.glyph(size, "hud", json::string(json::at(entry, "art"))));
  }
  return sheet;
}

} // namespace

PromptSheet promptSheet(const Kit &kit, std::string_view game, const AppKeys &keys, bool newHash) {
  const std::string table = "sets/hud/" + std::string(game) + "-prompts.json";
  if (!kit.has(table)) {
    return {};
  }
  const json::Value document = kit.table(table);
  const Prompts prompts(kit);
  const Image own = drawn(document, prompts, keys, kGameScale);
  const Bytes pixels = pica::encodeRgba4(own);
  const Image held = pica::decode(pixels, own.size, pica::kRgba4);
  return {.files = {{kSheetFile, ctxb::single(pixels, own.size, pica::kRgba4)}},
          .images = {{pica::packName(held, pixels, pica::kRgba4, newHash),
                      writePng(drawn(document, prompts, keys, kImageScale))}}};
}

} // namespace z3d::setup
