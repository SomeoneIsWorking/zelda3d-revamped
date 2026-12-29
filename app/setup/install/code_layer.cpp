#include "install/code_layer.hpp"

#include "base/file.hpp"
#include "formats/bps.hpp"
#include "formats/ctr.hpp"
#include "formats/ips.hpp"

#include <algorithm>
#include <charconv>
#include <format>
#include <stdexcept>
#include <utility>

namespace z3d::setup {
namespace {

constexpr uint32_t kPage = 0x1000;
constexpr size_t kBssSize = 0x3C;

uint32_t pages(uint32_t size) {
  return (size + kPage - 1) & ~(kPage - 1);
}

Bytes fromHex(std::string_view text) {
  Bytes data(text.size() / 2);
  for (size_t i = 0; i < data.size(); ++i) {
    const char *digits = text.data() + i * 2;
    if (std::from_chars(digits, digits + 2, data[i], 16).ptr != digits + 2) {
      throw std::runtime_error("the kit's hooks are not hex");
    }
  }
  return data;
}

} // namespace

Bytes baseCode(const std::string &file, View patch, View vanilla) {
  return file.ends_with(".bps") ? bps::apply(patch, vanilla)
                                : ips::apply(ips::parse(patch), vanilla);
}

CodeLayer codeLayer(const Kit &kit, const GameSet &set, Bytes code, Bytes exheader) {
  const std::string built = "prebuilt/" + std::string(set.game->name);
  const json::Value hooks = kit.table(built + "/hooks.json");
  const auto header = ctr::Exheader::parse(exheader);
  const uint32_t dataEnd = header.data.address + header.data.pages * kPage;
  const uint32_t payload = dataEnd + pages(header.bssSize);
  const auto builtFor = json::integer(json::at(hooks, "payload"));
  if (payload != set.payload || payload != builtFor) {
    throw std::runtime_error(std::format(
        "the code leaves 0x{:X} for our patch, the set says 0x{:X} and the patch 0x{:X}", payload,
        set.payload, builtFor));
  }
  for (const auto &[offset, original] : json::object(json::at(hooks, "expected"))) {
    const Bytes replaced = fromHex(json::string(original));
    const size_t at = std::stoul(offset);
    if (!std::ranges::equal(slice(code, at, replaced.size()), replaced)) {
      throw std::runtime_error(std::format(
          "0x{:08X} in the code is not the instruction our hook replaces", at + kCodeBase));
    }
  }
  const auto payloadEnd = static_cast<uint32_t>(json::integer(json::at(hooks, "payload_end")));
  write(exheader, kBssSize, pages(payloadEnd - dataEnd));
  return {.code = std::move(code),
          .patch = readFile(kit.path(built + "/code.ips")),
          .exheader = std::move(exheader)};
}

} // namespace z3d::setup
