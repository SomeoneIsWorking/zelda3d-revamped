// A model with whole chunks changed: its textures and its list of meshes.
#include "base/present.hpp"
#include "models/cmb_layout.hpp"

#include <set>
#include <string_view>
#include <algorithm>

namespace z3d::setup::cmb {
namespace {

constexpr std::string_view kOwnImage = "image of a texture the model holds";

// Of a texture's entry in the table: its data's size, its mip levels, its sides (u16 each) and
// where its data starts.
constexpr size_t kLevels = 0x04;
constexpr size_t kSides = 0x08;
constexpr size_t kOffset = 0x10;
constexpr size_t kTextureAlign = 0x80;

} // namespace

Bytes Model::withChunks(const std::map<size_t, Replaced> &replaced) const {
  std::set<size_t> starts;
  for (size_t at = kFirstChunk; at <= layout->textureData; at += 4) {
    if (word(at) != 0) {
      starts.insert(word(at));
    }
  }
  const size_t size = word(kChunkSize);
  Bytes out(data.begin(), data.begin() + static_cast<std::ptrdiff_t>(*starts.begin()));
  std::map<size_t, size_t> moved;
  for (auto next = starts.begin(); next != starts.end();) {
    const size_t start = *next++;
    const size_t end = next != starts.end() ? *next : size;
    pad(out, start % kChunkAlign == 0 ? kChunkAlign : 4);
    moved[start] = out.size();
    size_t kept = start;
    if (const auto found = replaced.find(start); found != replaced.end()) {
      extend(out, found->second.chunk);
      kept += found->second.old;
    }
    if (kept < end) {
      extend(out, slice(data, kept, end - kept));
    }
  }
  for (size_t at = kFirstChunk; at <= layout->textureData; at += 4) {
    if (word(at) != 0) {
      write(out, at, static_cast<uint32_t>(moved.at(word(at))));
    }
  }
  write(out, kChunkSize, static_cast<uint32_t>(out.size()));
  return out;
}

Bytes Model::skeletonMeshes(const Bytes &meshes, View shapes) const {
  const View header = slice(data, word(layout->sklm), kChunkHeader);
  Bytes out(header.begin(), header.end());
  write(out, kChunkSize, static_cast<uint32_t>(kChunkHeader + meshes.size() + shapes.size()));
  write(out, kMeshChunk, static_cast<uint32_t>(kChunkHeader));
  write(out, kShapeChunk, static_cast<uint32_t>(kChunkHeader + meshes.size()));
  extend(out, meshes);
  extend(out, shapes);
  return out;
}

Bytes Model::withoutMesh(size_t mesh) const {
  const size_t sklm = word(layout->sklm);
  const size_t mshs = sklm + word(sklm + kMeshChunk);
  const size_t shp = sklm + word(sklm + kShapeChunk);
  const uint32_t opaque = word(mshs + kMeshesOpaque);
  if (mesh >= meshes.size()) {
    throw std::out_of_range("a mesh the model has not");
  }
  const size_t size = layout->meshSize;
  Bytes kept;
  extend(kept, slice(data, mshs, kChunkHeader + mesh * size));
  extend(kept,
         slice(data, mshs + kChunkHeader + (mesh + 1) * size, (meshes.size() - mesh - 1) * size));
  pad(kept, 4);
  write(kept, kChunkSize, static_cast<uint32_t>(kept.size()));
  write(kept, kChunkCount, static_cast<uint32_t>(meshes.size() - 1));
  write(kept, kMeshesOpaque, opaque - (mesh < opaque ? 1U : 0U));
  return withChunks({{sklm,
                      {skeletonMeshes(kept, slice(data, shp, word(shp + kChunkSize))),
                       word(sklm + kChunkSize)}}});
}

Bytes Model::withImage(size_t index, Size size, int levels, View pixels) const {
  const size_t table = word(layout->textures);
  const size_t pixelChunk = word(layout->textureData);
  if (pixelChunk == 0) {
    throw TexturesOutside("the model's textures live outside it");
  }
  const View old = slice(data, table, word(table + kChunkSize));
  Bytes entries(old.begin(), old.end());
  Bytes images;
  for (size_t number = 0; number < textures.size(); ++number) {
    const size_t entry = kTextureEntries + number * kTextureEntry;
    View image = present(textureData(textures[number]), kOwnImage);
    pad(images, kTextureAlign);
    if (number == index) {
      image = pixels;
      write(entries, entry, static_cast<uint32_t>(pixels.size()));
      write(entries, entry + kLevels, static_cast<uint16_t>(levels));
      write(entries, entry + kSides, static_cast<uint16_t>(size.width));
      write(entries, entry + kSides + 2, static_cast<uint16_t>(size.height));
    }
    write(entries, entry + kOffset, static_cast<uint32_t>(images.size()));
    extend(images, image);
  }
  return withChunks({{table, {std::move(entries), word(table + kChunkSize)}},
                     {pixelChunk, {std::move(images), word(kChunkSize) - pixelChunk}}});
}

Bytes Model::withPixels(size_t index, View pixels) const {
  const Texture &texture = textures.at(index);
  if (word(layout->textureData) == 0) {
    throw TexturesOutside(texture.name + ": the model's textures live outside it");
  }
  if (pixels.size() != texture.size) {
    throw std::invalid_argument(texture.name + ": " + std::to_string(pixels.size()) +
                                " bytes for a texture of " + std::to_string(texture.size));
  }
  Bytes out = data;
  std::ranges::copy(pixels, out.begin() + word(layout->textureData) + texture.offset);
  return out;
}

std::pair<Bytes, size_t> Model::withTexture(const Model &source, size_t index) const {
  const Texture &texture = source.textures.at(index);
  const auto pixels = source.textureData(texture);
  if (!pixels || word(layout->textureData) == 0) {
    throw TexturesOutside(texture.name + ": a model whose textures live outside it");
  }
  for (size_t at = 0; at < textures.size(); ++at) {
    const Texture &held = textures[at];
    if (held.name == texture.name && held.format == texture.format && held.width == texture.width &&
        held.height == texture.height &&
        std::ranges::equal(present(textureData(held), kOwnImage), *pixels)) {
      return {data, at};
    }
  }
  const size_t table = word(layout->textures);
  const size_t tableSize = word(table + kChunkSize);
  const size_t count = textures.size();
  const size_t entriesSize = kTextureEntries + count * kTextureEntry;
  const size_t pixelChunk = word(layout->textureData);
  const size_t held = word(kChunkSize) - pixelChunk;

  Bytes images;
  extend(images, slice(data, pixelChunk, held));
  pad(images, kTextureAlign);
  Bytes entries;
  extend(entries, slice(data, table, entriesSize));
  extend(entries,
         slice(source.data,
               source.word(source.layout->textures) + kTextureEntries + index * kTextureEntry,
               kTextureEntry));
  write(entries, entriesSize + kOffset, static_cast<uint32_t>(images.size()));
  extend(entries, slice(data, table + entriesSize, tableSize - entriesSize));
  write(entries, kChunkSize, static_cast<uint32_t>(entries.size()));
  write(entries, kChunkCount, static_cast<uint32_t>(count + 1));
  extend(images, *pixels);
  return {withChunks(
              {{table, {std::move(entries), tableSize}}, {pixelChunk, {std::move(images), held}}}),
          count};
}

Bytes Model::withTextures(const std::vector<size_t> &kept,
                          std::map<size_t, Replaced> replaced) const {
  const size_t table = word(layout->textures);
  const size_t tableSize = word(table + kChunkSize);
  const size_t pixelChunk = word(layout->textureData);
  Bytes entries;
  Bytes images;
  extend(entries, slice(data, table, kTextureEntries));
  for (const size_t index : kept) {
    const size_t entry = entries.size();
    extend(entries, slice(data, table + kTextureEntries + index * kTextureEntry, kTextureEntry));
    if (pixelChunk != 0) {
      pad(images, kTextureAlign);
      write(entries, entry + kOffset, static_cast<uint32_t>(images.size()));
      extend(images, present(textureData(textures[index]), kOwnImage));
    }
  }
  const size_t entriesSize = kTextureEntries + textures.size() * kTextureEntry;
  extend(entries, slice(data, table + entriesSize, tableSize - entriesSize));
  write(entries, kChunkSize, static_cast<uint32_t>(entries.size()));
  write(entries, kChunkCount, static_cast<uint32_t>(kept.size()));
  replaced[table] = {std::move(entries), tableSize};
  if (pixelChunk != 0) {
    replaced[pixelChunk] = {std::move(images), word(kChunkSize) - pixelChunk};
  }
  return withChunks(replaced);
}

} // namespace z3d::setup::cmb
