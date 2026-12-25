#include "formats/sevenzip.hpp"

#include "formats/unpacked_file.hpp"
#include "formats/unreadable.hpp"
#include "formats/xz.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <memory>
#include <numeric>
#include <string>

namespace z3d::setup::sevenzip {
namespace {

constexpr std::array<uint8_t, 6> kSignature{'7', 'z', 0xBC, 0xAF, 0x27, 0x1C};
constexpr size_t kSignatureSize = 32;
constexpr size_t kPiece = size_t{1} << 18U;
// A header past this is no mod's.
constexpr uint64_t kLargestHeader = uint64_t{1} << 28U;

// Property ids (7zFormat.txt).
constexpr uint8_t kEnd = 0x00;
constexpr uint8_t kHeader = 0x01;
constexpr uint8_t kMainStreams = 0x04;
constexpr uint8_t kFilesInfo = 0x05;
constexpr uint8_t kPackInfo = 0x06;
constexpr uint8_t kUnpackInfo = 0x07;
constexpr uint8_t kSubStreams = 0x08;
constexpr uint8_t kSize = 0x09;
constexpr uint8_t kCrc = 0x0A;
constexpr uint8_t kFolder = 0x0B;
constexpr uint8_t kCodersUnpackSize = 0x0C;
constexpr uint8_t kNumUnpackStream = 0x0D;
constexpr uint8_t kEmptyStream = 0x0E;
constexpr uint8_t kNames = 0x11;
constexpr uint8_t kEncodedHeader = 0x17;

struct Folder {
  Bytes coder;
  Bytes properties;
  uint64_t size = 0;
  bool hasCrc = false;
  // Its files' sizes, in order.
  std::vector<uint64_t> files;
};

struct Streams {
  uint64_t start = 0;
  std::vector<uint64_t> packed;
  std::vector<Folder> folders;
};

class Reader {
public:
  explicit Reader(Bytes data) : data_(std::move(data)) {
  }
  uint8_t byte() {
    return take(1)[0];
  }
  View take(uint64_t count) {
    if (count > data_.size() - at_) {
      throw Unreadable("its header is cut short");
    }
    const View taken = View(data_).subspan(at_, count);
    at_ += count;
    return taken;
  }
  // The first byte's high ones count the bytes that follow, its other bits are the value's top.
  uint64_t number() {
    const uint32_t first = byte();
    uint64_t value = 0;
    uint32_t mask = 0x80;
    for (uint32_t extra = 0; extra < 8; ++extra, mask >>= 1U) {
      if ((first & mask) == 0) {
        return value | (uint64_t{first & (mask - 1U)} << (8U * extra));
      }
      value |= uint64_t{byte()} << (8U * extra);
    }
    return value;
  }
  // A count of things that each take a byte or a bit of the header, which bounds it.
  size_t count() {
    const uint64_t value = number();
    if (value / 8 > data_.size()) {
      throw Unreadable("its header is damaged");
    }
    return value;
  }
  std::vector<uint64_t> numbers(size_t count) {
    std::vector<uint64_t> out(count);
    for (uint64_t &value : out) {
      value = number();
    }
    return out;
  }
  std::vector<bool> bits(size_t count) {
    std::vector<bool> out(count);
    uint32_t current = 0;
    for (size_t index = 0; index < count; ++index) {
      if (index % 8 == 0) {
        current = byte();
      }
      out[index] = ((current << (index % 8)) & 0x80U) != 0;
    }
    return out;
  }
  // Steps over `count` CRCs; which of them there are.
  std::vector<bool> digests(size_t count) {
    std::vector<bool> defined = byte() != 0 ? std::vector<bool>(count, true) : bits(count);
    (void)take(4 * static_cast<uint64_t>(std::count(defined.begin(), defined.end(), true)));
    return defined;
  }

private:
  Bytes data_;
  size_t at_ = 0;
};

void readPackInfo(Reader &reader, Streams &streams) {
  streams.start = reader.number();
  const size_t count = reader.count();
  for (uint8_t part = reader.byte(); part != kEnd; part = reader.byte()) {
    if (part == kSize) {
      streams.packed = reader.numbers(count);
    } else if (part == kCrc) {
      (void)reader.digests(count);
    } else {
      throw Unreadable("its packed streams have a property this does not know");
    }
  }
}

Folder readFolder(Reader &reader) {
  if (reader.number() != 1) {
    throw Unreadable("a folder has more than one coder (a filter)");
  }
  const uint32_t flags = reader.byte();
  const View coder = reader.take(flags & 0x0FU);
  if ((flags & 0x10U) != 0) {
    throw Unreadable("a coder has more than one stream");
  }
  Folder folder;
  folder.coder.assign(coder.begin(), coder.end());
  if ((flags & 0x20U) != 0) {
    const View properties = reader.take(reader.number());
    folder.properties.assign(properties.begin(), properties.end());
  }
  return folder;
}

void readUnpackInfo(Reader &reader, Streams &streams) {
  if (reader.byte() != kFolder) {
    throw Unreadable("it has no folders");
  }
  const size_t count = reader.count();
  if (reader.byte() != 0) {
    throw Unreadable("its folders are external");
  }
  for (size_t index = 0; index < count; ++index) {
    streams.folders.push_back(readFolder(reader));
  }
  if (reader.byte() != kCodersUnpackSize) {
    throw Unreadable("it has no unpacked sizes");
  }
  for (Folder &folder : streams.folders) {
    folder.size = reader.number();
    folder.files = {folder.size};
  }
  for (uint8_t part = reader.byte(); part != kEnd; part = reader.byte()) {
    if (part != kCrc) {
      throw Unreadable("its folders have a property this does not know");
    }
    const auto defined = reader.digests(count);
    for (size_t index = 0; index < count; ++index) {
      streams.folders[index].hasCrc = defined[index];
    }
  }
}

void readSubStreams(Reader &reader, Streams &streams) {
  uint8_t part = reader.byte();
  if (part == kNumUnpackStream) {
    for (Folder &folder : streams.folders) {
      folder.files.assign(reader.count(), 0);
    }
    part = reader.byte();
  }
  const bool sized = part == kSize;
  size_t digests = 0;
  for (Folder &folder : streams.folders) {
    if (folder.files.size() != 1 || !folder.hasCrc) {
      digests += folder.files.size();
    }
    if (folder.files.empty()) {
      continue;
    }
    if (folder.files.size() > 1 && !sized) {
      throw Unreadable("its files have no sizes");
    }
    // The last file's size is what the others leave.
    uint64_t left = folder.size;
    for (size_t file = 0; file + 1 < folder.files.size(); ++file) {
      folder.files[file] = reader.number();
      if (folder.files[file] > left) {
        throw Unreadable("its files are larger than their folder");
      }
      left -= folder.files[file];
    }
    folder.files.back() = left;
  }
  if (sized) {
    part = reader.byte();
  }
  for (; part != kEnd; part = reader.byte()) {
    if (part != kCrc) {
      throw Unreadable("its files' streams have a property this does not know");
    }
    (void)reader.digests(digests);
  }
}

Streams readStreams(Reader &reader) {
  Streams streams;
  for (uint8_t kind = reader.byte(); kind != kEnd; kind = reader.byte()) {
    switch (kind) {
    case kPackInfo:
      readPackInfo(reader, streams);
      break;
    case kUnpackInfo:
      readUnpackInfo(reader, streams);
      break;
    case kSubStreams:
      readSubStreams(reader, streams);
      break;
    default:
      throw Unreadable("its streams have a property this does not know");
    }
  }
  if (streams.packed.size() != streams.folders.size()) {
    throw Unreadable("its folders do not match its streams");
  }
  return streams;
}

// One folder's bytes, unpacked in their order.
class FolderReader {
public:
  FolderReader(std::istream &archive, const Folder &folder, uint64_t packed)
      : reader_(archive, packed, coder(folder)) {
  }
  void fill(std::span<uint8_t> out) {
    if (reader_.read(out) != out.size()) {
      throw Unreadable("a folder unpacks short");
    }
  }

private:
  const lzma_filter &coder(const Folder &folder) {
    // Every option at a value it can have; the folder's own come over them.
    if (lzma_lzma_preset(&options_, LZMA_PRESET_DEFAULT) != 0) {
      throw Unreadable("no LZMA options");
    }
    const View properties = folder.properties;
    if (folder.coder == Bytes{0x21} && properties.size() == 1) {
      const uint32_t size = properties[0];
      options_.dict_size = size >= 40 ? 0xFFFFFFFFU : (2U | (size & 1U)) << (size / 2U + 11U);
      filter_.id = LZMA_FILTER_LZMA2;
    } else if (folder.coder == Bytes{0x03, 0x01, 0x01} && properties.size() == 5) {
      const uint32_t settings = properties[0];
      options_.lc = settings % 9U;
      options_.lp = settings / 9U % 5U;
      options_.pb = settings / 45U;
      options_.dict_size = setup::read<uint32_t>(properties, 1);
      filter_.id = LZMA_FILTER_LZMA1;
    } else {
      throw Unreadable("a folder's coder is not LZMA or LZMA2");
    }
    filter_.options = &options_;
    return filter_;
  }

