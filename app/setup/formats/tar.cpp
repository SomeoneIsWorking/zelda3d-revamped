#include "formats/tar.hpp"

#include "formats/unpacked_file.hpp"
#include "formats/unreadable.hpp"
#include "formats/xz.hpp"

#include <zlib.h>

#include <algorithm>
#include <charconv>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace z3d::setup::tar {
namespace {

constexpr size_t kBlock = 512;
constexpr size_t kPiece = size_t{1} << 18U;
// A long name or a member's extended header past this is damage.
constexpr uint64_t kLargestHeader = uint64_t{1} << 20U;
// How far holds() looks.
constexpr uint64_t kLookedThrough = uint64_t{1} << 28U;

// Fills `out` as far as the archive goes, and says how far that was.
using Source = std::function<size_t(std::span<uint8_t> out)>;

class GzReader {
public:
  explicit GzReader(std::istream &packed) : packed_(packed), input_(kPiece) {
    // 32: a gzip or a zlib header, whichever is there.
    if (inflateInit2(&stream_, 32 + MAX_WBITS) != Z_OK) {
      throw std::runtime_error("zlib does not start");
    }
  }
  ~GzReader() {
    inflateEnd(&stream_);
  }
  GzReader(const GzReader &) = delete;
  GzReader &operator=(const GzReader &) = delete;
  GzReader(GzReader &&) = delete;
  GzReader &operator=(GzReader &&) = delete;

  size_t read(std::span<uint8_t> out) {
    stream_.next_out = out.data();
    stream_.avail_out = static_cast<uInt>(out.size());
    while (stream_.avail_out != 0 && !ended_) {
      if (stream_.avail_in == 0) {
        packed_.read(reinterpret_cast<char *>(input_.data()),
                     static_cast<std::streamsize>(input_.size()));
        stream_.next_in = input_.data();
        stream_.avail_in = static_cast<uInt>(packed_.gcount());
      }
      const int result = inflate(&stream_, Z_NO_FLUSH);
      ended_ = result == Z_STREAM_END;
      if (!ended_ && result != Z_OK) {
        throw Unreadable("its gzip stream is damaged or cut short");
      }
    }
    return out.size() - stream_.avail_out;
  }

private:
  std::istream &packed_;
  Bytes input_;
  z_stream stream_{};
  bool ended_ = false;
};

// The archive's bytes, whatever they are packed with.
Source opened(std::istream &archive, uint64_t size) {
  std::array<uint8_t, 6> start{};
  archive.read(reinterpret_cast<char *>(start.data()), start.size());
  archive.clear();
  archive.seekg(0);
  if (start[0] == 0x1F && start[1] == 0x8B) {
    return [reader = std::make_shared<GzReader>(archive)](std::span<uint8_t> out) {
      return reader->read(out);
    };
  }
  if (start == std::array<uint8_t, 6>{0xFD, '7', 'z', 'X', 'Z', 0}) {
    return [reader = std::make_shared<XzReader>(archive, size)](std::span<uint8_t> out) {
      return reader->read(out);
    };
  }
  return [&archive](std::span<uint8_t> out) {
    archive.read(reinterpret_cast<char *>(out.data()), static_cast<std::streamsize>(out.size()));
    return static_cast<size_t>(archive.gcount());
  };
}

std::string text(View field) {
  return {field.begin(), std::find(field.begin(), field.end(), uint8_t{0})};
}

// Octal digits, or with the top bit set a big-endian number.
uint64_t number(View field) {
  uint64_t value = 0;
  if ((field[0] & 0x80U) != 0) {
    for (const uint8_t byte : field.last(8)) {
      value = (value << 8U) | byte;
    }
    return value;
  }
  std::string digits = text(field);
  digits.erase(0, digits.find_first_not_of(' '));
  if (!digits.empty() &&
      std::from_chars(digits.data(), digits.data() + digits.size(), value, 8).ec != std::errc()) {
    throw Unreadable("a file's size does not read");
  }
  return value;
}

bool intact(View header) {
  uint64_t sum = 0;
  for (size_t at = 0; at < kBlock; ++at) {
    sum += at >= 148 && at < 156 ? uint8_t{' '} : header[at];
  }
  return sum == number(header.subspan(148, 8));
}

// What a member's extended header says of the next one: "<length> <key>=<value>\n" lines.
struct Extended {
  std::optional<std::string> path;
  std::optional<uint64_t> size;
};

void readExtended(std::string_view lines, Extended &out) {
  while (!lines.empty()) {
    size_t length = 0;
    const auto [end, error] = std::from_chars(lines.data(), lines.data() + lines.size(), length);
    const auto digits = static_cast<size_t>(end - lines.data());
    if (error != std::errc() || length > lines.size() || length < digits + 2) {
      throw Unreadable("an extended header is damaged");
    }
    const std::string_view line = lines.substr(digits + 1, length - digits - 2);
    const size_t equals = line.find('=');
    if (equals == std::string_view::npos) {
      throw Unreadable("an extended header is damaged");
    }
    const std::string_view value = line.substr(equals + 1);
    if (line.starts_with("path=")) {
      out.path = value;
    } else if (line.starts_with("size=")) {
      uint64_t size = 0;
      if (std::from_chars(value.data(), value.data() + value.size(), size).ec != std::errc()) {
        throw Unreadable("an extended header is damaged");
      }
      out.size = size;
    }
    lines.remove_prefix(length);
  }
}

class Archive {
public:
  explicit Archive(Source source) : source_(std::move(source)), piece_(kPiece) {
  }

