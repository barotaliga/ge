// A `.ged`'s own description, defined (metadata_own.hpp).
//
// ge:summary A .ged's own metadata defined: packed, taken off the file's end, written in, cut
// ge:keywords demo-metadata embedded trailer tail-read zstd put_own own_of_file write_own cut_to
// ge:skill replay
// ge:test tests/replay_metadata_own_test.cpp
#include "replay/metadata_own.hpp"
#include "replay/metadata_block.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <utility>

#include "core/file_time.hpp"
#include "replay/closing_words.hpp"
#include "vfs/zstd.hpp"

namespace ge::replay::metadata {

namespace {

namespace fs = std::filesystem;

constexpr int64_t kTail = 64 << 10;             // the first read off a file's end
constexpr int64_t kMostTrailer = 64 << 20;      // a longer trailer is damage
constexpr size_t kMostText = size_t{32} << 20;  // the description unpacked

bool read_at(std::ifstream& in, int64_t at, int64_t size, std::vector<uint8_t>& out) {
  out.resize(static_cast<size_t>(size));
  in.clear();
  in.seekg(at);
  in.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(size));
  return static_cast<bool>(in);
}

// A length of time [from, to) as it lies in the part kept, or nothing when it is outside.
bool into(int64_t& from, int64_t& to, int64_t cut_from, int64_t cut_to) {
  if (to <= cut_from || from >= cut_to) return false;
  from = std::max(from, cut_from) - cut_from;
  to = std::min(to, cut_to) - cut_from;
  return true;
}

// What only a match's end tells.
void forget_end(Match& m) {
  m.end.reset();
  m.winner.reset();
  m.level.reset();
  m.overtimes.reset();
  m.duration_ms.reset();
  m.intermission_ms.reset();
  if (m.teams)
    for (Team& t : *m.teams) {
      t.score.reset();
      t.stats.reset();
    }
  if (m.players)
    for (MatchPlayer& p : *m.players) {
      p.score.reset();
      p.deaths.reset();
      p.ping_ms.reset();
      p.played_ms.reset();
      p.left.reset();
      p.stats.reset();
    }
}

bool cut_match(Match& m, int64_t whole, int64_t from, int64_t to) {
  int64_t a = m.start_ms.value_or(0), b = m.end_ms.value_or(whole);
  const bool starts_before = a<from, ends_after = b> to;
  if (!into(a, b, from, to)) return false;
  m.start_ms = a;
  m.end_ms = b;
  if (starts_before) m.cut_start = true;
  if (m.intermission_ms) *m.intermission_ms -= from;
  if (m.objectives)
    for (Objective& o : *m.objectives) {
      if (ends_after && !o.done_ms) o.done.reset();  // it may have come after the cut
      if (!o.done_ms) continue;
      if (*o.done_ms > to) o.done = false;
      if (*o.done_ms < from || *o.done_ms > to)
        o.done_ms.reset();
      else
        *o.done_ms -= from;
    }
  if (ends_after) {
    m.cut_end = true;
    forget_end(m);
  }
  if (m.pauses)
    std::erase_if(*m.pauses, [&](Pause& p) { return !into(p.from_ms, p.to_ms, from, to); });
  return true;
}

}  // namespace

std::vector<uint8_t> pack_own(const Demo& demo) {
  Demo d = demo;
  d.filename.clear();
  d.size.reset();
  d.sha256.reset();
  d.content_sha256.reset();
  d.modified.reset();
  d.url.reset();
  const std::string text = write_metadata(d);
  return vfs::zstd_pack({reinterpret_cast<const uint8_t*>(text.data()), text.size()});
}

void put_own(Meta& final_meta, const Demo& demo) {
  const std::vector<uint8_t> packed = pack_own(demo);
  std::erase_if(final_meta, [](const auto& w) { return w.first == kMetadataWord; });
  final_meta.emplace_back(std::string(kMetadataWord), std::string(packed.begin(), packed.end()));
}

bool take_own(const Meta& final_meta, Demo& out) {
  std::string why;
  return take_own(final_meta, out, why);
}

bool take_own(const Meta& final_meta, Demo& out, std::string& why) {
  why.clear();
  for (const auto& [k, v] : final_meta)
    if (k == kMetadataWord)
      return unpack_own({reinterpret_cast<const uint8_t*>(v.data()), v.size()}, out, why);
  return false;
}

bool unpack_own(std::span<const uint8_t> packed, Demo& out, std::string& why) {
  std::vector<uint8_t> plain;
  std::span<const uint8_t> text = packed;
  if (vfs::is_zstd(packed)) {
    bool truncated = false;
    if (!vfs::zstd_unpack(packed, plain, truncated, why, kMostText) || truncated) {
      if (why.empty()) why = "it is cut short";
      return false;
    }
    text = plain;
  }
  Metadata own;
  if (!read_metadata({reinterpret_cast<const char*>(text.data()), text.size()}, own, why, true))
    return false;
  if (own.index) {
    why = "it is an index of demos";
    return false;
  }
  out = std::move(own.demos.front());
  return true;
}

