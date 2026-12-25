#include "formats/zip_names.hpp"

#include "base/bytes.hpp"
#include "formats/unreadable.hpp"

#include <algorithm>

namespace z3d::setup {
namespace {

// The records' marks and sizes (PKWARE's APPNOTE.TXT, 4.3).
constexpr uint32_t kEntry = 0x02014B50;
constexpr uint32_t kEnd = 0x06054B50;
constexpr uint32_t kEnd64 = 0x06064B50;
constexpr uint32_t kLocator64 = 0x07064B50;
constexpr size_t kEntrySize = 46;
constexpr size_t kEndSize = 22;
constexpr size_t kEnd64Size = 56;
constexpr size_t kLocator64Size = 20;
constexpr size_t kLongestComment = 0xFFFF;
constexpr uint32_t kIn64 = 0xFFFFFFFF;
// A directory past this is damage.
constexpr uint64_t kLargestDirectory = uint64_t{1} << 28U;

Bytes at(const PlayerFile &archive, uint64_t from, uint64_t size) {
  if (from > archive.size || size > archive.size - from || size > kLargestDirectory) {
    throw Unreadable("it is cut short");
  }
  Bytes out(size);
  archive.stream->clear();
  archive.stream->seekg(static_cast<std::streamoff>(from));
  archive.stream->read(reinterpret_cast<char *>(out.data()), static_cast<std::streamsize>(size));
  if (!*archive.stream) {
    throw Unreadable("it cannot be read");
  }
  return out;
}

struct Directory {
  uint64_t from = 0;
  uint64_t size = 0;
};

Directory directoryOf(const PlayerFile &archive) {
  const uint64_t held =
      std::min<uint64_t>(archive.size, kEndSize + kLongestComment + kLocator64Size);
  const Bytes tail = at(archive, archive.size - held, held);
  if (tail.size() < kEndSize) {
    throw Unreadable("it is not a zip archive");
  }
  size_t end = tail.size() - kEndSize;
  while (read<uint32_t>(tail, end) != kEnd) {
    if (end-- == 0) {
      throw Unreadable("it is not a zip archive");
    }
  }
  const Directory directory{.from = read<uint32_t>(tail, end + 16),
                            .size = read<uint32_t>(tail, end + 12)};
  if ((directory.from != kIn64 && directory.size != kIn64) || end < kLocator64Size ||
      read<uint32_t>(tail, end - kLocator64Size) != kLocator64) {
    return directory;
  }
  const Bytes large = at(archive, read<uint64_t>(tail, end - kLocator64Size + 8), kEnd64Size);
  if (read<uint32_t>(large, 0) != kEnd64) {
    throw Unreadable("its directory is damaged");
  }
  return {.from = read<uint64_t>(large, 48), .size = read<uint64_t>(large, 40)};
}

} // namespace

std::vector<std::string> zipNames(const PlayerFile &archive) {
  const Directory where = directoryOf(archive);
  const Bytes directory = at(archive, where.from, where.size);
  std::vector<std::string> names;
  for (size_t entry = 0; entry < directory.size();) {
    if (directory.size() - entry < kEntrySize || read<uint32_t>(directory, entry) != kEntry) {
      throw Unreadable("its directory is damaged");
    }
    const size_t name = read<uint16_t>(directory, entry + 28);
    if (directory.size() - entry - kEntrySize < name) {
      throw Unreadable("its directory is damaged");
    }
    const View text = View(directory).subspan(entry + kEntrySize, name);
    names.emplace_back(text.begin(), text.end());
    entry += kEntrySize + name + read<uint16_t>(directory, entry + 30) +
             read<uint16_t>(directory, entry + 32);
  }
  return names;
}

} // namespace z3d::setup