  void extract(const std::filesystem::path &target) {
    eachFile([&](const std::string &name, uint64_t size) {
      UnpackedFile file(target, name);
      eachPiece(size, [&](View piece) {
        file.write(piece);
      });
      file.close();
      return true;
    });
  }

  bool holds(const std::function<bool(std::string_view name)> &wanted) {
    bool found = false;
    uint64_t past = 0;
    eachFile([&](const std::string &name, uint64_t size) {
      found = wanted(name);
      past += size;
      if (found || past > kLookedThrough) {
        return false;
      }
      eachPiece(size, [](View) {
      });
      return true;
    });
    return found;
  }

private:
  // Calls work(name, size) at each file's bytes, which it reads, until it gives false.
  template <typename Work> void eachFile(const Work &work) {
    Extended extended;
    std::array<uint8_t, kBlock> header{};
    while (source_(header) == kBlock && header[0] != 0) {
      if (!intact(header)) {
        throw Unreadable("it is not a tar archive, or damaged");
      }
      const char kind = static_cast<char>(header[156]);
      const uint64_t size = extended.size.value_or(number(View(header).subspan(124, 12)));
      if (kind == 'x' || kind == 'L') {
        const std::string held = headerText(number(View(header).subspan(124, 12)));
        if (kind == 'x') {
          readExtended(held, extended);
        } else {
          extended.path = held.substr(0, held.find('\0'));
        }
        continue;
      }
      if (kind == 'g') {
        eachPiece(size, [](View) {
        });
        continue;
      }
      if (kind == '0' || kind == '\0' || kind == '7') {
        if (!work(extended.path.value_or(nameOf(header)), size)) {
          return;
        }
      } else {
        eachPiece(size, [](View) {
        });
      }
      extended = {};
    }
  }

  static std::string nameOf(View header) {
    std::string name = text(header.first(100));
    // POSIX's magic; GNU's ("ustar  ") keeps other things where the prefix is.
    if (text(header.subspan(257, 6)) != "ustar") {
      return name;
    }
    const std::string prefix = text(header.subspan(345, 155));
    return prefix.empty() ? name : prefix + "/" + name;
  }

  // A member's bytes, and the rest of its last block stepped over.
  template <typename Work> void eachPiece(uint64_t size, const Work &work) {
    uint64_t held = (size + kBlock - 1) / kBlock * kBlock;
    while (held != 0) {
      const auto part =
          std::span(piece_).first(static_cast<size_t>(std::min<uint64_t>(held, piece_.size())));
      if (source_(part) != part.size()) {
        throw Unreadable("it is cut short");
      }
      const View used =
          View(part).first(static_cast<size_t>(std::min<uint64_t>(size, part.size())));
      work(used);
      size -= used.size();
      held -= part.size();
    }
  }

  std::string headerText(uint64_t size) {
    if (size > kLargestHeader) {
      throw Unreadable("an extended header is damaged");
    }
    std::string out;
    eachPiece(size, [&](View piece) {
      out.append(piece.begin(), piece.end());
    });
    return out;
  }

  Source source_;
  Bytes piece_;
};

} // namespace

bool holds(const PlayerFile &archive, const std::function<bool(std::string_view name)> &wanted) {
  return Archive(opened(*archive.stream, archive.size)).holds(wanted);
}

void extract(const PlayerFile &archive, const std::filesystem::path &target) {
  std::filesystem::create_directories(target);
  Archive(opened(*archive.stream, archive.size)).extract(target);
}

} // namespace z3d::setup::tar
