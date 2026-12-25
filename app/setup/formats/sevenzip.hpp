// .7z archives whose folders are packed with LZMA or LZMA2 alone (no filters, no encryption), as a
// mod's release is (Project Restoration's). The layout is 7-Zip's 7zFormat.txt: a signature header,
// the packed streams, and a header after them, itself packed when it starts with kEncodedHeader.
#pragma once

#include <filesystem>
#include <istream>
#include <string>
#include <vector>

namespace z3d::setup::sevenzip {

// The names of its files and folders; throws Unreadable.
[[nodiscard]] std::vector<std::string> names(std::istream &archive);

// The files of an archive opened as binary, written under `target`; throws Unreadable.
void extract(std::istream &archive, const std::filesystem::path &target);

} // namespace z3d::setup::sevenzip
