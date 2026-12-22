#include "base/kit.hpp"

#include <stdexcept>

namespace z3d::setup {
namespace {

template <typename Table>
int64_t lookUp(const Table &table, std::string_view kind, std::string_view name) {
  const auto found = table.find(name);
  if (found == table.end()) {
    throw std::runtime_error("no " + std::string(kind) + " " + std::string(name) +
                             " in the decomp");
  }
  return found->second;
}

} // namespace

Symbols::Symbols(const std::filesystem::path &path) {
  const json::Value names = json::load(path);
  const auto read = [&](std::string_view key, Table &table) {
    for (const auto &[name, value] : json::object(json::at(names, key))) {
      table.emplace(name, json::integer(value));
    }
  };
  read("functions", functions_);
  read("globals", globals_);
  read("offsets", offsets_);
  read("sizes", sizes_);
  read("defines", defines_);
}

uint32_t Symbols::function(std::string_view name) const {
  return static_cast<uint32_t>(lookUp(functions_, "function", name));
}

uint32_t Symbols::global(std::string_view name) const {
  return static_cast<uint32_t>(lookUp(globals_, "global", name));
}

uint32_t Symbols::offset(std::string_view name) const {
  return static_cast<uint32_t>(lookUp(offsets_, "field", name));
}

uint32_t Symbols::size(std::string_view name) const {
  return static_cast<uint32_t>(lookUp(sizes_, "struct size", name));
}

int64_t Symbols::define(std::string_view name) const {
  return lookUp(defines_, "define", name);
}

Symbols Kit::symbols(std::string_view game) const {
  return Symbols(folder_ / "prebuilt" / game / "symbols.json");
}

std::filesystem::path Kit::glyph(std::string_view set, std::string_view name) const {
  auto drawn = folder_ / "prebuilt" / "glyphs" / set / (std::string(name) + ".png");
  if (!std::filesystem::exists(drawn)) {
    throw std::runtime_error("the kit has no glyph " + std::string(set) + "/" + std::string(name));
  }
  return drawn;
}

} // namespace z3d::setup
