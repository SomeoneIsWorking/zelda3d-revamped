// A folder of a set in the user folder. Its next contents are built whole in a folder beside it and
// moved in only when nothing failed, and a record of what was put there names what may be replaced.
#pragma once

#include "base/bytes.hpp"

#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::setup {

class PlacedFolder {
public:
  // Begins the next contents of `folder`, empty.
  explicit PlacedFolder(std::filesystem::path folder);
  // Leaves nothing of contents that were not placed.
  ~PlacedFolder();
  PlacedFolder(PlacedFolder &&other) noexcept;
  PlacedFolder(const PlacedFolder &) = delete;
  PlacedFolder &operator=(const PlacedFolder &) = delete;
  PlacedFolder &operator=(PlacedFolder &&) = delete;

  void write(const std::filesystem::path &file, View data) const;
  void write(const std::filesystem::path &folder, const Files &files) const;
  // Every file of `source` but those named in `without`. A file is linked where the folders share a
  // disk (nothing writes into a placed file), else copied.
  void copy(const std::filesystem::path &source, const std::filesystem::path &folder,
            const std::set<std::string> &without = {}) const;
  // The last step: what was made, and from what.
  void record(const std::map<std::string, std::string> &sources) const;

  // The files the last setup placed. Throws when the folder has files of someone else's, or one of
  // ours was changed: neither is ours to take away.
  [[nodiscard]] std::vector<std::filesystem::path> placed() const;
  // The files of `folder` that no setup placed there, or that were written over one it placed.
  [[nodiscard]] static std::vector<std::filesystem::path>
  others(const std::filesystem::path &folder);
  // Takes `old` out and moves the new contents in.
  void replace(const std::vector<std::filesystem::path> &old);

private:
  std::filesystem::path folder_;
  std::filesystem::path next_;
};

} // namespace z3d::setup
