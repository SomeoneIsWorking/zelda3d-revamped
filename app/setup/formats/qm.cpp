#include "formats/qm.hpp"

#include "formats/markup.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <cstdio>
#include <stdexcept>

namespace z3d::setup::qm {
namespace {

constexpr std::array<uint8_t, 4> kMagic{'Q', 'M', 0, 0};
constexpr size_t kHeader = 0x10;
constexpr size_t kLanguages = 9;
// A message's number, its header's words, and each language's text: its place and size.
using Entry = std::array<uint32_t, 6 + kLanguages * 2>;
constexpr uint8_t kNewLine = 0x1C;

// Bytes of arguments after a control code (the game's table at 0x4D6708).
size_t argumentBytes(uint8_t code) {
  switch (code) {
  case 0x02:
  case 0x06:
  case 0x08:
  case 0x0A:
  case 0x0F:
  case 0x10:
  case 0x18:
  case 0x1D:
  case 0x23:
  case 0x24:
  case 0x26:
    return 1;
  case 0x03:
    return 2;
  case 0x11:
  case 0x25:
    return 3;
  case 0x1A:
    return 4;
  case 0x0D:
  case 0x0E:
    return 5;
  case 0x1B:
    return 6;
  default:
    return 0;
  }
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
    const auto code = read<uint8_t>(text, at + 1);
    const View arguments = slice(text, at + 2, argumentBytes(code));
    at += 2 + arguments.size();
    if (code == kNewLine) {
      out += '\n';
      continue;
    }
    std::array<char, 4> digits{};
    std::snprintf(digits.data(), digits.size(), "{%02X", code);
    out += digits.data();
    if (!arguments.empty()) {
      out += ':' + lucent::text::hex(arguments);
    }
    out += '}';
  }
  return out;
}

Bytes fromMarkup(std::string_view written) {
  Bytes out;
  markup::read(
      written, "",
      [&](std::string_view text) {
        out.insert(out.end(), text.begin(), text.end());
      },
      [&](const markup::Code &code) {
        out.push_back(markup::kPrefix);
        if (code.newLine) {
          out.push_back(kNewLine);
          return;
        }
        out.push_back(code.code);
        const auto arguments = lucent::text::from_hex(code.arguments);
        if (!arguments || arguments->size() != argumentBytes(code.code)) {
          markup::wrongCount(code, argumentBytes(code.code), "bytes");
        }
        out.insert(out.end(), arguments->begin(), arguments->end());
      });
  return out;
}

Messages Messages::parse(View data) {
  if (read<std::array<uint8_t, 4>>(data, 0) != kMagic) {
    throw std::runtime_error("not a QM message file");
  }
  Messages messages;
  messages.version = read<uint32_t>(data, 4);
  const auto count = read<uint32_t>(data, 8);
  for (size_t index = 0; index < count; ++index) {
    const auto entry = read<Entry>(data, kHeader + index * sizeof(Entry));
    Message message;
    message.number = entry[0];
    std::copy_n(entry.begin() + 1, message.words.size(), message.words.begin());
    for (size_t language = 0; language < kLanguages; ++language) {
      const size_t size = entry[7 + language * 2];
      if (size != 0) {
        const View text = slice(data, entry[6 + language * 2], size);
        message.texts.emplace(static_cast<int>(language), Bytes(text.begin(), text.end()));
      }
    }
    messages.entries.push_back(std::move(message));
  }
  return messages;
}

Bytes Messages::build() const {
  Bytes out;
  append(out, kMagic);
  append(out, std::array<uint32_t, 3>{version, static_cast<uint32_t>(entries.size()), 0});
  Bytes texts;
  const size_t base = kHeader + entries.size() * sizeof(Entry);
  for (const Message &message : entries) {
    Entry entry{message.number};
    std::copy(message.words.begin(), message.words.end(), entry.begin() + 1);
    for (const auto &[language, text] : message.texts) {
      const size_t place = 6 + static_cast<size_t>(language) * 2;
      if (!text.empty()) {
        entry.at(place) = static_cast<uint32_t>(base + texts.size());
        entry.at(place + 1) = static_cast<uint32_t>(text.size());
      }
      texts.insert(texts.end(), text.begin(), text.end());
      texts.resize((texts.size() + 3) / 4 * 4);
    }
    append(out, entry);
  }
  out.insert(out.end(), texts.begin(), texts.end());
  return out;
}

} // namespace z3d::setup::qm
