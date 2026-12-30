// A replay file cut to a stretch (engine/replay/trim.hpp): it opens at the last keyframe before
// the stretch with its time from 0, ends at the last chunk in it, keeps every chunk between byte
// for byte and has an index and a length of its own. A merge that trims (merge.hpp) keeps what
// every placed view of a level covers, each level by itself, and the sync still says where each
// lies.
//
// ge:summary Tests: a replay file cut to a stretch, and a merge trimmed to what its views share
// ge:keywords test replay trim cut trim_stream replay-merge common-range keyframe duration
// ge:skill replay testing
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/merge.hpp"
#include "replay/metadata_own.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "replay/trim.hpp"

namespace gr = ge::replay;
using Bytes = std::vector<uint8_t>;

namespace {

// A recording of `end_ms`: a chunk every 100 ms holding its own time, a second track's chunk a
// little before each, a block a second and a keyframe every fifth.
Bytes recording(int64_t end_ms) {
  gr::StreamHeader h;
  h.game = "sample";
  h.meta = {{"map", "dm2"}};
  h.tracks = {{1, gr::TrackKind::messages, gr::TrackCodec::zstd, "frames"},
              {2, gr::TrackKind::events, gr::TrackCodec::stored, "events"}};
  Bytes out;
  gr::StreamWriter w;
  gr::stream_begin(w, h, out);
  for (int64_t t = 0; t < end_ms; t += 100) {
    if (t > 0 && t % 1000 == 0) gr::stream_end_block(w, (t / 1000 - 1) % 5 == 0);
    const std::string text = std::to_string(t);
    const Bytes b(text.begin(), text.end());
    gr::stream_add(w, 2, t, b);
    gr::stream_add(w, 1, t + 10, b);
  }
  gr::stream_end_block(w, (end_ms / 1000 - 1) % 5 == 0);
  gr::stream_finish(
      w, {{"duration_ms", std::to_string(end_ms)}, {"winner", "Ann"}, {"metadata", "{}"}});
  return out;
}

std::vector<gr::Chunk> chunks(std::span<const uint8_t> file, uint32_t track) {
  std::vector<gr::Chunk> all;
  gr::StreamReader r;
  gr::Block b;
  std::string error;
  CHECK_MSG(gr::read_stream_header(file, r, error), error);
  while (gr::next_block(r, b, error))
    for (const gr::Chunk& c : b.chunks)
      if (c.track == track) all.push_back(c);
  CHECK_MSG(error.empty(), error);
  return all;
}

std::string text_of(const gr::Chunk& c) { return {c.bytes.begin(), c.bytes.end()}; }

// "TRIM <level>[+<level>] <start> <end>": a view of each level that covers start to end of the
// match, its packets carrying the server's time; "TRIMBLIND": nothing to place it by.
bool mine(std::span<const uint8_t> f) { return f.size() > 4 && f[0] == 'T' && f[1] == 'R'; }
bool read(std::span<const uint8_t> f, std::vector<gr::ReadView>& out, std::string&) {
  char word[16] = {}, level[16] = {};
  long long start = 0, end = 0;
  const std::string text(f.begin(), f.end());
  if (std::sscanf(text.c_str(), "%15s %15s %lld %lld", word, level, &start, &end) != 4)
    return false;
  gr::ReadView v;
  v.level = level;
  v.ged = recording(end - start);
  v.timeline.end_ms = end - start;
  if (std::string(word) == "TRIM")
    for (int64_t t = 0; t <= end - start; t += 1000) v.timeline.clock.push_back({t, t + start});
  out.push_back(std::move(v));
  return true;
}
const gr::ViewReader kReaders[] = {{mine, read, gr::trim_stream}};

struct Merged {
  Bytes file;
  gr::MergedViews views;
  std::string error;
  bool ok = false;
};
Merged merge(const std::vector<std::string>& demos, bool trim,
             std::span<const gr::ViewReader> readers = kReaders) {
  std::vector<Bytes> files;
  files.reserve(demos.size());
  for (const std::string& d : demos) files.emplace_back(d.begin(), d.end());
  std::vector<gr::MergeInput> in;
  for (size_t i = 0; i < files.size(); i++) in.push_back({"view" + std::to_string(i), files[i]});
  Merged m;
  m.ok = gr::merge_views(in, readers, {}, "", m.file, m.views, m.error, trim);
  return m;
}

}  // namespace

