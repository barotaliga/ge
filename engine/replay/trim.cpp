// The cut (trim.hpp): the blocks of the stretch read and written again with their times moved back.
//
// ge:summary A replay file cut to a stretch: blocks read, moved to start at 0 and written again
// ge:keywords replay trim cut trim_stream keyframe block duration_ms index
// ge:skill replay
// ge:test tests/replay_trim_test.cpp
#include "replay/trim.hpp"

#include <algorithm>
#include <charconv>
#include <optional>
#include <string>
#include <system_error>
#include <utility>

#include "replay/metadata_own.hpp"
#include "replay/pictures.hpp"
#include "replay/stream.hpp"

namespace ge::replay {

namespace {

// The last keyframe block at or before `from_ms` (the first block's, when it starts later), as an
// offset in the file; false with the reason.
bool find_start(const StreamReader& r, int64_t from_ms, size_t& at, int64_t& time_ms,
                std::string& error) {
  bool any = false;
  BlockPeek p;
  for (size_t next = r.at; peek_block(r.bytes, next, p, error) == 1; next += p.size) {
    if (any && p.time_ms > from_ms) break;
    if (!p.keyframe) {
      if (any) continue;
      error = "the recording does not start with a keyframe";
      return false;
    }
    any = true;
    at = next;
    time_ms = p.time_ms;
  }
  if (!error.empty()) return false;
  if (!any) error = "the recording holds nothing";
  return any;
}

}  // namespace

bool trim_stream(std::span<const uint8_t> file, int64_t from_ms, int64_t to_ms,
                 std::vector<uint8_t>& out, TrimCut& cut, std::string& error) {
  out.clear();
  cut = {};
  StreamReader r;
  if (!read_stream_header(file, r, error)) return false;
  Meta fin;
  if (std::optional<Trailer> t = read_trailer(file)) fin = std::move(t->meta);
  if (!find_start(r, from_ms, r.at, cut.from_ms, error)) return false;

  // When it began, in Unix seconds: a recording that starts later began later.
  for (auto& [key, value] : r.header.meta) {
    int64_t s = 0;
    if (key != "start") continue;
    const auto [end, bad] = std::from_chars(value.data(), value.data() + value.size(), s);
    if (bad == std::errc{} && end == value.data() + value.size())
      value = std::to_string(s + cut.from_ms / 1000);
  }

  StreamWriter w;
  stream_begin(w, r.header, out);
  Block b;
  while (next_block(r, b, error) && b.time_ms <= to_ms) {
    // The block's own start: a later track's first chunk may be the earlier one.
    w.block_start_ms = b.time_ms - cut.from_ms;
    for (const Chunk& c : b.chunks) {
      if (c.time_ms > to_ms) continue;
      stream_add(w, c.track, c.time_ms - cut.from_ms, c.bytes);
      cut.to_ms = std::max(cut.to_ms, c.time_ms);
    }
    stream_end_block(w, b.keyframe);
    w.block_start_ms = -1;  // also after a block with nothing left in it
  }
  if (!error.empty()) return false;
  if (w.blocks == 0) {
    error = "the recording holds nothing in that stretch";
    return false;
  }
  // Its matches and players are told as they are in what is left; a description that cannot be
  // read is dropped, for it was of the whole.
  metadata::Demo own;
  const bool told = metadata::take_own(fin, own);
  std::erase_if(fin, [](const auto& word) { return word.first == metadata::kMetadataWord; });
  std::vector<int> places;
  if (told) {
    metadata::cut_to(own, cut.from_ms, cut.to_ms, &places);
    metadata::put_own(fin, own);
  }
  std::vector<Picture> pictures = pictures_of(fin);
  cut_pictures(pictures, cut.from_ms, cut.to_ms, places);
  set_pictures(fin, pictures);
  for (auto& [key, value] : fin)
    if (key == "duration_ms") value = std::to_string(cut.to_ms - cut.from_ms);
  stream_finish(w, fin);
  return true;
}

}  // namespace ge::replay
