#include "formats/gmsg.hpp"

#include "formats/markup.hpp"

#include <algorithm>
#include <cstdio>
#include <limits>
#include <stdexcept>

namespace z3d::setup::gmsg {
namespace {

constexpr std::array<uint8_t, 4> kMagic{'G', 'M', 'S', 'G'};
constexpr size_t kHeader = 0x10;
// A message's number, ten bytes, its text's place and size.
constexpr size_t kEntry = 20;
constexpr uint8_t kNewLine = 0x01;

// Words of arguments after a control code (the game's table at 0x63DCCC, where the plural's code
// 0x20 reads 4: one word, then both forms as strings in the text).
size_t argumentWords(uint16_t code) {
  switch (code) {
  case 0x11:
  case 0x15:
  case 0x1C:
  case 0x20:
  case 0x22:
  case 0x25:
  case 0x26:
  case 0x29:
  case 0x2A:
  case 0x2B:
  case 0x2D:
  case 0x2F:
  case 0x31:
  case 0x3A:
    return 1;
  case 0x32:
    return 2;
  case 0x3B:
    return 3;
  default:
    return 0;
  }
}

std::string hex(const char *format, uint16_t value) {
  std::array<char, 8> digits{};
  std::snprintf(digits.data(), digits.size(), format, value);
  return digits.data();
}

std::vector<uint16_t> words(std::string_view arguments) {
  std::vector<uint16_t> out;
  while (!arguments.empty()) {
    const std::string_view word = arguments.substr(0, arguments.find(','));
    arguments.remove_prefix(std::min(word.size() + 1, arguments.size()));
    if (word.empty()) {
      continue;
    }
    const uint32_t value = markup::hexValue(word);
    if (value > std::numeric_limits<uint16_t>::max()) {
      throw std::runtime_error("a message's argument is past 16 bits: " + std::string(word));
    }
    out.push_back(static_cast<uint16_t>(value));
  }
  return out;
}

} // namespace

std::string toMarkup(View text) {
  std::string out;
  for (size_t at = 0; at < text.size();) {
    if (text[at] != markup::kPrefix) {
      const std::string_view run = markup::textAt(text, at);
      out += run;
      at += run.size();
      continue;
    }
    at += 1 + (at + 1) % 2;
    const auto code = read<uint16_t>(text, at);
    at += 2;
    const size_t count = argumentWords(code);
    if (code == kNewLine) {
      out += '\n';
      continue;
    }
    out += '{' + hex("%02X", code);
    for (size_t index = 0; index < count; ++index, at += 2) {
      out += (index == 0 ? ':' : ',') + hex("%X", read<uint16_t>(text, at));
    }
    out += '}';
  }
  return out;
}

Bytes fromMarkup(std::string_view written) {
  Bytes out;
  markup::read(
      written, ",",
      [&](std::string_view text) {
        out.insert(out.end(), text.begin(), text.end());
      },
      [&](const markup::Code &code) {
        out.push_back(markup::kPrefix);
        out.resize((out.size() + 1) / 2 * 2);
        append(out, static_cast<uint16_t>(code.newLine ? kNewLine : code.code));
        if (code.newLine) {
          return;
        }
        const auto arguments = words(code.arguments);
        if (arguments.size() != argumentWords(code.code)) {
          markup::wrongCount(code, argumentWords(code.code), "words");
        }
        for (const uint16_t argument : arguments) {
          append(out, argument);
        }
      });
  return out;
}

Messages Messages::parse(View data) {
  if (read<std::array<uint8_t, 4>>(data, 0) != kMagic) {
    throw std::runtime_error("not a GMSG message file");
  }
  Messages messages;
  messages.version = read<uint32_t>(data, 4);
  messages.unknown = read<uint32_t>(data, 12);
  const auto count = read<uint32_t>(data, 8);
  for (size_t index = 0; index < count; ++index) {
    const View entry = slice(data, kHeader + index * kEntry, kEntry);
    const View text = slice(data, read<uint32_t>(entry, 12), read<uint32_t>(entry, 16));
    messages.entries.push_back({read<uint16_t>(entry, 0), read<std::array<uint8_t, 10>>(entry, 2),
                                Bytes(text.begin(), text.end())});
  }
  return messages;
}

Bytes Messages::build() const {
  Bytes out;
  append(out, kMagic);
  append(out, std::array<uint32_t, 3>{version, static_cast<uint32_t>(entries.size()), unknown});
  Bytes texts;
  const size_t base = kHeader + entries.size() * kEntry;
  for (const auto &[number, rest, text] : entries) {
    append(out, number);
    append(out, rest);
    append(out, std::array<uint32_t, 2>{static_cast<uint32_t>(base + texts.size()),
                                        static_cast<uint32_t>(text.size())});
    texts.insert(texts.end(), text.begin(), text.end());
    texts.resize((texts.size() + 3) / 4 * 4);
  }
  out.insert(out.end(), texts.begin(), texts.end());
  return out;
}

} // namespace z3d::setup::gmsg
