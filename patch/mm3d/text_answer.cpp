// A text's answers tapped (common/text_answer.hpp; decomp docs/message.md "A question of the
// game's own").
#include "../common/text_answer.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

namespace z3dmods::mm3d {
namespace {

using MessageStateFn = int32_t (*)(void *messages);
using ManagerFn = uint8_t *(*)();
using LineYFn = int32_t (*)(void *text, int32_t line);

// The y a widget's world transform moves by, [1][3].
inline constexpr uint32_t kWorldY = 7 * sizeof(float);

constinit TextAnswer textAnswer{};
constinit TextLines lines{};

uint8_t *messageWindow() {
  return guest::read<uint8_t *>(guest::function<ManagerFn>(kMessageMgrGet)(), kMessageMgrWindow);
}

TextAnswers answersOf(void *play) {
  if (guest::function<MessageStateFn>(kMessageGetState)(
          static_cast<uint8_t *>(play) + kPlayMessageContext) != kMessageStateChoice) {
    return {};
  }
  const uint8_t *window = messageWindow();
  auto *text = guest::read<uint8_t *>(window, kMessageWindowText);
  const auto *cursor = guest::read<const uint8_t *>(window, kMessageWindowCursor);
  if (text == nullptr || cursor == nullptr) {
    return {};
  }
  const auto line = guest::read<int32_t>(text, kMessageTextAnswerLine);
  const auto lineY = guest::function<LineYFn>(kMessageTextLineY);
  // The cursor stands beside the chosen row's middle.
  const float pitch = static_cast<float>(lineY(text, line + 1) - lineY(text, line));
  const float at = guest::read<float>(cursor, kUiWidgetWorld + kWorldY);
  const int32_t on = guest::read<uint8_t>(window, kMessageWindowAnswer);
  return {guest::read<int32_t>(text, kMessageTextAnswers), on, at - static_cast<float>(on) * pitch,
          pitch};
}

} // namespace

// Before TextElement_AddGlyph, from hooks.s: every text of the game's is laid out through it.
extern "C" void noteLetter(const uint8_t *text, uint32_t character, int32_t x, int32_t y) {
  const uint8_t *window = messageWindow();
  if (window != nullptr && guest::read<const uint8_t *>(window, kMessageWindowText) == text) {
    lines.letter(guest::read<int32_t>(text, kTextGlyphCount) == 0, x, y, character);
  }
}

void answerText(void *play) {
  textAnswer.update(answersOf(play), lines, [play](int32_t answer) {
    guest::write<int32_t>(messageWindow(), kMessageWindowAnswer, answer);
    guest::write<uint32_t>(play, kPlayInputPressed,
                           guest::read<uint32_t>(play, kPlayInputPressed) | kButtonA);
  });
}

} // namespace z3dmods::mm3d