TEST(a_cut_opens_at_a_keyframe_and_ends_where_it_was_asked_to) {
  const Bytes whole = recording(20000);
  Bytes out;
  gr::TrimCut cut;
  std::string error;
  CHECK_MSG(gr::trim_stream(whole, 7300, 12345, out, cut, error), error);
  CHECK(cut.from_ms == 5000 && cut.to_ms == 12310);  // the keyframe of the sixth second
  for (const uint32_t track : {1U, 2U}) {
    const std::vector<gr::Chunk> was = chunks(whole, track), is = chunks(out, track);
    CHECK(is.size() == 74);  // 5.0 s to 12.3 s, one each 100 ms
    if (is.empty()) return;
    CHECK(text_of(is.front()) == "5000" && text_of(is.back()) == "12300");
    for (size_t i = 0; i < is.size() && i + 50 < was.size(); i++)
      CHECK(is[i].bytes == was[i + 50].bytes && is[i].time_ms == was[i + 50].time_ms - 5000);
  }
  const auto t = gr::read_trailer(out);
  CHECK(t.has_value());
  if (!t) return;
  CHECK(gr::meta_get(t->meta, "duration_ms") == "7310");
  CHECK(gr::meta_get(t->meta, "winner") == "Ann");
  CHECK(gr::meta_get(t->meta, "metadata").empty());  // it described the whole recording
  CHECK(t->index.size() == 8 && t->index[0].keyframe && t->index[0].time_ms == 0);
  CHECK(t->index[5].keyframe && !t->index[1].keyframe);
  gr::BlockPeek p;
  for (const gr::BlockEntry& e : t->index)
    CHECK(gr::peek_block(out, static_cast<size_t>(e.offset), p, error) == 1 &&
          p.time_ms == e.time_ms);
}

