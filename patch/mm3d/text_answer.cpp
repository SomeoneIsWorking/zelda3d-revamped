// A text's answers tapped (common/text_answer.hpp; decomp docs/message.md "A question of the
// game's own").
#include "../common/text_answer.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "map_screen.hpp"
#include "play_update.hpp"
#include "symbols.hpp"
#include "ui_widget.hpp"

namespace z3dmods::mm3d {
namespace {

using MessageStateFn = int32_t (*)(void *messages);
using ManagerFn = uint8_t *(*)();
using LineYFn = int32_t (*)(void *text, int32_t line);

// The y a widget's world transform moves by, [1][3].
inline constexpr uint32_t kWorldY = 7 * sizeof(float);

constinit TextAnswer textAnswer{};
constinit TextLines lines{};
// The cursor beside the answers is out of sight by us.
bool cursorHidden = false;

uint8_t *messageWindow() {
  return guest::read<uint8_t *>(guest::function<ManagerFn>(kMessageMgrGet)(), kMessageMgrWindow);
}

TextAnswers answersOf(void *play) {
  // The map has its answer while the box still closes: another A would ask again.
  if (soarChoosing()) {
    return {};
  }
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
    lines.letter(guest::read<int32_t>(text, kTextGlyphCount), x, y, character);
  }
}

// The end of MessageWindow_Update, from hooks.s: the window draws the letters of its text that are
// `printed`, and on touch none of the answers'.
extern "C" void showLetters(const uint8_t *window, uint8_t *text, int32_t printed) {
  const auto answers = guest::read<int32_t>(text, kMessageTextAnswers);
  const bool hides = answers > 0 && slotLink().answer_buttons != 0;
  auto *cursor = guest::read<uint8_t *>(window, kMessageWindowCursor);
  if (cursor != nullptr && (hides || (cursorHidden && answers > 0))) {
    // Its blinking shows and hides it, so it has no size instead.
    const float size = hides ? 0.0F : 1.0F;
    ui::scale(cursor, size, size);
  }
  cursorHidden = hides;
  const int32_t most = hides ? lines.before(answers) : printed;
  guest::write<int32_t>(text, kTextShown, printed < most ? printed : most);
}

void answerText(void *play) {
  textAnswer.update(answersOf(play), lines, [play](int32_t answer) {
    guest::write<int32_t>(messageWindow(), kMessageWindowAnswer, answer);
    if (soaring()) {
      // The map reads the pad itself, and not what is pressed here.
      pressSoaring();
      return;
    }
    guest::write<uint32_t>(play, kPlayInputPressed,
                           guest::read<uint32_t>(play, kPlayInputPressed) | kButtonA);
  });
}

} // namespace z3dmods::mm3d
