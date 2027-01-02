// The readers of songs as notes (song.hpp).
//
// MIDI. Each track is read to its end with its own clock in ticks, then all are merged in order
// of tick (a stable sort, so within a tick the earlier track goes first) and the ticks turned to
// time through the tempo changes met on the way.
//
// ge:summary The MIDI and MUS readers: tracks merged, the tempo map, channels and controllers
// ge:keywords song midi mus reader track tempo variable-length running-status merge
// ge:skill audio
// ge:test tests/audio_song_test.cpp
#include "audio/song.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace ge::audio {

namespace {

constexpr int64_t kSecond = 1'000'000'000;
constexpr int64_t kMusSteps = 140;                        // a second
constexpr int64_t kMostNs = int64_t{4} * 3600 * kSecond;  // longer is damage
constexpr int64_t kMostTicks = int64_t{1} << 40;

bool begins(std::span<const uint8_t> b, std::string_view mark) {
  return b.size() >= mark.size() && std::memcmp(b.data(), mark.data(), mark.size()) == 0;
}

// The bytes being read and where: every read past the end says so and gives 0.
struct Cursor {
  std::span<const uint8_t> bytes;
  size_t at = 0;
  bool past = false;

  uint8_t byte() {
    if (at < bytes.size()) return bytes[at++];
    past = true;
    return 0;
  }
  uint32_t big(int n) {
    uint32_t v = 0;
    for (int k = 0; k < n; k++) v = v << 8 | byte();
    return v;
  }
  uint32_t little16() {
    const uint32_t low = byte();
    return low | uint32_t{byte()} << 8;
  }
  // Seven bits a byte, the high bit says another follows; four bytes at most.
  uint32_t length() {
    uint32_t v = 0;
    for (int k = 0; k < 4; k++) {
      const uint8_t b = byte();
      v = v << 7 | (b & 0x7fu);
      if (!(b & 0x80)) return v;
    }
    past = true;
    return v;
  }
};

bool refuse(std::string_view where, const std::string& what, std::string* error) {
  if (error)
    *error = std::string(where) + ": " + what +
             "; next: take the file again from where it came, it is damaged or cut short";
  return false;
}

std::string at_byte(size_t at) { return " at byte " + std::to_string(at); }

// --- MIDI ----------------------------------------------------------------------------------------

enum class MetaKind : uint8_t { none, tempo, loop_start, loop_end, end };

struct Tick {
  int64_t tick = 0;
  MetaKind meta = MetaKind::none;
  uint32_t tempo = 0;  // microseconds a quarter note
  SongEvent event{};
};

bool same_word(std::span<const uint8_t> text, std::string_view word) {
  const auto low = [](uint8_t c) { return c >= 'A' && c <= 'Z' ? c + 32 : int{c}; };
  return text.size() == word.size() &&
         std::equal(text.begin(), text.end(), word.begin(),
                    [&](uint8_t a, char b) { return low(a) == low(static_cast<uint8_t>(b)); });
}

// One track's events onto `out`. Empty, or what is wrong with it.
std::string read_track(Cursor c, size_t base, std::vector<Tick>& out) {
  int64_t tick = 0;
  uint8_t status = 0;
  while (c.at < c.bytes.size()) {
    const size_t from = base + c.at;
    tick += c.length();
    uint8_t first = c.byte();
    if (c.past) return "a track ends inside an event" + at_byte(from);
    if (tick > kMostTicks) return "a wait that cannot be" + at_byte(from);
    Tick t{.tick = tick};
    if (first == 0xff || first == 0xf0 || first == 0xf7) {  // a note to the reader, or a device's
      const uint8_t kind = first == 0xff ? c.byte() : uint8_t{0};
      const uint32_t n = c.length();
      if (c.past || n > c.bytes.size() - c.at)
        return "an event longer than its track" + at_byte(from);
      const auto text = c.bytes.subspan(c.at, n);
      c.at += n;
      if (first != 0xff) continue;
      if (kind == 0x2f) {
        t.meta = MetaKind::end;
      } else if (kind == 0x51 && n == 3) {
        t.meta = MetaKind::tempo;
        t.tempo = uint32_t{text[0]} << 16 | uint32_t{text[1]} << 8 | text[2];
      } else if (kind == 0x06 && same_word(text, "loopStart")) {
        t.meta = MetaKind::loop_start;
      } else if (kind == 0x06 && same_word(text, "loopEnd")) {
        t.meta = MetaKind::loop_end;
      } else {
        continue;
      }
      out.push_back(t);
      if (t.meta == MetaKind::end) return {};
      continue;
    }
    if (first & 0x80) {
      status = first;
      first = c.byte();
    }
    if (status < 0x80 || status >= 0xf0) return "data with no event before it" + at_byte(from);
    const int kind = status >> 4;
    const uint8_t second = kind == 0xc || kind == 0xd ? uint8_t{0} : c.byte();
    if (c.past) return "a track ends inside an event" + at_byte(from);
    if ((first | second) & 0x80) return "an event cut short" + at_byte(from);
    SongEvent& e = t.event;
    e.channel = status & 15;
    e.key = first;
    e.value = second;
    switch (kind) {
      case 0x8:
        e.kind = SongEventKind::note_off;
        break;
      case 0x9:  // at no loudness it ends the note
        e.kind = second ? SongEventKind::note_on : SongEventKind::note_off;
        break;
      case 0xb:
        e.kind = SongEventKind::control;
        break;
      case 0xc:
        e.kind = SongEventKind::program;
        break;
      case 0xe:
        e.kind = SongEventKind::bend;
        e.key = 0;
        e.value = static_cast<uint16_t>(first | second << 7);
        break;
      default:
        continue;  // a key's or a channel's pressure: nothing here answers to it
    }
    out.push_back(t);
  }
  out.push_back({.tick = tick, .meta = MetaKind::end});  // one that forgot to say so
  return {};
}

bool read_midi(std::span<const uint8_t> bytes, std::string_view where, Song* out,
               std::string* error) {
  Cursor c{bytes, 4};
  const uint32_t head = c.big(4);
  const uint32_t type = c.big(2), tracks = c.big(2), division = c.big(2);
  if (c.past || head < 6 || head > bytes.size() - 8)
    return refuse(where, "the MIDI header is cut short", error);
  if (type > 1)
    return refuse(where, "a MIDI file of type " + std::to_string(type) + ", and 0 and 1 are read",
                  error);
  if (division == 0) return refuse(where, "the MIDI header has no ticks in a quarter note", error);
  c.at = size_t{8} + head;
  std::vector<Tick> ticks;
  uint32_t found = 0;
  while (found < tracks && c.at < bytes.size()) {
    const size_t from = c.at;
    const uint32_t tag = c.big(4), size = c.big(4);
    if (c.past || size > bytes.size() - c.at)
      return refuse(where, "a part longer than the file" + at_byte(from), error);
    if (tag == 0x4d54726b) {  // "MTrk"; any other part is skipped, as the format asks
      const std::string wrong = read_track({bytes.subspan(c.at, size)}, c.at, ticks);
      if (!wrong.empty()) return refuse(where, wrong, error);
      found++;
    }
    c.at += size;
  }
  if (found < tracks)
    return refuse(
        where, "it has " + std::to_string(found) + " of its " + std::to_string(tracks) + " tracks",
        error);
  std::stable_sort(ticks.begin(), ticks.end(),
                   [](const Tick& a, const Tick& b) { return a.tick < b.tick; });

  // Time = `base` + the ticks since `from` at the tempo in force. With a clock of frames a second
  // (the division's high bit) the tempo says nothing.
  const bool frames = (division & 0x8000) != 0;
  int64_t rate = division;  // ticks in `span` nanoseconds
  int64_t span = 500'000'000;
  if (frames) {
    const int fps = 256 - static_cast<int>(division >> 8);
    rate = int64_t{fps} * (division & 0xff);
    span = kSecond;
    if (rate == 0) return refuse(where, "the MIDI header has no ticks in a frame", error);
  }
  int64_t base = 0, from = 0;
  const auto time_of = [&](int64_t tick) {
    const int64_t whole = (tick - from) / rate, rest = (tick - from) % rate;
    return whole > kMostNs / std::max<int64_t>(span, 1) ? kMostNs + 1
                                                        : base + whole * span + rest * span / rate;
  };
  int64_t loop_start = -1, loop_end = -1;
  for (Tick& t : ticks) {
    const int64_t at = time_of(t.tick);
    if (at > kMostNs) return refuse(where, "a song longer than four hours", error);
    switch (t.meta) {
      case MetaKind::none:
        t.event.at_ns = at;
        out->events.push_back(t.event);
        break;
      case MetaKind::tempo:
        if (frames) break;
        base = at;
        from = t.tick;
        span = int64_t{t.tempo} * 1000;
        break;
      case MetaKind::loop_start:
        loop_start = at;
        break;
      case MetaKind::loop_end:
        loop_end = at;
        break;
      case MetaKind::end:
        out->length_ns = std::max(out->length_ns, at);
        break;
    }
  }
  if (!out->events.empty()) out->length_ns = std::max(out->length_ns, out->events.back().at_ns);
  out->loop_start_ns = std::max<int64_t>(loop_start, 0);
  out->loop_end_ns = loop_end > out->loop_start_ns ? loop_end : out->length_ns;
  if (out->loop_end_ns <= out->loop_start_ns) out->loop_start_ns = 0;
  return true;
}

// --- MUS -----------------------------------------------------------------------------------------

// The short form's own numbers for the controllers, 0 (the instrument) apart.
constexpr std::array<int, 10> kMusControllers = {-1, 0, 1, 7, 10, 11, 91, 93, 64, 67};
constexpr std::array<int, 5> kMusSystem = {controller::kSoundsOff, controller::kNotesOff, 126, 127,
                                           controller::kReset};

bool read_mus(std::span<const uint8_t> bytes, std::string_view where, Song* out,
              std::string* error) {
  Cursor c{bytes, 4};
  const size_t size = c.little16(), start = c.little16();
  if (c.past || start < 14 || start >= bytes.size())
    return refuse(where, "the song begins outside the file", error);
  // The length is as the file says, or as far as the file goes when it says none or too much.
  const size_t left = bytes.size() - start;
  c = {bytes.first(start + (size == 0 || size > left ? left : size)), start};
  std::array<uint8_t, kSongChannels> loud;
  loud.fill(127);
  int64_t step = 0;
  for (bool done = false; !done;) {
    const size_t from = c.at;
    const uint8_t head = c.byte();
    SongEvent e;
    e.at_ns = step * kSecond / kMusSteps;
    const uint8_t channel = head & 15;  // the drums are the last here and the tenth in the events
    e.channel = channel == 15             ? uint8_t{kDrumChannel}
                : channel >= kDrumChannel ? static_cast<uint8_t>(channel + 1)
                                          : channel;
    bool heard = true;
    switch (head >> 4 & 7) {
      case 0:
        e.kind = SongEventKind::note_off;
        e.key = c.byte() & 127;
        break;
      case 1: {
        const uint8_t note = c.byte();
        if (note & 128) loud[channel] = c.byte() & 127;
        e.kind = loud[channel] ? SongEventKind::note_on : SongEventKind::note_off;
        e.key = note & 127;
        e.value = loud[channel];
        break;
      }
      case 2:
        e.kind = SongEventKind::bend;
        e.value = static_cast<uint16_t>(c.byte() * 64);
        break;
      case 3: {
        const int which = (c.byte() & 127) - 10;
        heard = which >= 0 && which < static_cast<int>(kMusSystem.size());
        e.kind = SongEventKind::control;
        if (heard) e.key = static_cast<uint8_t>(kMusSystem[static_cast<size_t>(which)]);
        break;
      }
      case 4: {
        const uint8_t which = c.byte() & 127;
        const uint8_t value = c.byte() & 127;
        heard = which < kMusControllers.size();
        if (which == 0) {
          e.kind = SongEventKind::program;
          e.key = value;
        } else if (heard) {
          e.kind = SongEventKind::control;
          e.key = static_cast<uint8_t>(kMusControllers[which]);
          e.value = value;
        }
        break;
      }
      case 5:  // the end of a measure
        heard = false;
        break;
      case 6:
        heard = false;
        done = true;
        break;
      default:  // not given a meaning: one byte to pass over
        c.byte();
        heard = false;
        break;
    }
    if (c.past) return refuse(where, "the song ends inside an event" + at_byte(from), error);
    if (heard) out->events.push_back(e);
    if (!done && (head & 128)) {
      step += c.length();
      if (c.past) return refuse(where, "the song ends inside a wait" + at_byte(from), error);
      if (step > kMostNs / kSecond * kMusSteps)
        return refuse(where, "a song longer than four hours", error);
    }
  }
  out->length_ns = out->loop_end_ns = step * kSecond / kMusSteps;
  return true;
}

}  // namespace

SongFormat song_format(std::span<const uint8_t> bytes) {
  if (begins(bytes, "MThd")) return SongFormat::midi;
  if (begins(bytes, "MUS\x1a")) return SongFormat::mus;
  return SongFormat::none;
}

bool read_song(std::span<const uint8_t> bytes, std::string_view where, Song* out,
               std::string* error) {
  *out = {};
  out->format = song_format(bytes);
  bool read = false;
  switch (out->format) {
    case SongFormat::none:
      return refuse(where, "it is no song this reads (MIDI or MUS)", error);
    case SongFormat::midi:
      read = read_midi(bytes, where, out, error);
      break;
    case SongFormat::mus:
      read = read_mus(bytes, where, out, error);
      break;
  }
  if (!read) return false;
  if (out->length_ns <= 0) return refuse(where, "a song with no length", error);
  return true;
}

}  // namespace ge::audio
