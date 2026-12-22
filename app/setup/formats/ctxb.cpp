#include "formats/ctxb.hpp"

#include "formats/pica_texture.hpp"
#include "formats/texture_table.hpp"

namespace z3d::setup::ctxb {
namespace {

constexpr std::array<uint8_t, 4> kMagic{'c', 't', 'x', 'b'};
constexpr size_t kTable = 0x10;
constexpr size_t kData = 0x14;

} // namespace

Contents image(View data) {
  if (read<std::array<uint8_t, 4>>(data, 0) != kMagic) {
    throw std::runtime_error("not a CTXB bundle");
  }
  const auto textures = textureTable(data, read<uint32_t>(data, kTable));
  if (textures.size() != 1) {
    throw std::runtime_error("a CTXB bundle with " + std::to_string(textures.size()) + " textures");
  }
  const Texture &texture = textures.front();
  const View pixels =
      slice(data, size_t{read<uint32_t>(data, kData)} + texture.offset, texture.size);
  return {pica::decode(pixels, {texture.width, texture.height}, texture.format), texture.format,
          Bytes(pixels.begin(), pixels.end())};
}

Bytes single(View pixels, Size size, uint32_t format) {
  constexpr uint32_t table = 0x18;
  constexpr uint32_t header = table + kTextureEntries + kTextureEntry;
  const auto count = static_cast<uint32_t>(pixels.size());
  Bytes out;
  append(out, kMagic);
  append(out, std::array<uint32_t, 5>{header + count, 1, 0, table, header});
  append(out, std::array<char, 4>{'t', 'e', 'x', ' '});
  append(out, std::array<uint32_t, 4>{header - table, 1, count, 0x00010001});
  append(out, std::array<uint16_t, 2>{static_cast<uint16_t>(size.width),
                                      static_cast<uint16_t>(size.height)});
  append(out, format);
  out.resize(header);
  out.insert(out.end(), pixels.begin(), pixels.end());
  return out;
}

} // namespace z3d::setup::ctxb
