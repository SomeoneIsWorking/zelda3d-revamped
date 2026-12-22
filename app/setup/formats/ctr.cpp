#include "formats/ctr.hpp"

#include "base/refused.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <vector>
#include <cstring>

namespace z3d::setup::ctr {
namespace {

constexpr uint64_t kMediaUnit = 0x200;
constexpr uint32_t kNoEntry = 0xFFFFFFFF;

[[noreturn]] void refuse(const std::filesystem::path &image, const std::string &why) {
  throw Refused(lucent::text::utf8(image.filename()) + " is not a decrypted 3DS dump\n" + why);
}

bool holds(View data, size_t at, std::string_view text) {
  const View found = slice(data, at, text.size());
  return std::equal(found.begin(), found.end(), text.begin(), text.end(),
                    [](uint8_t byte, char letter) {
                      return byte == static_cast<uint8_t>(letter);
                    });
}

std::string trimmed(View name) {
  std::string text(name.begin(), name.end());
  text.erase(text.find_last_not_of('\0') + 1);
  return text;
}

Bytes readAt(const std::filesystem::path &image, uint64_t at, uint64_t size) {
  std::ifstream stream(image, std::ios::binary);
  if (!stream) {
    refuse(image, "It cannot be opened");
  }
  stream.seekg(0, std::ios::end);
  const auto end = static_cast<uint64_t>(stream.tellg());
  if (at > end || size > end - at) {
    refuse(image, "It is cut short");
  }
  Bytes data(size);
  stream.seekg(static_cast<std::streamoff>(at));
  stream.read(reinterpret_cast<char *>(data.data()), static_cast<std::streamsize>(size));
  if (!stream) {
    refuse(image, "It cannot be read");
  }
  return data;
}

CodeSet codeSet(View raw, size_t at) {
  return {read<uint32_t>(raw, at), read<uint32_t>(raw, at + 4), read<uint32_t>(raw, at + 8)};
}

Region region(View ncch, size_t at) {
  return {read<uint32_t>(ncch, at) * kMediaUnit, read<uint32_t>(ncch, at + 4) * kMediaUnit};
}

std::string name(View meta, size_t at, size_t size) {
  const View raw = slice(meta, at, size);
  std::u16string text(size / 2, u'\0');
  std::memcpy(text.data(), raw.data(), text.size() * 2);
  return lucent::text::utf16_to_utf8(text);
}

} // namespace

Exheader Exheader::parse(View raw) {
  return {
      .raw = Bytes(raw.begin(), raw.end()),
      .title = trimmed(slice(raw, 0, 8)),
      .compressedCode = (read<uint8_t>(raw, 0x0D) & 1U) != 0,
      .remasterVersion = read<uint16_t>(raw, 0x0E),
      .text = codeSet(raw, 0x10),
      .rodata = codeSet(raw, 0x20),
      .data = codeSet(raw, 0x30),
      .bssSize = read<uint32_t>(raw, 0x3C),
  };
}

Ncch Ncch::open(const std::filesystem::path &path) {
  const Bytes header = readAt(path, 0, 0x200);
  if (!holds(header, 0x100, "NCSD")) {
    refuse(path, "It is not a cartridge image (NCSD)");
  }
  const uint64_t start = setup::read<uint32_t>(header, 0x120) * kMediaUnit;
  const Bytes ncch = readAt(path, start, 0x200);
  if (!holds(ncch, 0x100, "NCCH")) {
    refuse(path, "Its first partition is not a game (NCCH)");
  }
  return {
      .image = path,
      .offset = start,
      .programId = setup::read<uint64_t>(ncch, 0x118),
      .productCode = trimmed(slice(ncch, 0x150, 0x10)),
      .exheader = Exheader::parse(readAt(path, start + 0x200, 0x800)),
      .exefs = region(ncch, 0x1A0),
      .romfsRegion = region(ncch, 0x1B0),
  };
}

Bytes Ncch::read(uint64_t at, uint64_t size) const {
  return readAt(image, offset + at, size);
}

Files Ncch::exefsFiles() const {
  const Bytes header = read(exefs.offset, 0x200);
  if (!holds(header, 0, std::string_view(".code\0\0\0", 8))) {
    refuse(image, "Its ExeFS is encrypted or has no .code first");
  }
  Files files;
  for (size_t entry = 0; entry < size_t{10} * 0x10; entry += 0x10) {
    const std::string file = trimmed(slice(header, entry, 8));
    const auto at = setup::read<uint32_t>(header, entry + 8);
    const auto size = setup::read<uint32_t>(header, entry + 12);
    if (!file.empty() && size != 0) {
      files.insert_or_assign(file, read(exefs.offset + 0x200 + at, size));
    }
  }
  return files;
}

Bytes Ncch::code() const {
  Bytes code = std::move(exefsFiles().at(".code"));
  if (!exheader.compressedCode) {
    return code;
  }
  try {
    return decompressed(code);
  } catch (const std::runtime_error &error) {
    refuse(image, error.what());
  }
}

Romfs Ncch::romfs() const {
  return Romfs(*this);
}

std::string Ncch::titleId() const {
  std::array<char, 17> text{};
  std::snprintf(text.data(), text.size(), "%016llX", static_cast<unsigned long long>(programId));
  return text.data();
}

Romfs::Romfs(const Ncch &ncch) : ncch_(ncch) {
  const uint64_t start = ncch.romfsRegion.offset;
  const Bytes ivfc = ncch.read(start, 0x60);
  if (!holds(ivfc, 0, "IVFC")) {
    refuse(ncch.image, "Its RomFS is encrypted or missing");
  }
  const uint64_t hashes = 0x60 + uint64_t{setup::read<uint32_t>(ivfc, 0x08)};
  const uint64_t block = uint64_t{1} << (setup::read<uint32_t>(ivfc, 0x4C) & 63U);
  const uint64_t level3 = start + (hashes + block - 1) / block * block;
  const auto header = setup::read<std::array<uint32_t, 10>>(ncch.read(level3, 0x28), 0);
  const Bytes dirs = ncch.read(level3 + header[3], header[4]);
  const Bytes files = ncch.read(level3 + header[7], header[8]);
  data_ = level3 + header[9];

  struct Dir {
    uint32_t at;
    std::string parent;
  };
  std::vector<Dir> left{{0, ""}};
  while (!left.empty()) {
    const Dir dir = left.back();
    left.pop_back();
    const auto [parent, sibling, child, first, next, size] =
        setup::read<std::array<uint32_t, 6>>(dirs, dir.at);
    std::string path;
    if (dir.at != 0) {
      path = dir.parent + name(dirs, dir.at + 0x18, size) + "/";
      if (sibling != kNoEntry) {
        left.push_back({sibling, dir.parent});
      }
    }
    if (child != kNoEntry) {
      left.push_back({child, path});
    }
    for (uint32_t file = first; file != kNoEntry; file = setup::read<uint32_t>(files, file + 4)) {
      const auto length = setup::read<uint32_t>(files, file + 0x1C);
      files_.insert_or_assign(path + name(files, file + 0x20, length),
                              Region{setup::read<uint64_t>(files, file + 8),
                                     setup::read<uint64_t>(files, file + 0x10)});
    }
  }
}

Bytes Romfs::read(std::string_view path) const {
  const auto file = files_.find(path);
  if (file == files_.end()) {
    throw std::runtime_error("the game has no file " + std::string(path));
  }
  return ncch_.read(data_ + file->second.offset, file->second.size);
}

Bytes decompressed(View code) {
  const size_t size = code.size();
  if (size < 8) {
    throw std::runtime_error("lz: too short");
  }
  const auto packed = read<uint32_t>(code, size - 8);
  const auto extra = read<uint32_t>(code, size - 4);
  const size_t footer = packed >> 24U;
  const size_t length = packed & 0xFFFFFFU;
  if (footer > size || length > size) {
    throw std::runtime_error("lz: the footer does not fit the code");
  }
  Bytes out(code.begin(), code.end());
  out.resize(size + extra);
  size_t in = size - footer;
  const size_t stop = size - length;
  size_t at = out.size();
  while (in > stop) {
    uint32_t control = code[--in];
    for (int bit = 0; bit < 8 && in > stop && at > 0; ++bit, control <<= 1U) {
      if ((control & 0x80U) == 0) {
        out[--at] = code[--in];
        continue;
      }
      if (in < 2) {
        throw std::runtime_error("lz: a pair is cut short");
      }
      in -= 2;
      const auto pair = read<uint16_t>(code, in);
      const size_t distance = (pair & 0xFFFU) + 2U;
      for (uint32_t left = (pair >> 12U) + 3U; left != 0; --left) {
        if (at == 0 || at + distance >= out.size()) {
          throw std::runtime_error("lz: a back reference leaves the code");
        }
        const uint8_t value = out[at + distance];
        out[--at] = value;
      }
    }
  }
  return out;
}

} // namespace z3d::setup::ctr
