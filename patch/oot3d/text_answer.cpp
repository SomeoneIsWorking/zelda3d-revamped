// A text's answers tapped (common/text_answer.hpp; decomp MessageManager.answer).
#include "../common/text_answer.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "play_update.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {
namespace {

// Message_GetState's while a question waits.
inline constexpr int32_t kTextStateChoice = 4;
// The box's lower rows, on the top screen. Where the box stands is not read, so the app is given
// no rows to tap (a pitch of 0).
inline constexpr float kBoxFoot = 204.0F;

constinit TextAnswer textAnswer{};
constinit TextLines lines{};

TextAnswers answersOf() {
  if (guest::function<int32_t (*)()>(kMessageGetState)() != kTextStateChoice) {
    return {};
  }
  const auto count = guest::read<int32_t>(kMessageManager + kMessageManagerAnswers);
  return {count, guest::read<int32_t>(kMessageManager + kMessageManagerAnswer), kBoxFoot, 0.0F};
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
