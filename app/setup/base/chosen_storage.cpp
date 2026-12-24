#include "base/player_storage.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <array>
#include <fcntl.h>
#include <stdexcept>
#include <streambuf>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace z3d::setup {
namespace {

const ChosenStorage *chosenStorage = nullptr;

const ChosenStorage &storage() {
  if (chosenStorage == nullptr) {
    throw std::logic_error("a chosen folder without the storage that opens it");
  }
  return *chosenStorage;
}

class Descriptor {
public:
  explicit Descriptor(int number) : number_(number) {
  }
  ~Descriptor() {
    if (number_ >= 0) {
      close(number_);
    }
  }
  Descriptor(const Descriptor &) = delete;
  Descriptor &operator=(const Descriptor &) = delete;
  Descriptor(Descriptor &&other) noexcept : number_(std::exchange(other.number_, -1)) {
  }
  Descriptor &operator=(Descriptor &&) = delete;
  [[nodiscard]] int number() const {
    return number_;
  }
  [[nodiscard]] uint64_t size() const {
    struct stat status{};
    if (fstat(number_, &status) != 0) {
      throw std::runtime_error("a chosen file has no size");
    }
    return static_cast<uint64_t>(status.st_size);
  }

private:
  int number_;
};

class DescriptorBuffer : public std::streambuf {
public:
  explicit DescriptorBuffer(Descriptor file) : file_(std::move(file)) {
  }

protected:
  int_type underflow() override {
    const ssize_t got = ::read(file_.number(), piece_.data(), piece_.size());
    if (got <= 0) {
      return traits_type::eof();
    }
    setg(piece_.data(), piece_.data(), piece_.data() + got);
    return traits_type::to_int_type(*gptr());
  }
  std::streamsize xsgetn(char *out, std::streamsize wanted) override {
    std::streamsize done = std::min<std::streamsize>(egptr() - gptr(), wanted);
    std::copy_n(gptr(), done, out);
    setg(eback(), gptr() + done, egptr());
    while (done < wanted) {
      const ssize_t got = ::read(file_.number(), out + done, static_cast<size_t>(wanted - done));
      if (got <= 0) {
        break;
      }
      done += got;
    }
    return done;
  }
  pos_type seekoff(off_type by, std::ios::seekdir from, std::ios::openmode which) override {
    if ((which & std::ios::in) == 0) {
      return {off_type(-1)};
    }
    // The descriptor stands at the buffer's end.
    if (from == std::ios::cur) {
      by -= egptr() - gptr();
    }
    const int whence = from == std::ios::beg   ? SEEK_SET
                       : from == std::ios::end ? SEEK_END
                                               : SEEK_CUR;
    const off64_t at = lseek64(file_.number(), by, whence);
    setg(nullptr, nullptr, nullptr);
    return {off_type(at)};
  }
  pos_type seekpos(pos_type to, std::ios::openmode which) override {
    return seekoff(off_type(to), std::ios::beg, which);
  }

private:
  Descriptor file_;
  std::array<char, 1 << 16> piece_{};
};

class DescriptorStream : public std::istream {
public:
  explicit DescriptorStream(Descriptor file) : std::istream(nullptr), buffer_(std::move(file)) {
    rdbuf(&buffer_);
  }

private:
  DescriptorBuffer buffer_;
};

} // namespace

void useChosenStorage(const ChosenStorage &storage) {
  chosenStorage = &storage;
}

PlayerFile openChosenFile(const std::filesystem::path &path) {
  Descriptor file(storage().open(lucent::text::utf8(path)));
  if (file.number() < 0) {
    return {};
  }
  const uint64_t size = file.size();
  return {.stream = std::make_unique<DescriptorStream>(std::move(file)), .size = size};
}

std::vector<std::filesystem::path> chosenFiles(const std::filesystem::path &folder) {
  std::vector<std::filesystem::path> found;
  for (const std::string &file : storage().files(lucent::text::utf8(folder))) {
    found.push_back(folder / file);
  }
  std::ranges::sort(found);
  return found;
}

ChosenBytes openChosenBytes(const std::filesystem::path &path) {
  const Descriptor file(storage().open(lucent::text::utf8(path)));
  if (file.number() < 0) {
    throw std::runtime_error("it cannot be opened");
  }
  const uint64_t size = file.size();
  if (size == 0) {
    return {};
  }
  void *const at = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, file.number(), 0);
  if (at == MAP_FAILED) {
    throw std::runtime_error("it cannot be read");
  }
  return {.mapped = {at,
                     [size](void *mapped) {
                       munmap(mapped, size);
                     }},
          .view = {static_cast<const uint8_t *>(at), size}};
}

} // namespace z3d::setup
