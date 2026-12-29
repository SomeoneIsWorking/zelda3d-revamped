// A set's third-party files found among the player's own downloads by the hashes the set names.
//
// A file's digest is its SHA-256. A folder's is the SHA-256 of its `sha256sum` listing: one
// "<file digest>  <path>" line per file, paths relative to the folder, sorted.
//
// The player's folders may hold anything. The setup looks through them for its sources, each
// unpacked or still in the archive it was published as; such an archive is unpacked into the app's
// data, never into the player's folder, and others are left alone. A source is the copy whose
// digest is the set's, wherever it sits.
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace z3d::setup {

// Takes a line of progress for the player.
using Say = std::function<void(const std::string &line)>;

namespace source_check {

[[nodiscard]] std::string digest(const std::filesystem::path &path);

// Where to look.
struct Places {
  std::vector<std::filesystem::path> folders;
  // The app's data, left out where it lies in one of them.
  std::filesystem::path except;
};

// Unpacks under `into` each archive in `places` that holds a file `wanted` takes, by its path with
// the archive's own name first. One already unpacked there, or beside itself by the player, is
// done. One that does not open is left.
void unpack(const Places &places, const std::filesystem::path &into,
            const std::function<bool(const std::filesystem::path &file)> &wanted, const Say &say);

// The folder called `named` that `file` is a texture pack's image under; none for another file.
[[nodiscard]] std::optional<std::filesystem::path> packOf(const std::filesystem::path &file,
                                                          std::string_view named);

// The texture pack called `named` in `places` whose digest is `expected`; none without one: a pack
// is the player's choice, and a set is made without it. Another version of it is told and not used.
[[nodiscard]] std::optional<std::filesystem::path>
findPack(std::string_view named, const Places &places, const std::string &name,
         std::string_view expected, const Say &say);

} // namespace source_check
} // namespace z3d::setup
