// A model with one more mesh, and a model of some of another's meshes.
#include "models/cmb_layout.hpp"

#include <set>
#include <algorithm>

namespace z3d::setup::cmb {
namespace {

int textureIn(View material, size_t slot) {
  return read<int16_t>(material, kBinding + slot * kBindingSize);
}

// The shapes' chunk: its header, the shapes' 16-bit offsets and the shapes.
Bytes shapeChunk(View header, const std::vector<size_t> &offsets, View body) {
  Bytes out(header.begin(), header.end());
  for (const size_t offset : offsets) {
    append(out, static_cast<uint16_t>(offset));
  }
  pad(out, 4);
  extend(out, body);
  if (out.size() > 0xFFFF) {
    throw ModelFull("shapes outgrow 16-bit offsets");
  }
  write(out, kChunkSize, static_cast<uint32_t>(out.size()));
  write(out, kChunkCount, static_cast<uint32_t>(offsets.size()));
  return out;
}

// Where the first of `count` shapes starts in their chunk.
size_t firstShape(size_t count) {
  return (kChunkHeader + count * 2 + 3) / 4 * 4;
}

} // namespace

Bytes Model::withMesh(size_t shape, const Bytes &material, const Columns &vertices,
                      const Indices &indices) const {
  if (material.at(kMaterialBlend) == 0) {
    throw std::invalid_argument(
        "an appended mesh draws after the translucent ones; its material must blend");
  }
  const size_t mats = word(layout->materials);
  const size_t matsSize = word(mats + kChunkSize);
  const size_t records = kMaterialRecords + materials.size() * layout->materialSize;
  Bytes newMats;
  extend(newMats, slice(data, mats, records));
  extend(newMats, material);
  extend(newMats, slice(data, mats + records, matsSize - records));
  write(newMats, kChunkSize, static_cast<uint32_t>(newMats.size()));
  write(newMats, kChunkCount, static_cast<uint32_t>(materials.size() + 1));

  const size_t sklm = word(layout->sklm);
  const size_t mshs = sklm + word(sklm + kMeshChunk);
  const size_t shp = sklm + word(sklm + kShapeChunk);
  const size_t entriesSize = kChunkHeader + meshes.size() * layout->meshSize;
  Bytes newMeshes;
  extend(newMeshes, slice(data, mshs, entriesSize));
  // The last mesh's entry again, for what an entry holds besides.
  extend(newMeshes, slice(data, mshs + entriesSize - layout->meshSize, layout->meshSize));
  write(newMeshes, entriesSize, static_cast<uint16_t>(shapes.size()));
  write(newMeshes, entriesSize + 2, static_cast<uint8_t>(materials.size()));
  pad(newMeshes, 4);
  write(newMeshes, kChunkSize, static_cast<uint32_t>(newMeshes.size()));
  write(newMeshes, kChunkCount, static_cast<uint32_t>(meshes.size() + 1));

  // The template's formats: the game draws the ones its own models use. Its starts too: the
  // vertices go past the slices' ends at one index, as withShape puts them.
  const Shape &from = shapes.at(shape);
  const View old = slice(data, from.offset, word(from.offset + kChunkSize));
  Bytes sepd(old.begin(), old.end());
  for (const auto &[slice, values] : vertices) {
    write(sepd, kSepdAttributes + layout->place(slice) * kAttributeSize + kAttributeScale,
          static_cast<float>(scaleHolding(from.attribute(slice), values)));
  }
  const Column &positions = vertices.at(Slice::Position);
  for (size_t axis = 0; axis < 3; ++axis) {
    Sum total;
    for (size_t i = 0; i < positions.size(); ++i) {
      total.add(positions[i][axis]);
    }
    write(sepd, kSepdCentre + axis * sizeof(float),
          static_cast<float>(total.value() / static_cast<double>(positions.size())));
  }
  const size_t oldFirst = firstShape(shapes.size());
  const size_t first = firstShape(shapes.size() + 1);
  Bytes body;
  extend(body, slice(data, shp + oldFirst, word(shp + kChunkSize) - oldFirst));
  std::vector<size_t> offsets;
  offsets.reserve(shapes.size() + 1);
  for (const Shape &each : shapes) {
    offsets.push_back(each.offset - shp - oldFirst + first);
  }
  offsets.push_back(first + body.size());
  extend(body, sepd);

  const Bytes newShapes = shapeChunk(slice(data, shp, kChunkHeader), offsets, body);
  return parse(
             withChunks({{mats, {std::move(newMats), matsSize}},
                         {sklm, {skeletonMeshes(newMeshes, newShapes), word(sklm + kChunkSize)}}}))
      .withShape(shapes.size(), vertices, indices);
}

Bytes Model::alone(std::vector<Part> parts) const {
  std::ranges::stable_sort(parts, {}, &Part::mesh);
  // Each material and texture once: the materials in the parts' order, the textures in the model's.
  std::vector<const Bytes *> records;
  std::vector<size_t> recordOf;
  std::set<size_t> used;
  for (const Part &part : parts) {
    const auto held = std::ranges::find_if(records, [&](const Bytes *record) {
      return *record == part.material;
    });
    recordOf.push_back(static_cast<size_t>(held - records.begin()));
    if (held != records.end()) {
      continue;
    }
    records.push_back(&part.material);
    for (size_t slot = 0; slot < 3; ++slot) {
      if (const int texture = textureIn(part.material, slot); texture >= 0) {
        used.insert(static_cast<size_t>(texture));
      }
    }
  }
  const std::vector<size_t> kept(used.begin(), used.end());

  const size_t mats = word(layout->materials);
  const size_t matsSize = word(mats + kChunkSize);
  const size_t recordsSize = kMaterialRecords + materials.size() * layout->materialSize;
  Bytes newMats;
  extend(newMats, slice(data, mats, kMaterialRecords));
  for (const Bytes *record : records) {
    Bytes rebound = *record;
    for (size_t slot = 0; slot < 3; ++slot) {
      if (const int texture = textureIn(*record, slot); texture >= 0) {
        const auto place = std::ranges::lower_bound(kept, static_cast<size_t>(texture));
        rebound = bound(std::move(rebound), slot, static_cast<int>(place - kept.begin()));
      }
    }
    extend(newMats, rebound);
  }
  extend(newMats, slice(data, mats + recordsSize, matsSize - recordsSize));
  write(newMats, kChunkSize, static_cast<uint32_t>(newMats.size()));
  write(newMats, kChunkCount, static_cast<uint32_t>(records.size()));

  const size_t sklm = word(layout->sklm);
  const size_t mshs = sklm + word(sklm + kMeshChunk);
  const size_t shp = sklm + word(sklm + kShapeChunk);
  Bytes newMeshes;
  extend(newMeshes, slice(data, mshs, kChunkHeader));
  Bytes body;
  std::vector<size_t> offsets;
  uint32_t opaque = 0;
  for (size_t number = 0; number < parts.size(); ++number) {
    const Part &part = parts[number];
    const size_t entry = newMeshes.size();
    extend(newMeshes,
           slice(data, mshs + kChunkHeader + part.mesh * layout->meshSize, layout->meshSize));
    write(newMeshes, entry, static_cast<uint16_t>(number));
    write(newMeshes, entry + 2, static_cast<uint8_t>(recordOf[number]));
    opaque += part.mesh < word(mshs + kMeshesOpaque) ? 1 : 0;

    // The vertices start each slice, at scales that hold them.
    const Shape &from = shapes.at(meshes.at(part.mesh).shape);
    const size_t sepd = body.size();
    offsets.push_back(firstShape(parts.size()) + sepd);
    extend(body, slice(data, from.offset, word(from.offset + kChunkSize)));
    for (size_t i = 0; i < layout->slices.size(); ++i) {
      const size_t at = sepd + kSepdAttributes + i * kAttributeSize;
      write(body, at, uint32_t{0});
      if (const auto given = part.vertices.find(layout->slices[i]); given != part.vertices.end()) {
        write(body, at + kAttributeScale,
              static_cast<float>(scaleHolding(from.attribute(given->first), given->second)));
      }
    }
  }
  pad(newMeshes, 4);
  write(newMeshes, kChunkSize, static_cast<uint32_t>(newMeshes.size()));
  write(newMeshes, kChunkCount, static_cast<uint32_t>(parts.size()));
  write(newMeshes, kMeshesOpaque, opaque);
  const Bytes newShapes = shapeChunk(slice(data, shp, kChunkHeader), offsets, body);

  Bytes out =
      withTextures(kept, {{mats, {std::move(newMats), matsSize}},
                          {sklm, {skeletonMeshes(newMeshes, newShapes), word(sklm + kChunkSize)}}});
  const size_t vatr = setup::read<uint32_t>(out, layout->vatr);
  for (size_t i = 0; i < layout->slices.size(); ++i) {
    write(out, vatr + kVatrTable + i * 8, uint32_t{0});
  }
  write(out, kIndexCount, uint32_t{0});
  for (size_t number = 0; number < parts.size(); ++number) {
    out = parse(std::move(out)).withShape(number, parts[number].vertices, parts[number].indices);
  }
  return out;
}

} // namespace z3d::setup::cmb
