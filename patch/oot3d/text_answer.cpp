// A text's answers tapped (common/text_answer.hpp; decomp MessageManager.answer).
#include "../common/text_answer.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {
namespace {

using LineYFn = int32_t (*)(uintptr_t text, int32_t line);

// Message_GetState's while a question waits.
inline constexpr int32_t kTextStateChoice = 4;
// A row's middle below the top of its line, as the game's cursor stands.
inline constexpr float kRowMiddle = 8.0F;

inline constexpr float kBoxTop = 0.0F;

constinit TextAnswer textAnswer{};
constinit TextLines lines{};

TextAnswers answersOf() {
  if (guest::function<int32_t (*)()>(kMessageGetState)() != kTextStateChoice) {
    return {};
  }
  const auto count = guest::read<int32_t>(kMessageManager + kMessageManagerAnswers);
  const auto line = guest::read<int32_t>(kMessageManager + kMessageManagerLines) - count;
  const auto lineY = guest::function<LineYFn>(kMessageLineY);
  const int32_t top = lineY(kMessageManager + kMessageManagerText, line);
  const int32_t next = lineY(kMessageManager + kMessageManagerText, line + 1);
  return {count, guest::read<int32_t>(kMessageManager + kMessageManagerAnswer),
          kBoxTop + static_cast<float>(top) + kRowMiddle, static_cast<float>(next - top)};
}

} // namespace

void noteLetter(const void *renderer, uint32_t character) {
  if (reinterpret_cast<uintptr_t>(renderer) == kMessageManager + kMessageManagerText) {
    lines.letter(guest::read<uint32_t>(renderer, kTextRendererQuadCount) == 0,
                 guest::read<int32_t>(renderer, kTextRendererPenX),
                 guest::read<int32_t>(renderer, kTextRendererPenY), character);
  }
}

void answerText(void *play) {
  textAnswer.update(answersOf(), lines, [play](int32_t answer) {
    guest::write<int32_t>(kMessageManager + kMessageManagerAnswer, answer);
    guest::write<uint32_t>(play, kPlayInputPressed,
                           guest::read<uint32_t>(play, kPlayInputPressed) | kButtonA);
  });
}

} // namespace z3dmods::oot3d
