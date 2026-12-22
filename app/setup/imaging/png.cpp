#include "imaging/png.hpp"

#include "base/file.hpp"
#include "base/work.hpp"

#include <zlib.h>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <cmath>

namespace z3d::setup {
namespace {

constexpr std::array<uint8_t, 8> kSignature{0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
// A chunk's length and name before its data, its checksum after.
constexpr size_t kChunkHead = 8;
constexpr size_t kChunkTail = 4;
constexpr int kColourGrey = 0;
constexpr int kColourRgb = 2;
constexpr int kColourPalette = 3;
constexpr int kColourGreyAlpha = 4;
constexpr int kColourRgba = 6;
// How each row's bytes are told from those before them.
constexpr uint8_t kLeft = 1;
constexpr uint8_t kAbove = 2;
constexpr uint8_t kMean = 3;
constexpr uint8_t kPaeth = 4;
constexpr std::array kWrittenFilters{kLeft, kAbove, kPaeth};
// The fastest: the images stay on the disk of the player who made them.
constexpr int kLevel = 1;
// The bytes of pixels compressed on one core.
constexpr size_t kPart = size_t{4} << 20U;
// Raw deflate, its window whole.
constexpr int kRaw = -MAX_WBITS;
constexpr std::array<uint8_t, 2> kZlibHead{0x78, 0x01};

[[noreturn]] void refuse(const char *what) {
  throw std::runtime_error(std::string("a PNG that does not read: ") + what);
}

uint32_t big(View data, size_t at) {
  const View bytes = slice(data, at, 4);
  return static_cast<uint32_t>(bytes[0]) << 24U | static_cast<uint32_t>(bytes[1]) << 16U |
         static_cast<uint32_t>(bytes[2]) << 8U | bytes[3];
}

void appendBig(Bytes &out, uint32_t value) {
  for (const unsigned shift : {24U, 16U, 8U, 0U}) {
    out.push_back(static_cast<uint8_t>(value >> shift));
  }
}

int paeth(int left, int above, int corner) {
  const int nearLeft = std::abs(above - corner);
  const int nearAbove = std::abs(left - corner);
  const int nearCorner = std::abs(left + above - 2 * corner);
  if (nearLeft <= nearAbove && nearLeft <= nearCorner) {
    return left;
  }
  return nearAbove <= nearCorner ? above : corner;
}

struct Header {
  Size size;
  int depth = 8;
  int colour = kColourRgba;

  [[nodiscard]] size_t samples() const {
    switch (colour) {
    case kColourGrey:
    case kColourPalette:
      return 1;
    case kColourGreyAlpha:
      return 2;
    case kColourRgb:
      return 3;
    case kColourRgba:
      return 4;
    default:
      refuse("its colours are of no kind");
    }
  }
  [[nodiscard]] size_t rowBytes() const {
    return (static_cast<size_t>(size.width) * samples() * static_cast<size_t>(depth) + 7) / 8;
  }
  // From a byte to the one of the pixel before it.
  [[nodiscard]] size_t step() const {
    return std::max<size_t>(samples() * static_cast<size_t>(depth) / 8, 1);
  }
};

struct Contents {
  Header header;
  // Each entry's colour with its alpha.
  std::array<std::array<uint8_t, 4>, 256> palette{};
  // The one grey or RGB that is clear, its samples as the file has them.
  std::optional<std::array<uint16_t, 3>> clear;
  // The compressed rows, in the file's pieces.
  std::vector<View> data;
};

Header headerOf(View data) {
  Header header{.size = {static_cast<int>(big(data, 0)), static_cast<int>(big(data, 4))},
                .depth = slice(data, 8, 1)[0],
                .colour = slice(data, 9, 1)[0]};
  constexpr uint32_t kMost = std::numeric_limits<int>::max() / 16;
  if (big(data, 0) == 0 || big(data, 4) == 0 || big(data, 0) > kMost || big(data, 4) > kMost) {
    refuse("its size is none");
  }
  const bool whole = header.depth == 8 || (header.depth == 16 && header.colour != kColourPalette);
  const bool packed =
      (header.depth == 1 || header.depth == 2 || header.depth == 4) && header.samples() == 1;
  if (!whole && !packed) {
    refuse("its colours are of no kind");
  }
  if (slice(data, 12, 1)[0] != 0) {
    refuse("it is interlaced");
  }
  return header;
}

Contents contentsOf(View file) {
  if (file.size() < kSignature.size() ||
      !std::equal(kSignature.begin(), kSignature.end(), file.begin())) {
    refuse("it is none");
  }
  Contents out;
  for (size_t at = kSignature.size();;) {
    const uint32_t size = big(file, at);
    const View name = slice(file, at + 4, 4);
    const std::string_view kind(reinterpret_cast<const char *>(name.data()), name.size());
    const View data = slice(file, at + kChunkHead, size);
    at += kChunkHead + size + kChunkTail;
    if (kind == "IHDR") {
      out.header = headerOf(data);
    } else if (kind == "PLTE") {
      for (size_t index = 0; index < std::min<size_t>(size / 3, 256); ++index) {
        out.palette[index] = {data[index * 3], data[index * 3 + 1], data[index * 3 + 2], 255};
      }
    } else if (kind == "tRNS" && out.header.colour == kColourPalette) {
      for (size_t index = 0; index < std::min<size_t>(size, 256); ++index) {
        out.palette[index][3] = data[index];
      }
    } else if (kind == "tRNS") {
      auto &clear = out.clear.emplace();
      for (size_t index = 0; index < out.header.samples(); ++index) {
        const View sample = slice(data, index * 2, 2);
        clear.at(index) = static_cast<uint16_t>((uint32_t{sample[0]} << 8U) | sample[1]);
      }
    } else if (kind == "IDAT") {
      out.data.push_back(data);
    } else if (kind == "IEND") {
      return out;
    }
  }
}

void unfilter(uint8_t filter, uint8_t *row, const uint8_t *above, size_t size, size_t step) {
  const auto left = [&](size_t at) {
    return at < step ? 0 : row[at - step];
  };
  const auto add = [&](size_t at, int value) {
    row[at] = static_cast<uint8_t>(row[at] + value);
  };
  switch (filter) {
  case 0:
    break;
  case kLeft:
    for (size_t at = step; at < size; ++at) {
      add(at, row[at - step]);
    }
    break;
  case kAbove:
    for (size_t at = 0; at < size; ++at) {
      add(at, above[at]);
    }
    break;
  case kMean:
    for (size_t at = 0; at < size; ++at) {
      add(at, (left(at) + above[at]) / 2);
    }
    break;
  case kPaeth:
    for (size_t at = 0; at < std::min(step, size); ++at) {
      add(at, above[at]);
    }
    for (size_t at = step; at < size; ++at) {
      add(at, paeth(row[at - step], above[at], above[at - step]));
    }
    break;
  default:
    refuse("a row is written in no way there is");
  }
}

// A row's samples as RGBA; of 16 bits a sample the high byte is kept, as Pillow does.
void expand(const Contents &png, const uint8_t *row, uint8_t *out) {
  const Header &header = png.header;
  const auto width = static_cast<size_t>(header.size.width);
  if (header.depth == 8 && header.colour == kColourRgba) {
    std::copy_n(row, width * 4, out);
    return;
  }
  const size_t samples = header.samples();
  const auto depth = static_cast<size_t>(header.depth);
  const auto sample = [&](size_t index) -> uint32_t {
    if (depth == 16) {
      return (uint32_t{row[index * 2]} << 8U) | row[index * 2 + 1];
    }
    const size_t bit = index * depth;
    return static_cast<uint32_t>(row[bit / 8] >> (8 - depth - bit % 8)) & ((1U << depth) - 1);
  };
  const auto level = [depth](uint32_t value) {
    return static_cast<uint8_t>(depth == 16 ? value >> 8U : value * 255 / ((1U << depth) - 1));
  };
  const auto clearSamples = png.clear.value_or(std::array<uint16_t, 3>{});
  for (size_t x = 0; x < width; ++x, out += 4) {
    if (header.colour == kColourPalette) {
      std::copy_n(png.palette[sample(x)].begin(), 4, out);
      continue;
    }
    const size_t colours = samples >= 3 ? 3 : 1;
    bool clear = png.clear.has_value();
    for (size_t channel = 0; channel < 3; ++channel) {
      const size_t from = std::min(channel, colours - 1);
      const uint32_t value = sample(x * samples + from);
      clear = clear && value == clearSamples[from];
      out[channel] = level(value);
    }
    const bool alpha = samples == colours + 1;
    out[3] = alpha ? level(sample(x * samples + colours)) : static_cast<uint8_t>(clear ? 0 : 255);
  }
}

// The rows out of their compression, one after another.
class Rows {
public:
  explicit Rows(const std::vector<View> &pieces) : pieces_(pieces) {
    if (inflateInit(&stream_) != Z_OK) {
      refuse("no memory");
    }
  }
  Rows(const Rows &) = delete;
  Rows &operator=(const Rows &) = delete;
  ~Rows() {
    inflateEnd(&stream_);
  }

  void read(Bytes &row) {
    stream_.next_out = row.data();
    stream_.avail_out = static_cast<uInt>(row.size());
    while (stream_.avail_out != 0) {
      if (stream_.avail_in == 0) {
        if (next_ == pieces_.size()) {
          refuse("it ends early");
        }
        // zlib does not write to its input.
        stream_.next_in = const_cast<Bytef *>(pieces_[next_].data());
        stream_.avail_in = static_cast<uInt>(pieces_[next_].size());
        ++next_;
        continue;
      }
      const int result = inflate(&stream_, Z_NO_FLUSH);
      if (result != Z_OK && !(result == Z_STREAM_END && stream_.avail_out == 0)) {
        refuse("its rows are damaged");
      }
    }
  }

private:
  const std::vector<View> &pieces_;
  size_t next_ = 0;
  z_stream stream_{};
};

// `row` by `filter`, into `out`; what it costs is less the nearer to 0 its bytes are.
uint64_t filtered(uint8_t filter, View row, const uint8_t *above, size_t step, uint8_t *out) {
  const size_t size = row.size();
  if (filter == kLeft) {
    std::copy_n(row.begin(), step, out);
    for (size_t at = step; at < size; ++at) {
      out[at] = static_cast<uint8_t>(row[at] - row[at - step]);
    }
  } else if (filter == kAbove) {
    for (size_t at = 0; at < size; ++at) {
      out[at] = static_cast<uint8_t>(row[at] - above[at]);
    }
  } else {
    for (size_t at = 0; at < step; ++at) {
      out[at] = static_cast<uint8_t>(row[at] - above[at]);
    }
    for (size_t at = step; at < size; ++at) {
      out[at] = static_cast<uint8_t>(row[at] - paeth(row[at - step], above[at], above[at - step]));
    }
  }
  uint64_t cost = 0;
  for (size_t at = 0; at < size; ++at) {
    cost += static_cast<uint64_t>(std::abs(static_cast<int8_t>(out[at])));
  }
  return cost;
}

struct Part {
  Bytes data;
  uLong checksum = 0;
  size_t size = 0;
};

// Rows `first` to `end` compressed; what follows them joins on at a byte.
Part compressed(const Image &image, int first, int end) {
  const auto step = static_cast<size_t>(image.channels);
  const size_t size = static_cast<size_t>(image.size.width) * step;
  const Bytes none(size);
  z_stream stream{};
  if (deflateInit2(&stream, kLevel, Z_DEFLATED, kRaw, MAX_MEM_LEVEL, Z_DEFAULT_STRATEGY) != Z_OK) {
    throw std::runtime_error("no memory to write a PNG");
  }
  Part part{.data = {}, .checksum = adler32(0, nullptr, 0), .size = 0};
  std::array<uint8_t, 1U << 16U> out{};
  const auto put = [&](Bytes &row, int flush) {
    stream.next_in = row.data();
    stream.avail_in = static_cast<uInt>(row.size());
    do {
      stream.next_out = out.data();
      stream.avail_out = out.size();
      deflate(&stream, flush);
      part.data.insert(part.data.end(), out.begin(), out.end() - stream.avail_out);
    } while (stream.avail_out == 0);
  };
  Bytes best(size + 1);
  Bytes tried(size + 1);
  for (int y = first; y < end; ++y) {
    uint64_t least = std::numeric_limits<uint64_t>::max();
    for (const uint8_t filter : kWrittenFilters) {
      tried[0] = filter;
      const uint64_t cost =
          filtered(filter, View(image.at(0, y), size), y == 0 ? none.data() : image.at(0, y - 1),
                   step, tried.data() + 1);
      if (cost < least) {
        least = cost;
        std::swap(best, tried);
      }
    }
    part.checksum = adler32(part.checksum, best.data(), static_cast<uInt>(best.size()));
    part.size += best.size();
    put(best, Z_NO_FLUSH);
  }
  Bytes nothing;
  put(nothing, end == image.size.height ? Z_FINISH : Z_FULL_FLUSH);
  deflateEnd(&stream);
  return part;
}

void appendChunk(Bytes &out, std::string_view name, View data) {
  appendBig(out, static_cast<uint32_t>(data.size()));
  const size_t start = out.size();
  out.insert(out.end(), name.begin(), name.end());
  out.insert(out.end(), data.begin(), data.end());
  appendBig(out, static_cast<uint32_t>(
                     crc32(0, out.data() + start, static_cast<uInt>(out.size() - start))));
}

} // namespace

Image readPng(View file) {
  const Contents png = contentsOf(file);
  const size_t size = png.header.rowBytes();
  Image out(png.header.size, 4);
  Rows rows(png.data);
  Bytes row(size + 1);
  Bytes above(size + 1);
  for (int y = 0; y < out.size.height; ++y) {
    rows.read(row);
    unfilter(row[0], row.data() + 1, above.data() + 1, size, png.header.step());
    expand(png, row.data() + 1, out.at(0, y));
    std::swap(row, above);
  }
  return out;
}

Image readPng(const std::filesystem::path &file) {
  return readPng(View(readFile(file)));
}

Bytes writePng(const Image &image) {
  if (image.channels != 4 && image.channels != 3) {
    throw std::invalid_argument("a PNG of neither RGB nor RGBA");
  }
  const int height = image.size.height;
  const size_t row = static_cast<size_t>(image.size.width) * static_cast<size_t>(image.channels);
  const int rows = static_cast<int>(kPart / std::max<size_t>(row, 1)) + 1;
  std::vector<int> starts;
  for (int y = 0; y < height; y += rows) {
    starts.push_back(y);
  }
  std::vector<Part> parts = each(starts, [&](int y) {
    return compressed(image, y, std::min(y + rows, height));
  });
  Bytes out(kSignature.begin(), kSignature.end());
  Bytes header;
  appendBig(header, static_cast<uint32_t>(image.size.width));
  appendBig(header, static_cast<uint32_t>(height));
  header.insert(header.end(),
                {8, static_cast<uint8_t>(image.channels == 4 ? kColourRgba : kColourRgb), 0, 0, 0});
  appendChunk(out, "IHDR", header);
  uLong checksum = adler32(0, nullptr, 0);
  for (Part &part : parts) {
    checksum = adler32_combine(checksum, part.checksum, static_cast<z_off_t>(part.size));
    if (&part == &parts.front()) {
      part.data.insert(part.data.begin(), kZlibHead.begin(), kZlibHead.end());
    }
    if (&part == &parts.back()) {
      appendBig(part.data, static_cast<uint32_t>(checksum));
    }
    appendChunk(out, "IDAT", part.data);
    part.data = {};
  }
  appendChunk(out, "IEND", {});
  return out;
}

} // namespace z3d::setup
