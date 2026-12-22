#include "formats/texture_pack.hpp"

#include "base/json.hpp"
#include "formats/pica_texture.hpp"

#include <lucent/text.h>

#include <utility>

namespace z3d::setup {

TexturePack::TexturePack(std::filesystem::path root) : root_(std::move(root)) {
  if (const auto config = root_ / "pack.json"; std::filesystem::exists(config)) {
    const json::Value pack = json::load(config);
    newHash_ = json::boolean(json::at(json::at(pack, "options"), "use_new_hash"));
  }
  for (const auto &entry : std::filesystem::recursive_directory_iterator(root_)) {
    const std::string file = lucent::text::utf8(entry.path().filename());
    if (file.starts_with("tex1_") && file.ends_with("_mip0.png")) {
      files_.insert_or_assign(file, entry.path());
    }
  }
}

std::string TexturePack::name(const Image &image, View data, uint32_t format) const {
  return pica::packName(image, data, format, newHash_);
}

std::optional<std::filesystem::path> TexturePack::replacement(const Image &image, View data,
                                                              uint32_t format) const {
  if (!pica::packed(format)) {
    return std::nullopt;
  }
  const auto found = files_.find(name(image, data, format));
  return found == files_.end() ? std::nullopt : std::optional(found->second);
}

} // namespace z3d::setup
