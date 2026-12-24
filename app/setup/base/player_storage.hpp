// The player's own files, their dumps and mod downloads, opened and listed where they lie.
//
// On a desktop they are paths like any other. Android opens the files of a folder the player chose
// through its document provider alone, so there such a file's path is a name under kChosen that no
// other file code can open, and the app gives the storage that does (app/src/chosen_folders.hpp).
#pragma once

#include "base/bytes.hpp"

#include <cstdint>
#include <filesystem>
#include <istream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::setup {

// What a chosen folder's path begins with. The core knows such a path by it too.
inline constexpr std::string_view kChosen = "content://";

class ChosenStorage {
public:
  ChosenStorage() = default;
  virtual ~ChosenStorage() = default;
  ChosenStorage(const ChosenStorage &) = delete;
  ChosenStorage &operator=(const ChosenStorage &) = delete;
  ChosenStorage(ChosenStorage &&) = delete;
  ChosenStorage &operator=(ChosenStorage &&) = delete;

  // A new descriptor of the file to read, with a position of its own; -1 when it does not open.
  [[nodiscard]] virtual int open(const std::string &file) const = 0;
  // The paths in `folder` of every file under it.
  [[nodiscard]] virtual std::vector<std::string> files(const std::string &folder) const = 0;
};

// `storage` outlives every use of the player's files.
void useChosenStorage(const ChosenStorage &storage);

// Whether `path` is a chosen folder or a file of one.
[[nodiscard]] bool isChosen(const std::filesystem::path &path);
// How a message names one of the player's folders: a chosen one's path says nothing to them.
[[nodiscard]] std::string shownFolder(const std::filesystem::path &folder);

struct PlayerFile {
  // None when the file does not open.
  std::unique_ptr<std::istream> stream;
  uint64_t size = 0;
};
[[nodiscard]] PlayerFile openChosenFile(const std::filesystem::path &path);
// A chosen file or any other.
[[nodiscard]] PlayerFile openPlayerFile(const std::filesystem::path &path);

// Every file under a chosen folder, sorted.
[[nodiscard]] std::vector<std::filesystem::path> chosenFiles(const std::filesystem::path &folder);

// A chosen file's bytes, read as they are used.
class ChosenBytes {
public:
  // Throws when the file does not open.
  explicit ChosenBytes(const std::filesystem::path &file);
  ~ChosenBytes();
  ChosenBytes(const ChosenBytes &) = delete;
  ChosenBytes &operator=(const ChosenBytes &) = delete;
  ChosenBytes(ChosenBytes &&) = delete;
  ChosenBytes &operator=(ChosenBytes &&) = delete;
  [[nodiscard]] View view() const {
    return view_;
  }

private:
  View view_;
};

} // namespace z3d::setup
