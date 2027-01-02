// A text's answers tapped (common/text_answer.hpp; decomp MessageManager.answer).
#include "../common/text_answer.hpp"

#include "../common/guest.hpp"
#include "game.hpp"
#include "play_update.hpp"
#include "prompts.hpp"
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
// The box draws its text without the answers.
bool hidden = false;

TextAnswers answersOf() {
  if (guest::function<int32_t (*)()>(kMessageGetState)() != kTextStateChoice) {
    return {};
  }
  const auto count = guest::read<int32_t>(kMessageManager + kMessageManagerAnswers);
  return {count, guest::read<int32_t>(kMessageManager + kMessageManagerAnswer), kBoxFoot, 0.0F};
}

// A letter is a quad of a strip: four corners and the two that join it to the next one's.
int32_t cornersOf(int32_t letters) {
  return letters > 0 ? letters * 6 - 2 : 0;
}

} // namespace

void noteLetter(const void *renderer, uint32_t character) {
  if (reinterpret_cast<uintptr_t>(renderer) == kMessageManager + kMessageManagerText) {
    lines.letter(guest::read<int32_t>(renderer, kTextRendererQuadCount),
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

// After the game's update, which writes how much of the text is printed while it prints.
void hideAnswers() {
  const auto answers = guest::read<int32_t>(kMessageManager + kMessageManagerAnswers);
  const bool asks =
      answers > 0 && guest::read<uint8_t>(kMessageManager + kMessageManagerBoxMode) != 0;
  const bool hides = asks && deviceInUse() == HostDevice::Touch;
  const bool shows = asks && hidden && !hides;
  hidden = hides;
  if (!hides && !shows) {
    return;
  }
  constexpr uintptr_t kBox = kMessageManager + kMessageManagerBox;
  auto *const sprite =
      guest::read<uint8_t *>(kBox + kMessageBoxSprites + kMessageBoxText * sizeof(uint32_t));
  auto *const cursor =
      guest::read<uint8_t *>(kBox + kMessageBoxElements + kMessageBoxCursor * sizeof(uint32_t));
  const int32_t all = cornersOf(
      guest::read<int32_t>(kMessageManager + kMessageManagerText + kTextRendererQuadCount));
  const int32_t most = hides ? cornersOf(lines.before(answers)) : all;
  constexpr uint32_t kCounts[] = {kSpriteCorners, kSpriteShadowCorners};
  for (const uint32_t count : kCounts) {
    if (shows || guest::read<int32_t>(sprite, count) > most) {
      guest::write<int32_t>(sprite, count, most);
    }
  }
  if (shows || guest::read<uint8_t>(cursor, kMessageElementShown) != 0) {
    guest::write<uint8_t>(cursor, kMessageElementShown, shows ? 1 : 0);
  }
}

} // namespace z3dmods::oot3d