  lzma_options_lzma options_;
  lzma_filter filter_{};
  XzReader reader_;
};

// Calls work(folder, reader) for each folder.
template <typename Work>
void eachFolder(std::istream &archive, const Streams &streams, const Work &work) {
  uint64_t at = kSignatureSize + streams.start;
  for (size_t index = 0; index < streams.folders.size(); ++index) {
    archive.clear();
    archive.seekg(static_cast<std::streamoff>(at));
    FolderReader reader(archive, streams.folders[index], streams.packed[index]);
    work(streams.folders[index], reader);
    at += streams.packed[index];
  }
}

struct Listing {
  Streams streams;
  std::vector<std::string> names;
  // Which names have no bytes: folders and empty files.
  std::vector<bool> empty;
};

std::vector<std::string> readNames(Reader &reader, size_t count) {
  if (reader.byte() != 0) {
    throw Unreadable("its names are external");
  }
  std::vector<std::string> names;
  std::u16string name;
  while (names.size() < count) {
    const auto unit = setup::read<char16_t>(reader.take(2), 0);
    if (unit != 0) {
      name += unit == u'\\' ? u'/' : unit;
      continue;
    }
    names.push_back(lucent::text::utf16_to_utf8(name));
    name.clear();
  }
  return names;
}

void readFiles(Reader &reader, Listing &listing) {
  const size_t count = reader.count();
  listing.empty.assign(count, false);
  for (uint8_t property = reader.byte(); property != kEnd; property = reader.byte()) {
    const View body = reader.take(reader.number());
    Reader inside(Bytes(body.begin(), body.end()));
    if (property == kEmptyStream) {
      listing.empty = inside.bits(count);
    } else if (property == kNames) {
      listing.names = readNames(inside, count);
    }
  }
  if (listing.names.size() != count) {
    throw Unreadable("its files have no names");
  }
}

Bytes headerOf(std::istream &archive) {
  std::array<uint8_t, kSignatureSize> start{};
  archive.read(reinterpret_cast<char *>(start.data()), start.size());
  if (!archive || !std::equal(kSignature.begin(), kSignature.end(), start.begin())) {
    throw Unreadable("it is not a 7z archive");
  }
  const auto offset = setup::read<uint64_t>(start, 12);
  const auto size = setup::read<uint64_t>(start, 20);
  if (size > kLargestHeader) {
    throw Unreadable("its header is damaged");
  }
  Bytes header(size);
  archive.seekg(static_cast<std::streamoff>(kSignatureSize + offset));
  archive.read(reinterpret_cast<char *>(header.data()), static_cast<std::streamsize>(size));
  if (!archive) {
    throw Unreadable("it is cut short");
  }
  return header;
}

Listing listingOf(std::istream &archive) {
  auto reader = std::make_unique<Reader>(headerOf(archive));
  uint8_t kind = reader->byte();
  if (kind == kEncodedHeader) {
    Bytes header;
    eachFolder(archive, readStreams(*reader), [&](const Folder &folder, FolderReader &from) {
      if (folder.size > kLargestHeader) {
        throw Unreadable("its header is damaged");
      }
      header.resize(folder.size);
      from.fill(header);
    });
    reader = std::make_unique<Reader>(std::move(header));
    kind = reader->byte();
  }
  if (kind != kHeader) {
    throw Unreadable("its header is of a kind this does not know");
  }
  Listing listing;
  for (uint8_t part = reader->byte(); part != kEnd; part = reader->byte()) {
    if (part == kMainStreams) {
      listing.streams = readStreams(*reader);
    } else if (part == kFilesInfo) {
      readFiles(*reader, listing);
    } else {
      throw Unreadable("its header has a property this does not know");
    }
  }
  return listing;
}

} // namespace

std::vector<std::string> names(std::istream &archive) {
  return listingOf(archive).names;
}

void extract(std::istream &archive, const std::filesystem::path &target) {
  const Listing listing = listingOf(archive);
  std::vector<std::string> names;
  for (size_t index = 0; index < listing.names.size(); ++index) {
    if (!listing.empty[index]) {
      names.push_back(listing.names[index]);
    }
  }
  const size_t files =
      std::accumulate(listing.streams.folders.begin(), listing.streams.folders.end(), size_t{0},
                      [](size_t sum, const Folder &folder) {
                        return sum + folder.files.size();
                      });
  if (files != names.size()) {
    throw Unreadable("its files do not match its streams");
  }
  std::filesystem::create_directories(target);
  auto name = names.begin();
  Bytes piece(kPiece);
  eachFolder(archive, listing.streams, [&](const Folder &folder, FolderReader &from) {
    for (uint64_t left : folder.files) {
      UnpackedFile unpacked(target, *name++);
      while (left != 0) {
        const auto part =
            std::span(piece).first(static_cast<size_t>(std::min<uint64_t>(left, piece.size())));
        from.fill(part);
        unpacked.write(part);
        left -= part.size();
      }
      unpacked.close();
    }
  });
}

} // namespace z3d::setup::sevenzip
