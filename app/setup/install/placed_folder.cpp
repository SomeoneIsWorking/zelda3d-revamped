#include "install/placed_folder.hpp"

#include "base/file.hpp"
#include "base/json.hpp"
#include "base/work.hpp"
#include "formats/digest.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace z3d::setup {
namespace {

namespace fs = std::filesystem;

constexpr std::string_view kRecord = "z3dmods-install.json";
constexpr std::string_view kNext = ".z3dmods-new";

std::vector<fs::path> filesUnder(const fs::path &folder) {
  std::vector<fs::path> files;
  if (fs::is_directory(folder)) {
    for (const auto &entry : fs::recursive_directory_iterator(folder)) {
      if (entry.is_regular_file()) {
        files.push_back(entry.path());
      }
    }
  }
  std::ranges::sort(files);
  return files;
}

std::string named(const fs::path &file) {
  return lucent::text::utf8(file);
}

fs::path pathOf(const std::string &name) {
  return {std::u8string(name.begin(), name.end())};
}

std::string members(const std::map<std::string, std::string> &values) {
  std::string text = "{";
  for (const auto &[key, value] : values) {
    text += (text.size() > 1 ? ",\n    " : "\n    ") + lucent::text::json_quote(key) + ": " +
            lucent::text::json_quote(value);
  }
  return text + "\n  }";
}

void removeEmptyFolders(const fs::path &folder) {
  std::vector<fs::path> folders;
  for (const auto &entry : fs::recursive_directory_iterator(folder)) {
    if (entry.is_directory()) {
      folders.push_back(entry.path());
    }
  }
  // A folder comes after those inside it.
  std::ranges::sort(folders, std::greater<>());
  for (const fs::path &path : folders) {
    if (fs::is_empty(path)) {
      fs::remove(path);
    }
  }
}

} // namespace

PlacedFolder::PlacedFolder(fs::path folder) : folder_(std::move(folder)), next_(folder_) {
  next_ += kNext;
  fs::remove_all(next_);
  fs::create_directories(next_);
}

PlacedFolder::PlacedFolder(PlacedFolder &&other) noexcept
    : folder_(std::move(other.folder_)), next_(std::exchange(other.next_, {})) {
}

PlacedFolder::~PlacedFolder() {
  if (!next_.empty()) {
    std::error_code ignored;
    fs::remove_all(next_, ignored);
  }
}

void PlacedFolder::write(const fs::path &file, View data) const {
  writeFile(next_ / file, data);
}

void PlacedFolder::write(const fs::path &folder, const Files &files) const {
  for (const auto &[name, data] : files) {
    write(folder / pathOf(name), data);
  }
}

void PlacedFolder::copy(const fs::path &source, const fs::path &folder,
                        const std::set<std::string> &without) const {
  for (const fs::path &file : filesUnder(source)) {
    if (without.contains(named(file.filename()))) {
      continue;
    }
    const fs::path target = next_ / folder / file.lexically_relative(source);
    fs::create_directories(target.parent_path());
    std::error_code apart;
    fs::create_hard_link(file, target, apart);
    if (apart) {
      fs::copy_file(file, target);
    }
  }
}

void PlacedFolder::record(const std::map<std::string, std::string> &sources) const {
  const std::vector<fs::path> files = filesUnder(next_);
  const std::vector<std::string> digests = each(files, sha256File);
  std::map<std::string, std::string> made;
  for (size_t i = 0; i < files.size(); ++i) {
    std::string name = named(files[i].lexically_relative(next_));
    std::ranges::replace(name, '\\', '/');
    made.emplace(std::move(name), digests[i]);
  }
  const std::string text =
      "{\n  \"sources\": " + members(sources) + ",\n  \"files\": " + members(made) + "\n}\n";
  write(kRecord, {reinterpret_cast<const uint8_t *>(text.data()), text.size()});
}

std::vector<fs::path> PlacedFolder::placed() const {
  const fs::path record = folder_ / kRecord;
  if (!fs::exists(record)) {
    if (fs::exists(folder_) && !fs::is_empty(folder_)) {
      throw std::runtime_error(named(folder_) +
                               " has files this setup did not make; move them first");
    }
    return {};
  }
  const json::Value table = json::load(record);
  const json::Object &made = json::object(json::at(table, "files"));
  std::vector<fs::path> files = each(made, [&](const auto &member) {
    fs::path file = folder_ / pathOf(member.first);
    if (fs::exists(file) && sha256File(file) != json::string(member.second)) {
      throw std::runtime_error(named(file) + " changed since it was made; not removing it");
    }
    return file;
  });
  files.push_back(record);
  return files;
}

std::vector<fs::path> PlacedFolder::others(const fs::path &folder) {
  std::map<fs::path, std::string> placed;
  const fs::path record = folder / kRecord;
  if (fs::exists(record)) {
    const json::Value table = json::load(record);
    for (const auto &[name, digest] : json::object(json::at(table, "files"))) {
      placed.emplace((folder / pathOf(name)).lexically_normal(), json::string(digest));
    }
  }
  const std::vector<fs::path> files = filesUnder(folder);
  const std::vector<uint8_t> theirs = each(files, [&](const fs::path &file) -> uint8_t {
    const auto ours = placed.find(file.lexically_normal());
    return file != record && (ours == placed.end() || sha256File(file) != ours->second) ? 1 : 0;
  });
  std::vector<fs::path> out;
  for (size_t i = 0; i < files.size(); ++i) {
    if (theirs[i] != 0) {
      out.push_back(files[i]);
    }
  }
  return out;
}

void PlacedFolder::replace(const std::vector<fs::path> &old) {
  for (const fs::path &file : old) {
    fs::remove(file);
  }
  for (const fs::path &file : filesUnder(next_)) {
    const fs::path target = folder_ / file.lexically_relative(next_);
    fs::create_directories(target.parent_path());
    fs::rename(file, target);
  }
  fs::remove_all(next_);
  next_.clear();
  removeEmptyFolders(folder_);
}

} // namespace z3d::setup
