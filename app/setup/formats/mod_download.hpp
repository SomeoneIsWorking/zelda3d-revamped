// A set's base mod downloaded from where its authors publish it, when the player's mods folder has
// no copy: setting a game up then needs only the player's dump. What came is the set's by its
// hashes before it is unpacked or kept.
#pragma once

#include "formats/source_check.hpp"

#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace z3d::setup::mod_download {

// Where a mod is published: its files one by one, or one archive.
struct Download {
  // Path in the mod to its https address.
  std::map<std::string, std::string> files;
  // Without `files`: the archive's https address, its SHA-256, and the folder in it that is the
  // mod.
  std::string archive;
  std::string digest;
  std::string folder;
};

// The mod's folder, which is `target`: an earlier download that is whole, or one fetched now.
// `anchor` and `expected` are as source_check::findFiles takes them. Refused when the mod cannot be
// had.
[[nodiscard]] std::filesystem::path fetched(const std::filesystem::path &target,
                                            const source_check::Source &source,
                                            std::string_view anchor,
                                            const std::map<std::string, std::string> &expected,
                                            const Download &download, const Say &say);

} // namespace z3d::setup::mod_download
