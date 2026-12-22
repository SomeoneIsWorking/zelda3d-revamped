#include "formats/xz.hpp"

#include "formats/unreadable.hpp"

#include <algorithm>
#include <limits>

namespace z3d::setup {
namespace {

constexpr size_t kPiece = size_t{1} << 18U;

void begun(lzma_ret result) {
  if (result != LZMA_OK) {
    throw Unreadable("its LZMA coder is not one this opens");
  }
}

} // namespace

XzReader::XzReader(std::istream &packed, uint64_t size)
    : packed_(packed), left_(size), input_(kPiece) {
  begun(lzma_stream_decoder(&stream_, std::numeric_limits<uint64_t>::max(), LZMA_CONCATENATED));
}

XzReader::XzReader(std::istream &packed, uint64_t size, const lzma_filter &coder)
    : packed_(packed), left_(size), input_(kPiece) {
  const std::array<lzma_filter, 2> coders{coder, {.id = LZMA_VLI_UNKNOWN, .options = nullptr}};
  begun(lzma_raw_decoder(&stream_, coders.data()));
}

XzReader::~XzReader() {
  lzma_end(&stream_);
}

size_t XzReader::read(std::span<uint8_t> out) {
  stream_.next_out = out.data();
  stream_.avail_out = out.size();
  while (stream_.avail_out != 0 && !ended_) {
    if (stream_.avail_in == 0 && left_ != 0) {
      const auto piece = static_cast<size_t>(std::min<uint64_t>(left_, input_.size()));
      if (!packed_.read(reinterpret_cast<char *>(input_.data()),
                        static_cast<std::streamsize>(piece))) {
        throw Unreadable("it is cut short");
      }
      left_ -= piece;
      stream_.next_in = input_.data();
      stream_.avail_in = piece;
    }
    const lzma_ret result = lzma_code(&stream_, left_ == 0 ? LZMA_FINISH : LZMA_RUN);
    ended_ = result == LZMA_STREAM_END;
    if (!ended_ && result != LZMA_OK) {
      throw Unreadable("its LZMA stream is damaged");
    }
  }
  return out.size() - stream_.avail_out;
}

} // namespace z3d::setup
