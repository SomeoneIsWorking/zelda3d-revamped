// The core's state as a stream of pieces: std::streambufs over a function that takes bytes or gives
// them, so that a state goes to a file and back without being held in memory.
#pragma once

#include <cstddef>
#include <functional>
#include <span>
#include <streambuf>
#include <utility>
#include <vector>

namespace z3d::app {

using PutBytes = std::function<void(std::span<const std::byte>)>;
// The next bytes; fewer than asked only at the end.
using GetBytes = std::function<size_t(std::span<std::byte>)>;

// flush() hands on what is left: what the function throws would be lost in a destructor.
class PutStream final : public std::streambuf {
public:
  explicit PutStream(PutBytes put) : put_(std::move(put)), held_(kPiece) {
    setp(held_.data(), held_.data() + held_.size());
  }
  void flush() {
    const std::span<const char> bytes(pbase(), static_cast<size_t>(pptr() - pbase()));
    setp(held_.data(), held_.data() + held_.size());
    if (!bytes.empty()) {
      put_(std::as_bytes(bytes));
    }
  }

protected:
  int_type overflow(int_type letter) override {
    flush();
    if (!traits_type::eq_int_type(letter, traits_type::eof())) {
      *pptr() = traits_type::to_char_type(letter);
      pbump(1);
    }
    return traits_type::not_eof(letter);
  }
  std::streamsize xsputn(const char *bytes, std::streamsize count) override {
    if (count < epptr() - pptr()) {
      return std::streambuf::xsputn(bytes, count);
    }
    flush();
    put_(std::as_bytes(std::span(bytes, static_cast<size_t>(count))));
    return count;
  }

private:
  static constexpr size_t kPiece = 1U << 16U;
  PutBytes put_;
  std::vector<char> held_;
};

class GetStream final : public std::streambuf {
public:
  explicit GetStream(GetBytes get) : get_(std::move(get)), held_(kPiece) {
  }

protected:
  int_type underflow() override {
    const size_t got = get_(std::as_writable_bytes(std::span(held_)));
    setg(held_.data(), held_.data(), held_.data() + got);
    return got == 0 ? traits_type::eof() : traits_type::to_int_type(*gptr());
  }

private:
  static constexpr size_t kPiece = 1U << 16U;
  GetBytes get_;
  std::vector<char> held_;
};

} // namespace z3d::app
