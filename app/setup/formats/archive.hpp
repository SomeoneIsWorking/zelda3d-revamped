// The archives mods are published in: .zip, .7z, .tar and its .gz and .xz.
#pragma once

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace z3d::setup {

// The file's name without its archive suffix; none for a file that is no archive this opens.
[[nodiscard]] std::optional<std::string> archiveStem(std::string_view file);

// Whether a file in the archive has a name `wanted` takes, '/' between its folders. Throws
// Unreadable for one this does not open. A .tar is looked through only so far.
[[nodiscard]] bool archiveHolds(const std::filesystem::path &archive,
                                const std::function<bool(std::string_view name)> &wanted);

// The archive's files written under `target`, which must not exist yet. Throws Unreadable for an
// archive that is damaged or of a kind this does not open, with part of it maybe written.
void unpackArchive(const std::filesystem::path &archive, const std::filesystem::path &target);

} // namespace z3d::setup
