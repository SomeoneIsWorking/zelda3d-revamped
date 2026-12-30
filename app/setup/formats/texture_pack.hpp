// A texture pack of the player's: which of its images replaces a game texture, found by the name
// Azahar gives the texture.
#pragma once

#include "base/bytes.hpp"
#include "imaging/image.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>

namespace z3d::setup {

// Any thread may ask one pack.
class TexturePack {
public:
  // The pack in `root`, its images anywhere under it.
  explicit TexturePack(std::filesystem::path root);

  [[nodiscard]] const std::filesystem::path &root() const {
    return root_;
  }
  // The pack without its images: only how it names textures. What is drawn with it is drawn from
  // the game's own art, for a pack whose menus are not known.
  [[nodiscard]] TexturePack naming() const {
    TexturePack pack = *this;
    pack.files_.clear();
    return pack;
  }
  // Whether it has any image.
  [[nodiscard]] bool empty() const {
    return files_.empty();
  }
  // Whether the pack names a texture by its bytes and not by its pixels (pica_texture.hpp).
  [[nodiscard]] bool newHash() const {
    return newHash_;
  }
  // The file name this pack gives the replacement of a texture: `data` (its first level), decoded
  // as `image`.
  [[nodiscard]] std::string name(const Image &image, View data, uint32_t format) const;
  // The pack's PNG for that texture; none when the pack has none.
  [[nodiscard]] std::optional<std::filesystem::path> replacement(const Image &image, View data,
                                                                 uint32_t format) const;

private:
  std::filesystem::path root_;
  bool newHash_ = false;
  std::map<std::string, std::filesystem::path> files_;
};

} // namespace z3d::setup
