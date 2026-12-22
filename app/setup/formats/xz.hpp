// liblzma's decoder over a file read in pieces.
#pragma once

#include "base/bytes.hpp"

#include <lzma.h>

#include <cstdint>
#include <istream>

namespace z3d::setup {

class XzReader {
public:
  // `packed`'s next `size` bytes. For an .xz file.
  XzReader(std::istream &packed, uint64_t size);
  // The same for a raw stream of one LZMA or LZMA2 coder, as a .7z holds it.
  XzReader(std::istream &packed, uint64_t size, const lzma_filter &coder);
  ~XzReader();
  XzReader(const XzReader &) = delete;
  XzReader &operator=(const XzReader &) = delete;
  XzReader(XzReader &&) = delete;
  XzReader &operator=(XzReader &&) = delete;

  // Fills `out` as far as the stream goes; throws Unreadable for a damaged stream.
  size_t read(std::span<uint8_t> out);

private:
  std::istream &packed_;
  uint64_t left_;
  Bytes input_;
  lzma_stream stream_ = LZMA_STREAM_INIT;
  bool ended_ = false;
};

} // namespace z3d::setup
