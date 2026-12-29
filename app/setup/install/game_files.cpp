#include "install/game_files.hpp"

#include "base/work.hpp"
#include "formats/lzs.hpp"
#include "models/zsi.hpp"

#include <set>
#include <utility>
#include <vector>

namespace z3d::setup {
namespace {

template <typename Paths> Files readAll(const GameFiles &files, const Paths &paths) {
  std::vector<Bytes> read = each(paths, [&](const std::string &path) {
    return files.read(path);
  });
  Files found;
  size_t number = 0;
  for (const std::string &path : paths) {
    found.emplace_hint(found.end(), path, std::move(read[number++]));
  }
  return found;
}

} // namespace

GameFiles::GameFiles(ctr::Romfs game) : game_(std::move(game)) {
}

Bytes GameFiles::read(const std::string &path) const {
  return lzs::unpacked(game_.read(path));
}

GameFiles::Scenes GameFiles::scenes() const {
  std::vector<std::string> rooms;
  std::set<std::string> scenes;
  for (const auto &[path, place] : game_.files()) {
    if (auto scene = zsi::sceneOf(path)) {
      rooms.push_back(path);
      scenes.insert(*std::move(scene));
    }
  }
  return {.rooms = readAll(*this, rooms), .scenes = readAll(*this, scenes)};
}

} // namespace z3d::setup
