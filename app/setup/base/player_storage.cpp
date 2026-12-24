#include "base/player_storage.hpp"

#include <lucent/text.h>

#include <fstream>
#include <utility>

namespace z3d::setup {

bool isChosen(const std::filesystem::path &path) {
  return lucent::text::utf8(path).starts_with(kChosen);
}

std::string shownFolder(const std::filesystem::path &folder) {
  return isChosen(folder) ? "the folder you chose" : lucent::text::utf8(folder);
}

PlayerFile openPlayerFile(const std::filesystem::path &path) {
  if (isChosen(path)) {
    return openChosenFile(path);
  }
  auto stream = std::make_unique<std::ifstream>(path, std::ios::binary);
  if (!*stream) {
    return {};
  }
  return {.stream = std::move(stream), .size = std::filesystem::file_size(path)};
}

} // namespace z3d::setup