bool says_too_little(const Demo& demo) {
  if (demo.generator || !demo.recording || demo.recording->complete != true) return false;
  const std::vector<Match>& all = known(demo.matches);
  return std::all_of(all.begin(), all.end(), [](const Match& m) {
    return known(m.players).empty() && known(m.teams).empty();
  });
}

bool own_of_file(const fs::path& path, Demo& out) {
  std::ifstream in(path, std::ios::binary | std::ios::ate);
  if (!in) return false;
  const int64_t size = in.tellg();
  std::vector<uint8_t> bytes;
  if (size < 20 || !read_at(in, 0, 8, bytes)) return false;
  const bool stream = is_stream(bytes);
  int64_t at = std::max<int64_t>(0, size - kTail);
  if (!read_at(in, at, size - at, bytes)) return false;
  // A `.ged` has it in its trailer, any other demo in a metadata block.
  std::optional<int64_t> begins;
  if (stream)
    begins = trailer_offset(bytes, size);
  else if (const std::optional<BlockPlace> p = find_block(bytes, size))
    begins = p->at;
  if (!begins || size - *begins > kMostTrailer) return false;
  if (std::string why; !stream) {
    if (*begins < at) {
      at = *begins;
      if (!read_at(in, at, size - at, bytes)) return false;
    }
    if (!take_block(bytes, out, why, at)) return false;
  } else if (*begins < at) {  // pictures, or a long index: the one word is picked out
    std::string packed;
    if (!closing_word(in, size, kMetadataWord, kMostTrailer, packed) ||
        !unpack_own({reinterpret_cast<const uint8_t*>(packed.data()), packed.size()}, out, why) ||
        says_too_little(out))
      return false;
  } else {
    const std::optional<Trailer> end = read_trailer(bytes, at);
    if (!end || !take_own(end->meta, out)) return false;
    if (says_too_little(out)) return false;
  }
  out.filename = path.filename().generic_string();
  out.size = size;
  std::error_code none;
  const auto t = fs::last_write_time(path, none);
  if (!none) out.modified = date_text(core::unix_seconds(t));
  return true;
}

bool write_own(std::vector<uint8_t>& file, const Demo& demo, std::string& error) {
  return reclose(
      file,
      [&](Meta& words, bool was_open, std::string& e) {
        Demo d = demo;
        if (was_open) {
          if (!d.recording) d.recording.emplace();
          d.recording->complete = false;  // closed now, and still not all of it
        }
        // One this program cannot read may be of a later version of the standard, and say more.
        Demo had;
        if (std::string why; !take_own(words, had, why) && !why.empty()) {
          e = "the metadata in it is left as it is: " + why;
          return false;
        }
        put_own(words, d);
        return true;
      },
      error);
}

void cut_to(Demo& demo, int64_t from_ms, int64_t to_ms, std::vector<int>* places) {
  from_ms = std::max<int64_t>(from_ms, 0);
  if (demo.duration_ms) to_ms = std::min(to_ms, *demo.duration_ms);
  to_ms = std::max(to_ms, from_ms);
  const int64_t whole = demo.duration_ms.value_or(to_ms);
  if (places) {
    places->clear();
    for (size_t i = 0; i < known(demo.matches).size(); i++) places->push_back(static_cast<int>(i));
  }
  if (from_ms == 0 && demo.duration_ms && to_ms == whole) return;
  if (demo.matches) {
    int kept = 0;
    size_t i = 0;
    std::erase_if(*demo.matches, [&](Match& m) {
      const bool stays = cut_match(m, whole, from_ms, to_ms);
      if (places) (*places)[i++] = stays ? kept++ : -1;
      return !stays;
    });
    demo.maps.reset();
  }
  if (demo.players)
    std::erase_if(*demo.players, [&](Player& p) {
      if (!p.present) return false;
      std::erase_if(*p.present, [&](Stretch& s) {
        if (s.to_ms > to_ms) s.ping_ms.reset();  // the last one was told later
        return !into(s.from_ms, s.to_ms, from_ms, to_ms);
      });
      if (!p.present->empty()) return false;
      for (const Match& m : known(demo.matches))
        for (const MatchPlayer& row : known(m.players))
          if (row.player == p.id) return false;
      return true;
    });
  // A date known to the second moves with the start; a vaguer one still holds.
  if (demo.start && demo.start->ends_with('Z'))
    if (const auto s = date_seconds(*demo.start)) demo.start = date_text(*s + from_ms / 1000);
  demo.duration_ms = to_ms - from_ms;
  demo.size.reset();
  demo.sha256.reset();
  demo.content_sha256.reset();
  demo.modified.reset();
}

}  // namespace ge::replay::metadata