TEST(a_cut_tells_of_the_matches_that_are_left) {
  namespace md = gr::metadata;
  const Bytes file = recording(20'000);
  md::Demo d;
  d.start = "2004-01-01T00:00:00Z";
  d.matches.emplace().resize(2);
  d.matches->at(0).start_ms = 0;
  d.matches->at(0).end_ms = 4'000;
  d.matches->at(1).map = "dm6";
  d.matches->at(1).start_ms = 8'000;
  d.matches->at(1).end_ms = 15'000;
  std::string error;
  gr::Meta fin{{"duration_ms", "20000"}};
  md::put_own(fin, d);
  gr::StreamReader r;
  CHECK(gr::read_stream_header(file, r, error));
  r.header.meta.emplace_back("start", "1072915200");
  Bytes dated;
  gr::StreamWriter w;
  gr::stream_begin(w, r.header, dated);
  gr::Block b;
  while (gr::next_block(r, b, error)) {
    for (const gr::Chunk& c : b.chunks) gr::stream_add(w, c.track, c.time_ms, c.bytes);
    gr::stream_end_block(w, b.keyframe);
  }
  gr::stream_finish(w, fin);

  Bytes out;
  gr::TrimCut cut;
  CHECK_MSG(gr::trim_stream(dated, 6'000, 17'000, out, cut, error), error);
  const std::optional<gr::Trailer> t = gr::read_trailer(out);
  md::Demo left;
  CHECK(t && md::take_own(t->meta, left));
  const std::vector<md::Match>& all = md::known(left.matches);
  CHECK(all.size() == 1);
  if (all.size() != 1) return;
  CHECK(all[0].map == "dm6" && all[0].start_ms == 8'000 - cut.from_ms && !all[0].cut_end);
  CHECK(left.duration_ms == cut.to_ms - cut.from_ms);
  gr::StreamReader now;
  CHECK(gr::read_stream_header(out, now, error));
  const int64_t began = 1072915200 + cut.from_ms / 1000;
  CHECK(cut.from_ms > 0 && now.header.meta.back().second == std::to_string(began));
  CHECK(left.start == md::date_text(began));
}

TEST(a_cut_of_everything_changes_no_chunk_and_an_empty_one_is_refused) {
  const Bytes whole = recording(3000);
  Bytes out;
  gr::TrimCut cut;
  std::string error;
  CHECK_MSG(gr::trim_stream(whole, -500, 99999, out, cut, error), error);
  CHECK(chunks(out, 1).size() == 30 && cut.from_ms == 0);
  CHECK(!gr::trim_stream(whole, -500, -100, out, cut, error));
  CHECK(error == "the recording holds nothing in that stretch");
  const Bytes junk = {1, 2, 3};
  CHECK(!gr::trim_stream(junk, 0, 1000, out, cut, error));
}

TEST(a_trimmed_merge_keeps_what_every_view_covers) {
  // The match from 10 s to 60 s, from 31 s to 80 s, from 0 to 52 s: they share 31 s to 52 s.
  const std::vector<std::string> demos = {"TRIM dm2 10000 60000", "TRIM dm2 31000 80000",
                                          "TRIM dm2 0 52000"};
  const Merged whole = merge(demos, false), m = merge(demos, true);
  CHECK_MSG(whole.ok && m.ok, whole.error + m.error);
  if (!m.ok) return;
  CHECK(whole.views.cuts.empty());
  CHECK(m.views.cuts.size() == 3);
  // Each opens at its own last keyframe before 31 s: 21 s in is the keyframe at 20 s, and so on.
  CHECK(m.views.cuts[0].start_ms == 20000 && m.views.cuts[0].end_ms == 8000);
  CHECK(m.views.cuts[1].start_ms == 0 && m.views.cuts[1].end_ms == 28000);
  CHECK(m.views.cuts[2].start_ms == 30000 && m.views.cuts[2].end_ms == 0);
  gr::SeriesView s;
  gr::MergedViews back;
  std::string error;
  CHECK_MSG(gr::read_series(m.file, s, error) && gr::read_views(s, back, error), error);
  const int64_t starts[] = {10000, 31000, 0};
  for (size_t i = 0; i < 3 && i < s.entries.size(); i++) {
    const gr::ViewSync& sync = back.views[i].sync;
    // What a chunk says of its own time, by the view's old start, is where the sync puts it.
    const std::vector<gr::Chunk> all = chunks(s.entries[i].bytes, 2);
    CHECK(!all.empty());
    for (const gr::Chunk* c : {&all.front(), &all.back()})
      CHECK(gr::to_timeline(sync, c->time_ms) == std::stoll(text_of(*c)) + starts[i]);
    CHECK(gr::to_timeline(sync, all.back().time_ms) <= 52000);
    CHECK(!sync.spans.empty());
    for (const gr::SyncSpan& p : sync.spans)
      CHECK(p.from_ms >= gr::to_timeline(sync, 0) && p.to_ms <= 52000);
  }
  CHECK(gr::can_switch(back.views[0].sync, back.views[1].sync, 40000, 0.5F));
}

TEST(each_level_is_trimmed_by_itself_and_an_unplaced_view_is_kept_whole) {
  const Merged m = merge({"TRIM dm2 0 30000", "TRIM dm3 0 40000", "TRIM dm2 0 12000",
                          "TRIM dm3 25000 50000", "TRIMBLIND dm3 0 9000"},
                         true);
  CHECK_MSG(m.ok, m.error);
  if (!m.ok || m.views.views.size() != 5) return;
  CHECK(m.views.cuts[0].end_ms == 18000 && m.views.cuts[1].end_ms == 0);
  CHECK(m.views.cuts[2].start_ms == 25000 && m.views.cuts[3].end_ms == 10000);
  CHECK(!m.views.views[4].sync.placed);
  CHECK(m.views.cuts[4].start_ms == 0 && m.views.cuts[4].end_ms == 0);
  gr::SeriesView s;
  std::string error;
  CHECK(gr::read_series(m.file, s, error));
  const Bytes blind = recording(9000);
  CHECK(std::ranges::equal(s.entries[4].bytes, blind));
}

TEST(views_that_share_nothing_are_refused_by_name) {
  const std::vector<std::string> demos = {"TRIM dm2 0 30000", "TRIM dm2 40000 60000"};
  const Merged m = merge(demos, true);
  CHECK(!m.ok);
  CHECK_MSG(m.error == "nothing to keep on dm2: view1 begins after view0 ends", m.error);
  CHECK(merge(demos, false).ok);
}

TEST(a_game_that_cannot_cut_its_recordings_is_refused_unless_nothing_is_cut) {
  const gr::ViewReader uncut[] = {{mine, read}};
  const Merged m = merge({"TRIM dm2 0 30000", "TRIM dm2 0 12000"}, true, uncut);
  CHECK(!m.ok);
  CHECK(m.error == "view0: a recording of this kind cannot be cut");
  CHECK(merge({"TRIM dm2 0 30000", "TRIM dm2 0 12000"}, false, uncut).ok);
  CHECK(merge({"TRIM dm2 0 30000", "TRIM dm2 0 30000"}, true, uncut).ok);
}
