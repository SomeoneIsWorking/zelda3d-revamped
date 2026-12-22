// Decrypted 3DS cartridge images (.3ds, .cci): the NCSD, its first NCCH with the exheader, the
// ExeFS and its .code, and the RomFS. A file that is none of these is Refused.
#pragma once

#include "base/bytes.hpp"

#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace z3d::setup::ctr {

struct CodeSet {
  uint32_t address = 0;
  uint32_t pages = 0;
  uint32_t size = 0;
};

struct Exheader {
  Bytes raw;
  std::string title;
  bool compressedCode = false;
  uint16_t remasterVersion = 0;
  CodeSet text;
  CodeSet rodata;
  CodeSet data;
  uint32_t bssSize = 0;

  static Exheader parse(View raw);
};

// Part of the image, from the NCCH's start.
struct Region {
  uint64_t offset = 0;
  uint64_t size = 0;
};

class Romfs;

// The game in a dump. Each read opens the file, so any thread may read.
struct Ncch {
  std::filesystem::path image;
  uint64_t offset = 0;
  uint64_t programId = 0;
  std::string productCode;
  Exheader exheader;
  Region exefs;
  Region romfsRegion;

  static Ncch open(const std::filesystem::path &path);

  [[nodiscard]] Bytes read(uint64_t at, uint64_t size) const;
  // The ExeFS's files by name: ".code", "banner", "icon", "logo".
  [[nodiscard]] Files exefsFiles() const;
  // The game's code, decompressed.
  [[nodiscard]] Bytes code() const;
  [[nodiscard]] Romfs romfs() const;
  // The title as the sets and Azahar's folders write it: 16 digits, upper case.
  [[nodiscard]] std::string titleId() const;
};

// The game's files (IVFC level 3) by path, such as "message/US/font.qbf".
class Romfs {
public:
  explicit Romfs(const Ncch &ncch);

  // Throws for a path the game does not have.
  [[nodiscard]] Bytes read(std::string_view path) const;
  [[nodiscard]] bool has(std::string_view path) const {
    return files_.contains(path);
  }
  // Each file's place, from the start of the files' data.
  [[nodiscard]] const std::map<std::string, Region, std::less<>> &files() const {
    return files_;
  }

private:
  Ncch ncch_;
  uint64_t data_ = 0;
  std::map<std::string, Region, std::less<>> files_;
};

// The backward LZSS of an ExeFS .code.
[[nodiscard]] Bytes decompressed(View code);

} // namespace z3d::setup::ctr
