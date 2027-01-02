// The block the running game's patch keeps (tools/z3dmods/slot_link.py, "link" in
// z3d-options.json): after every frame the pad's held slots go in, and the pad table the game
// wants, what each slot holds and whether the game asked for the app's options come out. A block
// whose patch is out or not running (a title screen) has no slots and the pad by name.
#pragma once

#include "emulator.hpp"
#include "pad_input.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace z3d::app {

class SlotLink {
public:
  // What a slot holds: an item's id, or a song's number; the index in the game's button arrays
  // of the item button the item is on now, 0 for none; and, for a slot that plays only when
  // held, how far it has been held, 0 to 1.
  struct Slot {
    std::optional<uint8_t> item;
    std::optional<uint8_t> song;
    uint8_t lane = 0;
    float charge = 0.0F;
  };

  // Without "link" in `manifest` the game has no slots and its pad stays by name.
  SlotLink(Emulator &emulator, PadInput &pad, const std::filesystem::path &manifest);
  ~SlotLink();
  SlotLink(const SlotLink &) = delete;
  SlotLink &operator=(const SlotLink &) = delete;
  SlotLink(SlotLink &&) = delete;
  SlotLink &operator=(SlotLink &&) = delete;

  // As of the last frame.
  [[nodiscard]] const Slot &slot(size_t index) const {
    return slots_.at(index);
  }
  [[nodiscard]] PadMode mode() const {
    return mode_;
  }
  // Whether the screen that assigns slots draws them itself.
  [[nodiscard]] bool slotsDrawn() const {
    return slotsDrawn_;
  }
  // Whether a pause screen is up, which B closes.
  [[nodiscard]] bool screenUp() const {
    return screenUp_;
  }
  // Whether a tap anywhere does what the Skip button does.
  [[nodiscard]] bool tapSkips() const {
    return tapSkips_;
  }
  // Whether a text box is up, anywhere on the screen.
  [[nodiscard]] bool textUp() const {
    return textUp_;
  }
  // The rows of the answers a text waits for one of, on the top screen's 240: the first one's
  // middle and the way to the next.
  struct Answers {
    uint8_t count = 0;
    float first = 0.0F;
    float pitch = 0.0F;
    // The one the game's cursor is on, and the words of each.
    uint8_t on = 0;
    std::vector<std::string> words;
  };
  [[nodiscard]] const Answers &answers() const {
    return answers_;
  }
  // Whether the HUD has a question's answers as buttons, should one be asked.
  void answerButtons(bool shown) {
    answerButtons_ = shown;
  }
  // Gives one, 0 the first.
  void answer(uint8_t which) {
    answered_ = which;
  }
  // Whether the patch runs, so that what its block holds is so now.
  [[nodiscard]] bool alive() const {
    return living_;
  }
  // The ocarina (ocarina_screen.hpp), in the patch's order: put away; played freely, when a song of
  // the list can be played; played for what the game asks; played by somebody else.
  enum class OcarinaState : uint8_t { Away, Free, Asked, Heard };
  struct Ocarina {
    OcarinaState state = OcarinaState::Away;
    // The notes that sound, bit n for note n, 0 to 4 low to high.
    uint8_t notes = 0;
    // Free: the rows of the game's song table that are learned songs, bit n for row n; none while
    // a song plays itself.
    uint32_t learned = 0;
    // The song table, `songRow` bytes a row: a count, then the notes.
    uint32_t table = 0;
  };
  [[nodiscard]] const Ocarina &ocarina() const {
    return ocarina_;
  }
  // The notes of a row of the song table, low to high 0 to 4.
  [[nodiscard]] std::vector<uint8_t> songNotes(uint8_t row) const;
  // Plays the song of that row on the ocarina that is out, and puts it on a slot.
  void playSong(uint8_t row);
  // Whether the running patch takes the free camera's turn (look()).
  [[nodiscard]] bool looks() const {
    return mode_ != PadMode::ByName;
  }
  // Whether the game asked for the app's options since the last call (file select's Options).
  [[nodiscard]] bool takeOptionsRequest() {
    return std::exchange(optionsAsked_, false);
  }
  // Binary angles of the free camera.
  struct Turn {
    int32_t right = 0;
    int32_t down = 0;
  };
  // Turns the free camera; it goes in after the next frame, added to what the patch has not taken
  // yet.
  void look(const Turn &turn);

private:
  // Guest addresses of the block's fields.
  struct Layout {
    uint32_t held = 0;
    uint32_t mode = 0;
    uint32_t items = 0;
    uint32_t songs = 0;
    uint32_t lanes = 0;
    uint32_t beat = 0;
    uint32_t charge = 0;
    uint32_t look = 0;
    uint32_t options = 0;
    uint32_t device = 0;
    uint32_t slotsDrawn = 0;
    uint32_t screenUp = 0;
    uint32_t textUp = 0;
    uint32_t ocarina = 0;
    uint32_t ocarinaNotes = 0;
    uint32_t learnedSongs = 0;
    uint32_t songTable = 0;
    uint32_t songRow = 0;
    uint32_t heardSong = 0;
    uint32_t answers = 0;
    uint32_t answerRows = 0;
    uint32_t answer = 0;
    uint32_t answerOn = 0;
    uint32_t answerText = 0;
    uint32_t answerButtons = 0;
    // How many the block has room for, and each one's letters.
    uint32_t answersMost = 0;
    uint32_t answerLetters = 0;
    // Where the patch draws a pad's prompts by it; 0 where it does not.
    uint32_t padArt = 0;
    // 0 where the game has nothing a tap skips.
    uint32_t tapSkips = 0;
  };

  void update();
  void updateAnswers();
  void updateOcarina();

  Emulator &emulator_;
  PadInput &pad_;
  std::array<Slot, kSlotCount> slots_{};
  PadMode mode_ = PadMode::ByName;
  bool slotsDrawn_ = false;
  bool screenUp_ = false;
  bool textUp_ = false;
  bool tapSkips_ = false;
  bool living_ = false;
  Ocarina ocarina_;
  Layout layout_;
  Answers answers_;
  std::optional<uint8_t> answered_;
  bool answerButtons_ = false;
  // The block's beat as last read, and the frame it last moved in; none before it ever has.
  uint8_t beat_ = 0;
  std::optional<uint64_t> alive_;
  // The block's options count as last read, none before it has been; and whether it moved since.
  std::optional<uint8_t> optionsCount_;
  bool optionsAsked_ = false;
  // The turn look() was given since the last frame.
  Turn look_;
  Emulator::Observation frameObservation_;
};

} // namespace z3d::app
