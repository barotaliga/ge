// Songs as notes (engine/audio/song.hpp): a MIDI file's tracks merged on one clock through its
// tempo changes, running status and loop markers; the short form's channels, remembered loudness
// and waits; and every cut or changed file refused or read, never read past its end.
//
// ge:summary Tests the song readers: MIDI tracks and tempo, MUS channels and waits, damage refused
// ge:keywords test song midi mus tempo running-status loop-markers damage fuzz
// ge:skill audio testing
#include <initializer_list>
#include <string>
#include <vector>

#include "audio/song.hpp"
#include "check.hpp"
#include "core/prng.hpp"

using namespace ge::audio;

namespace {

using Bytes = std::vector<uint8_t>;

void add(Bytes& b, std::initializer_list<int> v) {
  for (int x : v) b.push_back(static_cast<uint8_t>(x));
}

Bytes track(std::initializer_list<int> events) {
  Bytes b;
  add(b, {'M', 'T', 'r', 'k', 0, 0, 0, static_cast<int>(events.size())});
  add(b, events);
  return b;
}

// Two tracks at 100 ticks a quarter: the first holds the tempo, the second the notes.
Bytes midi() {
  Bytes b;
  add(b, {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 1, 0, 2, 0, 100});
  const Bytes tempo = track({0, 0xff, 0x51, 3, 0x07, 0xa1, 0x20,    // half a second a quarter
                             100, 0xff, 0x51, 3, 0x0f, 0x42, 0x40,  // a second, from the second one
                             0, 0xff, 0x2f, 0});
  const Bytes notes = track({0,    0xc2, 30,         // channel 2 plays program 30
                             0,    0x92, 60,   100,  // struck
                             50,   60,   0,          // running status: let go
                             50,   0xff, 0x06, 9,   'l',  'o',  'o', 'p',  'S',
                             't',  'a',  'r',  't', 0,    0xe2, 0,   0x50,  // bent up
                             0,    0xf0, 2,    1,   0xf7,  // a device's own: skipped
                             0x81, 0x00, 0x99, 38,  90,    // 128 ticks on, a drum
                             72,   0xff, 0x2f, 0});
  b.insert(b.end(), tempo.begin(), tempo.end());
  b.insert(b.end(), notes.begin(), notes.end());
  return b;
}

Bytes mus() {
  Bytes b;
  add(b, {'M', 'U', 'S', 0x1a, 0, 0, 16, 0, 1, 0, 0, 0, 0, 0, 0, 0});
  add(b, {0x40, 0, 30});              // channel 0: instrument 30
  add(b, {0x40, 3, 90});              // its volume
  add(b, {0x90, 0x80 | 60, 80, 70});  // note 60 at 80, then 70 steps
  add(b, {0x80, 60, 0x81, 0x0c});     // let go, then 140
  add(b, {0x10, 62});                 // note 62, as loud as the last
  add(b, {0x1f, 0x80 | 38, 99});      // a drum
  add(b, {0x19, 50});                 // channel 9: no drum here
  add(b, {0x20, 192});                // a bend
  add(b, {0xb0, 11, 14});             // all notes off, then 14
  add(b, {0x60});
  return b;
}

Song read(const Bytes& b) {
  Song s;
  std::string error;
  CHECK_MSG(read_song(b, "song", &s, &error), error);
  return s;
}

}  // namespace

TEST(a_midi_songs_tracks_share_one_clock_through_its_tempo_changes) {
  const Song s = read(midi());
  CHECK(s.format == SongFormat::midi);
  CHECK(s.events.size() == size_t{5});
  CHECK(s.events[0].kind == SongEventKind::program && s.events[0].key == 30);
  CHECK(s.events[1].kind == SongEventKind::note_on && s.events[1].value == 100);
  CHECK(s.events[2].at_ns == int64_t{250'000'000});
  CHECK(s.events[2].kind == SongEventKind::note_off && s.events[2].channel == 2);
  CHECK(s.events[3].kind == SongEventKind::bend && s.events[3].value == 0x50 << 7);
  CHECK(s.events[4].at_ns == int64_t{1'780'000'000});  // half a second, then 1.28 at the slower
  CHECK(s.events[4].channel == kDrumChannel);
  CHECK(s.length_ns == int64_t{2'500'000'000});
  CHECK(s.loop_start_ns == int64_t{500'000'000});
  CHECK(s.loop_end_ns == s.length_ns);
}

TEST(the_short_forms_song_is_the_same_events) {
  const Song s = read(mus());
  CHECK(s.format == SongFormat::mus);
  CHECK(s.events.size() == size_t{9});
  CHECK(s.events[0].kind == SongEventKind::program && s.events[0].key == 30);
  CHECK(s.events[1].kind == SongEventKind::control && s.events[1].key == controller::kVolume);
  CHECK(s.events[2].value == 80 && s.events[2].at_ns == 0);
  CHECK(s.events[3].at_ns == int64_t{500'000'000});
  CHECK(s.events[4].at_ns == int64_t{1'500'000'000});
  CHECK(s.events[4].key == 62 && s.events[4].value == 80);
  CHECK(s.events[5].channel == kDrumChannel && s.events[5].value == 99);
  CHECK(s.events[6].channel == 10 && s.events[6].value == 127);
  CHECK(s.events[7].kind == SongEventKind::bend && s.events[7].value == 192 * 64);
  CHECK(s.events[8].key == controller::kNotesOff);
  CHECK(s.length_ns == int64_t{1'600'000'000});
}

TEST(a_song_cut_short_or_changed_is_refused_by_name_or_read_within_its_bytes) {
  Song s;
  std::string error;
  for (const Bytes& whole : {midi(), mus()}) {
    for (size_t n = 0; n + 1 < whole.size(); n++) {
      const Bytes cut(whole.begin(), whole.begin() + static_cast<ptrdiff_t>(n));
      error.clear();
      CHECK(!read_song(cut, "cut.mid", &s, &error));
      CHECK_MSG(error.starts_with("cut.mid: ") && error.find("next: ") != std::string::npos, error);
    }
    ge::core::Rng rng = ge::core::make_rng(61);
    for (int k = 0; k < 3000; k++) {
      Bytes b = whole;
      for (int j = 0; j < 3; j++)
        b[ge::core::pick_index(rng, b.size())] =
            static_cast<uint8_t>(ge::core::int_in(rng, 0, 255));
      if (!read_song(b, "x", &s, &error)) continue;
      int64_t last = 0;
      for (const SongEvent& e : s.events) {
        CHECK(e.at_ns >= last && e.channel < kSongChannels && e.key < 128 && e.value < 16384);
        last = e.at_ns;
      }
      CHECK(s.length_ns >= last && s.loop_end_ns > s.loop_start_ns);
    }
  }
}
