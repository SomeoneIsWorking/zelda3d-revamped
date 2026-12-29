// The mark's file and the words a crash leaves in it (run_mark.hpp), from inside the crash.
#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace z3d::app::crash_note {

// Holds the file for this process until close(): what the last run left in it, or nothing where
// another process holds it. The file is empty afterwards.
[[nodiscard]] std::optional<std::string> open(const std::filesystem::path &file);
void close() noexcept;
void write(std::string_view words) noexcept;
void clear() noexcept;
// From here on a crash of any thread writes its kind and where it was, and then goes its way.
void watch();

} // namespace z3d::app::crash_note
