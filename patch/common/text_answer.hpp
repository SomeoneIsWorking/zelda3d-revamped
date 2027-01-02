// A text's answers for a finger: how many there are, where their rows are and their words go to the
// app, and the one it says was tapped is chosen and confirmed as the pad would
// (tools/z3dmods/slot_link.py "answers"). On touch, where the app has them as buttons, the box
// draws its letters up to the first answer's only.
#pragma once

#include "slot_link.hpp"

#include <stdint.h>

namespace z3dmods {

// The letters of the text box as the game lays them out, by line.
class TextLines {
public:
  // Before the game places one: after `before` others of its text, with the pen at (x, y).
  void letter(int32_t before, int32_t x, int32_t y, uint32_t character) {
    // A text laid out again starts over, above or left of where the last letter was.
    if (before == 0 || y < y_ || (y == y_ && x < x_ - kBack)) {
      count_ = 0;
      ++version_;
    }
    if (count_ == 0 || y > y_) {
      if (count_ == kLines) {
        return;
      }
      starts_[count_] = before;
      lengths_[count_++] = 0;
    }
    x_ = x;
    y_ = y;
    int32_t &length = lengths_[count_ - 1];
    if (length < kAnswerLetters - 1) {
      letters_[count_ - 1][length++] = static_cast<uint16_t>(character);
    }
  }

  // The last `answers` lines, each ended by a 0.
  void write(int32_t answers, volatile uint16_t *out) const {
    for (int32_t i = 0; i < answers && i < kAnswersMost; ++i) {
      const int32_t line = count_ - answers + i;
      const int32_t length = line < 0 ? 0 : lengths_[line];
      volatile uint16_t *to = out + i * kAnswerLetters;
      for (int32_t at = 0; at < length; ++at) {
        to[at] = letters_[line][at];
      }
      to[length] = 0;
    }
  }

  // How many letters the text has before the last `answers` lines.
  [[nodiscard]] int32_t before(int32_t answers) const {
    return answers <= count_ ? starts_[count_ - answers] : 0;
  }

  [[nodiscard]] uint32_t version() const {
    return version_;
  }

private:
  static constexpr int32_t kLines = 8;
  // A letter's own edge can lie this far left of the pen.
  static constexpr int32_t kBack = 8;

  uint16_t letters_[kLines][kAnswerLetters]{};
  int32_t lengths_[kLines]{};
  int32_t starts_[kLines]{};
  int32_t count_ = 0;
  int32_t x_ = 0;
  int32_t y_ = 0;
  uint32_t version_ = 0;
};

// The answers a text waits with now; none while `count` is 0.
struct TextAnswers {
  int32_t count = 0;
  // The one the game's cursor is on.
  int32_t on = 0;
  // The first one's middle on the top screen and the way to the next.
  float first = 0.0F;
  float pitch = 0.0F;
};

class TextAnswer {
public:
  // Before the game's update: `choose(answer)` puts the game's cursor on it and presses A. The box
  // refuses A for some updates after it is up, so it is pressed until the question is gone.
  template <typename Choose>
  void update(const TextAnswers &answers, const TextLines &lines, Choose choose) {
    volatile SlotLink &link = slotLink();
    if (const uint8_t tapped = link.answer; tapped != 0) {
      link.answer = 0;
      given_ = tapped;
      tries_ = kTries;
    }
    if (answers.count != 0 && (link.answers == 0 || version_ != lines.version())) {
      version_ = lines.version();
      lines.write(answers.count, link.answer_text);
    }
    link.answer_rows[0] = answers.first;
    link.answer_rows[1] = answers.pitch;
    link.answer_on = static_cast<uint8_t>(answers.on);
    link.answers =
        static_cast<uint8_t>(answers.count < kAnswersMost ? answers.count : kAnswersMost);
    if (given_ == 0) {
      return;
    }
    if (given_ > answers.count || tries_ == 0) {
      given_ = 0;
      return;
    }
    --tries_;
    choose(given_ - 1);
  }

private:
  static constexpr uint8_t kTries = 20;

  // Plus one; 0 none.
  int32_t given_ = 0;
  uint32_t version_ = 0;
  uint8_t tries_ = 0;
};

} // namespace z3dmods
