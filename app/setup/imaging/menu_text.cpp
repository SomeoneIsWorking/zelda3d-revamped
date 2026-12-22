#include "imaging/menu_text.hpp"

#include "formats/markup.hpp"

#include <lucent/text.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace z3d::setup {
namespace {

// Past MM3D's last message (0x6132 in its US files), which keeps the files' numbers rising; a table
// sets its own.
constexpr int64_t kFirst = 0x7000;
// GMSG's codes of a page: colour, instant text and the box's end; its opening and its waits.
constexpr std::array<uint8_t, 7> kPageDropped{0x3A, 0x37, 0x2C, 0x00, 0x27, 0x28, 0x31};
constexpr std::array<uint8_t, 4> kTitleDropped{0x3A, 0x37, 0x2C, 0x00};
constexpr std::string_view kPageBreak = "{02}";
// What the game fills in before printing an event's title.
constexpr std::string_view kCounter = "({1E})";
// schedule.scd's header (decomp/mm3d docs/ui.md "The notebook's data"): the event count's byte,
// then where the events start.
constexpr size_t kEventCount = 4;
constexpr size_t kEvents = 8;

uint32_t number(const json::Value &entry, std::string_view key) {
  return static_cast<uint32_t>(json::integer(json::at(entry, key)));
}

const json::Array &entries(const json::Value &table, std::string_view key) {
  static const json::Array none;
  const json::Value *found = table.find(key);
  return found == nullptr ? none : json::array(*found);
}

void add(Markups &messages, uint32_t number, std::string markup) {
  if (!messages.emplace(number, std::move(markup)).second) {
    throw std::runtime_error("two of our messages have the number " + std::to_string(number));
  }
}

const std::string &messageOf(const Markups &file, uint32_t number) {
  const auto found = file.find(number);
  if (found == file.end()) {
    throw std::runtime_error("the game has no message " + std::to_string(number));
  }
  return found->second;
}

std::string without(std::string_view markup, std::span<const uint8_t> dropped) {
  std::string out;
  markup::read(
      markup, ",",
      [&out](std::string_view text) {
        out += text;
      },
      [&](const markup::Code &code) {
        if (code.newLine || std::ranges::find(dropped, code.code) == dropped.end()) {
          out += code.written;
        }
      });
  return out;
}

std::string trimmed(std::string_view text) {
  return std::string(lucent::text::trim(text));
}

// The second page of a message: a "You learned" message's description.
std::string page(std::string_view markup) {
  const std::string text = without(markup, kPageDropped);
  const size_t start = text.find(kPageBreak);
  if (start == std::string::npos) {
    throw std::runtime_error("the message has no second page");
  }
  const std::string_view second = std::string_view(text).substr(start + kPageBreak.size());
  return trimmed(second.substr(0, second.find(kPageBreak)));
}

std::string title(std::string_view markup) {
  std::string text = without(markup, kTitleDropped);
  while (true) {
    const size_t counter = text.find(kCounter);
    if (counter == std::string::npos) {
      return text;
    }
    const size_t end = text.find_last_not_of(" \n", counter == 0 ? 0 : counter - 1);
    const size_t start = counter == 0 || end == std::string::npos ? 0 : end + 1;
    text.erase(start, counter + kCounter.size() - start);
  }
}

// A note's prompt icon: GMSG's code 25, or the entry's own (QM, whose arguments are two digits).
std::string icon(const json::Value &entry, size_t note) {
  const auto value =
      static_cast<unsigned>(json::integer(json::array(json::at(entry, "icons")).at(note)));
  std::array<char, 16> text{};
  if (const json::Value *code = entry.find("code")) {
    std::snprintf(text.data(), text.size(), "{%02X:%02x}",
                  static_cast<unsigned>(json::integer(*code)), value);
  } else {
    std::snprintf(text.data(), text.size(), "{25:%X}", value);
  }
  return text.data();
}

// The song table's row of each entry of the game's song list, or the rows the table names where the
// game has no such list.
std::vector<size_t> songRows(const json::Value &entry, const Symbols &symbols, View code) {
  std::vector<size_t> rows;
  if (const json::Value *named = entry.find("rows")) {
    for (const json::Value &row : json::array(*named)) {
      rows.push_back(static_cast<size_t>(json::integer(row)));
    }
    return rows;
  }
  const int64_t base = symbols.define("OCARINA_LIST_SONG_BASE");
  const View listed = slice(code, symbols.global("gOcarinaListSongs") - kCodeBase,
                            static_cast<size_t>(symbols.define("OCARINA_LIST_SONGS")));
  for (const uint8_t song : listed) {
    rows.push_back(static_cast<size_t>(song - base));
  }
  return rows;
}

// Each song's notes, a count and then the notes in the game's table, and each note's icon alone.
void addNotes(Markups &messages, const json::Value &entry, const Symbols &symbols, View code) {
  const auto size = static_cast<size_t>(symbols.define("OCARINA_SONG_BUTTONS_SIZE"));
  const size_t songs = symbols.global("gOcarinaSongButtons") - kCodeBase;
  uint32_t next = number(entry, "first");
  for (const size_t song : songRows(entry, symbols, code)) {
    const size_t row = songs + song * size;
    std::string markup;
    for (const uint8_t note : slice(code, row + 1, read<uint8_t>(code, row))) {
      markup += icon(entry, note);
    }
    add(messages, next++, std::move(markup));
  }
  next = number(entry, "pitch_first");
  for (size_t note = 0; note < json::array(json::at(entry, "icons")).size(); ++note) {
    add(messages, next++, icon(entry, note));
  }
}

} // namespace

