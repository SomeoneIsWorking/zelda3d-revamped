#include "formats/mod_download.hpp"

#include "base/file.hpp"
#include "base/refused.hpp"
#include "formats/archive.hpp"
#include "formats/digest.hpp"
#include "formats/utf8_path.hpp"

#include <lucent/http_client.h>
#include <lucent/p2p/tls_stream.h>
#include <lucent/url.h>

#include <stdexcept>

namespace z3d::setup::mod_download {
namespace {

namespace fs = std::filesystem;

constexpr int kHops = 5;
constexpr size_t kLargest = size_t{1} << 28U;

// The network's or the server's doing.
struct Failed : std::runtime_error {
  using std::runtime_error::runtime_error;
};

Bytes get(const std::string &address) {
  std::string at = address;
  for (int hop = 0; hop <= kHops; ++hop) {
    const auto url = lucent::net::parse_url(at);
    if (!url || url->scheme != "https") {
      throw Failed(at + " is not an https address");
    }
    std::string error;
    const auto stream = lucent::p2p::connect_stream(*url, {}, error);
    lucent::http::FetchResult result;
    const lucent::http::FetchRequest request{.method = "GET",
                                             .target = url->target,
                                             .headers = "User-Agent: z3d-setup\r\n",
                                             .body = std::nullopt,
                                             .max_body = kLargest};
    if (!stream || !lucent::http::fetch(*stream, url->authority(), request, result, error)) {
      throw Failed(url->host + ": " + error);
    }
    if (result.status == 200) {
      return {result.body.begin(), result.body.end()};
    }
    if (result.status < 300 || result.status >= 400 || result.location.empty()) {
      throw Failed(url->host + " answered " + std::to_string(result.status));
    }
    at = result.location.starts_with('/') && !result.location.starts_with("//")
             ? "https://" + url->authority() + result.location
             : result.location;
  }
  throw Failed(address + " leads on too many times");
}

[[noreturn]] void refuseOther(const std::string &what) {
  throw Refused("The download of " + what + " is not the one this setup was made for");
}

// The mod fetched into `work`, and the folder there that is the mod.
fs::path fetchInto(const fs::path &work, const Download &download) {
  if (!download.files.empty()) {
    const fs::path mod = work / "mod";
    for (const auto &[path, address] : download.files) {
      writeFile(mod / utf8Path(path), get(address));
    }
    return mod;
  }
  const Bytes data = get(download.archive);
  if (sha256(data) != download.digest) {
    refuseOther(download.archive);
  }
  const fs::path archive =
      work / utf8Path(std::string_view(download.archive).substr(download.archive.rfind('/') + 1));
  writeFile(archive, data);
  unpackArchive(archive, work / "unpacked");
  return work / "unpacked" / utf8Path(download.folder);
}

// A folder that goes with its scope.
class Work {
public:
  explicit Work(fs::path path) : path_(std::move(path)) {
    fs::remove_all(path_);
    fs::create_directories(path_);
  }
  ~Work() {
    std::error_code left;
    fs::remove_all(path_, left);
  }
  Work(const Work &) = delete;
  Work &operator=(const Work &) = delete;
  Work(Work &&) = delete;
  Work &operator=(Work &&) = delete;
  [[nodiscard]] const fs::path &path() const {
    return path_;
  }

private:
  fs::path path_;
};

} // namespace

fs::path fetched(const fs::path &target, const source_check::Source &source,
                 std::string_view anchor, const std::map<std::string, std::string> &expected,
                 const Download &download, const Say &say) {
  try {
    return source_check::findFiles({.folders = {target}, .except = {}}, source, anchor, expected);
  } catch (const Refused &) {
    say("Downloading " + source.name.substr(0, source.name.find(" (")));
  }
  fs::path partial = target;
  partial += ".partial";
  const Work work(partial);
  fs::path mod;
  try {
    mod = fetchInto(work.path(), download);
  } catch (const Failed &error) {
    throw Refused(source.name + " could not be downloaded\n" + error.what() + "\nGet it from " +
                  source.origin + "\nand leave it in your games folder");
  }
  try {
    (void)source_check::findFiles({.folders = {mod}, .except = {}}, source, anchor, expected);
  } catch (const Refused &) {
    refuseOther(source.name);
  }
  fs::remove_all(target);
  fs::rename(mod, target);
  return target;
}

} // namespace z3d::setup::mod_download
