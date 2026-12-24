#include "base/player_storage.hpp"

#include <stdexcept>

// Where every file of the player's is a path, no folder is a chosen one.
namespace z3d::setup {

void useChosenStorage(const ChosenStorage &storage) {
  (void)storage;
}

PlayerFile openChosenFile(const std::filesystem::path &path) {
  (void)path;
  return {};
}

std::vector<std::filesystem::path> chosenFiles(const std::filesystem::path &folder) {
  (void)folder;
  return {};
}

ChosenBytes::ChosenBytes(const std::filesystem::path &file) {
  (void)file;
  throw std::runtime_error("it cannot be opened");
}

ChosenBytes::~ChosenBytes() = default;

} // namespace z3d::setup
