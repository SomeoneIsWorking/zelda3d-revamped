// The archives mods are published in: .zip, .7z, .tar and its .gz and .xz.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace z3d::setup {

// The file's name without its archive suffix; none for a file that is no archive this opens.
[[nodiscard]] std::optional<std::string> archiveStem(std::string_view file);

// The archive's files written under `target`, which must not exist yet. Throws Unreadable for an
// archive that is damaged or of a kind this does not open, with part of it maybe written.
void unpackArchive(const std::filesystem::path &archive, const std::filesystem::path &target);

} // namespace z3d::setup
