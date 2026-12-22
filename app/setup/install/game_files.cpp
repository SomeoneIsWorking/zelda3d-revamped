#include "install/game_files.hpp"

#include "base/file.hpp"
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

GameFiles::GameFiles(ctr::Romfs game, std::optional<std::filesystem::path> mod)
    : game_(std::move(game)), mod_(std::move(mod)) {
}

bool GameFiles::replaced(const std::string &path) const {
  return mod_ && std::filesystem::exists(*mod_ / path);
}

Bytes GameFiles::stored(const std::string &path) const {
  return mod_ && replaced(path) ? readFile(*mod_ / path) : game_.read(path);
}

Bytes GameFiles::read(const std::string &path) const {
  return lzs::unpacked(stored(path));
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
