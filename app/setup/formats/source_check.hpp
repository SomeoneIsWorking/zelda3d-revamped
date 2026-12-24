// A set's third-party files found among the player's own downloads by the hashes the set names.
//
// A file's digest is its SHA-256. A folder's is the SHA-256 of its `sha256sum` listing: one
// "<file digest>  <path>" line per file, paths relative to the folder, sorted.
//
// The player keeps their downloads in one folder, each unpacked wherever they like inside it; an
// archive left there is unpacked beside itself first. A source is the copy whose digest is the
// set's, wherever it sits; one that is missing or different is Refused with its name and where to
// get it.
#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace z3d::setup {

// Takes a line of progress for the player.
using Say = std::function<void(const std::string &line)>;

namespace source_check {

// A mod as the player is told of it.
struct Source {
  std::string name;
  // Where to get it.
  std::string origin;
};

[[nodiscard]] std::string digest(const std::filesystem::path &path);

// Unpacks every archive in `folder` that has no unpacked folder beside it yet. One that does not
// open is left, and a refusal names it for the player to unpack.
void unpack(const std::filesystem::path &folder, const Say &say);
// The same for a chosen folder (base/player_storage.hpp), which can only be read: its archives are
// unpacked under `into`. What the player unpacked in it themselves is not looked at.
void unpackChosen(const std::filesystem::path &folder, const std::filesystem::path &into,
                  const Say &say);

// The folder under `folder` whose entries `expected` (path in it -> digest) are the set's. `anchor`
// is the entry that is a file: every file of its name is tried as that entry.
[[nodiscard]] std::filesystem::path findFiles(const std::filesystem::path &folder,
                                              const Source &source, std::string_view anchor,
                                              const std::map<std::string, std::string> &expected);

// The folder called `named` under `folder` whose digest is `expected`.
[[nodiscard]] std::filesystem::path findFolder(const std::filesystem::path &folder,
                                               const Source &source, std::string_view named,
                                               std::string_view expected);

// The texture pack called `named` under `folder`, as findFolder finds it, or none when the folder
// holds no texture pack of that name: a pack is the player's choice, and a set is made without one.
// Another folder of the name (a base mod's own) is no pack.
[[nodiscard]] std::optional<std::filesystem::path> findPack(std::string_view named,
                                                            const std::filesystem::path &folder,
                                                            const Source &source,
                                                            std::string_view expected);

} // namespace source_check
} // namespace z3d::setup
