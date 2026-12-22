// What the setup takes from us, beside the player's files: a folder the app carries, written by
// tools/z3dmods/kit.py. Its files keep their paths in the repository, with each .toml table as
// .json: sets/..., patch/<game>/hud.json; prebuilt/<game>/ holds the patch as built and the
// decomp's names, prebuilt/glyphs/<set>/ each SVG drawn as a PNG, assets/ port-assets' fonts.
#pragma once

#include "base/json.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace z3d::setup {

// Where the games' code is loaded: a symbol's address less this is its place in the code.
inline constexpr uint32_t kCodeBase = 0x00100000;

// The decomp's names of one game's exact build. A name it lacks throws.
class Symbols {
public:
  explicit Symbols(const std::filesystem::path &path);
  [[nodiscard]] uint32_t function(std::string_view name) const;
  [[nodiscard]] uint32_t global(std::string_view name) const;
  // "Struct.field"
  [[nodiscard]] uint32_t offset(std::string_view name) const;
  [[nodiscard]] uint32_t size(std::string_view name) const;
  // A #define's or an enumerator's value.
  [[nodiscard]] int64_t define(std::string_view name) const;

private:
  using Table = std::map<std::string, int64_t, std::less<>>;
  Table functions_;
  Table globals_;
  Table offsets_;
  Table sizes_;
  Table defines_;
};

class Kit {
public:
  explicit Kit(std::filesystem::path folder) : folder_(std::move(folder)) {
  }
  [[nodiscard]] std::filesystem::path path(std::string_view file) const {
    return folder_ / file;
  }
  [[nodiscard]] bool has(std::string_view file) const {
    return std::filesystem::exists(path(file));
  }
  [[nodiscard]] json::Value table(std::string_view file) const {
    return json::load(path(file));
  }
  [[nodiscard]] Symbols symbols(std::string_view game) const;
  // The drawing of `name`.svg of a glyph set; throws when there is none.
  [[nodiscard]] std::filesystem::path glyph(std::string_view set, std::string_view name) const;

private:
  std::filesystem::path folder_;
};

} // namespace z3d::setup
