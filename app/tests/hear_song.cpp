// hear_song <notes>... < sound: what SongEar hears in raw mono 32-bit float sound at 48000 Hz,
// listening for the songs given by their notes' numbers (342342). A line for each song heard: its
// time in seconds and its notes. With --notes first, the notes heard go to standard error.
#include "../src/song_ear.hpp"

#include <array>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

int main(int argc, char **argv) {
  std::vector<std::string_view> words(argv + 1, argv + argc);
  const bool showNotes = !words.empty() && words.front() == "--notes";
  if (showNotes) {
    words.erase(words.begin());
  }
  std::vector<z3d::app::OcarinaSong> songs;
  for (const std::string_view word : words) {
    z3d::app::OcarinaSong song{static_cast<int>(songs.size()), {}};
    for (const char digit : word) {
      song.notes.push_back(static_cast<uint8_t>(digit - '0'));
    }
    songs.push_back(song);
  }
  z3d::app::SongEar ear;
  ear.listenFor(songs);
  std::array<float, 480> block{};
  double seconds = 0;
  size_t shown = 0;
  while (const size_t read = std::fread(block.data(), sizeof(float), block.size(), stdin)) {
    const auto heard = ear.hear({block.data(), read});
    seconds += static_cast<double>(read) / z3d::app::PitchTracker::kRate;
    for (; showNotes && shown < ear.notes().size(); ++shown) {
      const auto &note = ear.notes()[shown];
      std::fprintf(stderr, "%5d-%5d %.2f\n", note.start, note.end, static_cast<double>(note.pitch));
    }
    if (heard) {
      shown = 0;
      const std::string_view notes = words[static_cast<size_t>(*heard)];
      std::printf("%.2f %.*s\n", seconds, static_cast<int>(notes.size()), notes.data());
    }
  }
}