MenuText::MenuText(const Kit &kit, std::string_view game, View code, ReadGame read) {
  const std::string file = "patch/" + std::string(game) + "/menu_text.json";
  if (!kit.has(file)) {
    return;
  }
  table_ = kit.table(file);
  const Symbols symbols = kit.symbols(game);
  for (const json::Value &entry : entries(table_, "notes")) {
    addNotes(notes_, entry, symbols, code);
  }
  for (const json::Value &entry : entries(table_, "titles")) {
    const Bytes schedule = read(json::string(json::at(entry, "file")));
    const size_t size = symbols.size("ScheduleEvent");
    const size_t title = symbols.offset("ScheduleEvent.title");
    for (uint32_t event = 0; event < setup::read<uint8_t>(schedule, kEventCount); ++event) {
      titles_.emplace(number(entry, "first") + event,
                      setup::read<uint32_t>(schedule, kEvents + event * size + title));
    }
  }
}

bool MenuText::empty() const {
  return entries(table_, "message").empty();
}

uint32_t MenuText::like() const {
  return number(table_, "like");
}

Markups MenuText::messages(std::string_view language, const Markups &file,
                           std::span<const uint8_t> dropped) const {
  Markups out = notes_;
  auto next = static_cast<uint32_t>(json::integer(table_, "first", kFirst));
  for (const json::Value &message : entries(table_, "message")) {
    add(out, next++, json::string(json::at(message, language)));
  }
  for (const json::Value &list : entries(table_, "list")) {
    next = number(list, "first");
    for (const json::Value &entry : entries(list, "entries")) {
      if (entry.find("page_of") != nullptr) {
        add(out, next++, page(messageOf(file, number(entry, "page_of"))));
      } else if (entry.find("plain_of") != nullptr) {
        add(out, next++, trimmed(without(messageOf(file, number(entry, "plain_of")), dropped)));
      } else {
        add(out, next++, json::string(json::at(entry, language)));
      }
    }
  }
  for (const auto &[ours, theirs] : titles_) {
    add(out, ours, title(messageOf(file, theirs)));
  }
  for (const json::Value &split : entries(table_, "split")) {
    for (uint32_t index = 0; index < number(split, "count"); ++index) {
      const auto found = file.find(number(split, "source") + index);
      if (found == file.end()) {
        continue;
      }
      // Its first line, and the rest.
      const std::string text = without(found->second, dropped);
      const size_t line = text.find('\n');
      add(out, number(split, "name_first") + index, trimmed(text.substr(0, line)));
      add(out, number(split, "description_first") + index,
          line == std::string::npos ? std::string() : text.substr(line + 1));
    }
  }
  return out;
}

} // namespace z3d::setup
