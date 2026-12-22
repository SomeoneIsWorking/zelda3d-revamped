#include "imaging/game_files.hpp"

#include "formats/gar.hpp"

#include <stdexcept>

namespace z3d::setup {
namespace {

constexpr std::string_view kInside = ".gar/";

} // namespace

std::string containerOf(std::string_view texture) {
  const size_t inside = texture.find(kInside);
  return std::string(
      inside == std::string_view::npos ? texture : texture.substr(0, inside + kInside.size() - 1));
}

Bytes textureFile(const ReadGame &read, std::string_view texture) {
  const std::string container = containerOf(texture);
  Bytes file = read(container);
  if (container.size() == texture.size()) {
    return file;
  }
  Files files = gar::files(file);
  const auto found = files.find(std::string(texture.substr(container.size() + 1)));
  if (found == files.end()) {
    throw std::runtime_error("the game has no " + std::string(texture));
  }
  return std::move(found->second);
}

} // namespace z3d::setup
