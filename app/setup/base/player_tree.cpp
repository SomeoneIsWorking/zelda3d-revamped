#include "base/player_tree.hpp"

#include "base/player_storage.hpp"
#include "base/work.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <system_error>
#include <utility>

namespace z3d::setup {
namespace {

namespace fs = std::filesystem;

// A texture pack's images lie this deep in its download at the most, with room above it.
constexpr size_t kDeepest = 12;

bool hidden(const fs::path &name) {
  return lucent::text::utf8(name).starts_with('.');
}

} // namespace

std::vector<fs::path> playerTree(const fs::path &folder, const fs::path &except, Depth depth) {
  if (isChosen(folder)) {
    std::vector<fs::path> files = chosenFiles(folder);
    std::erase_if(files, [&folder, depth](const fs::path &file) {
      const fs::path within = file.lexically_relative(folder).parent_path();
      return (depth == Depth::FolderAlone && !within.empty()) ||
             std::ranges::any_of(within, hidden);
    });
    return files;
  }
  std::vector<fs::path> files;
  const size_t deepest = depth == Depth::Whole ? kDeepest : 0;
  std::vector<std::pair<fs::path, size_t>> folders{{folder, 0}};
  while (!folders.empty()) {
    checkAbandoned();
    const auto [at, down] = std::move(folders.back());
    folders.pop_back();
    std::error_code error;
    for (fs::directory_iterator entry(at, error); !error && entry != fs::directory_iterator();
         entry.increment(error)) {
      std::error_code unread;
      const fs::path &path = entry->path();
      if (entry->is_regular_file(unread)) {
        files.push_back(path);
      } else if (down < deepest && entry->is_directory(unread) && !entry->is_symlink(unread) &&
                 !hidden(path.filename()) &&
                 (except.empty() || !fs::equivalent(path, except, unread))) {
        folders.emplace_back(path, down + 1);
      }
    }
  }
  std::ranges::sort(files);
  return files;
}

} // namespace z3d::setup
