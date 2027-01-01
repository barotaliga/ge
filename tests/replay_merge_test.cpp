// The replay merge (engine/replay/merge.hpp) over a made match and a sample game's reader: the
// views of one level are synced and kept as a series of kind `views`, every entry the very
// replay file its reader gave; the sync read back from the series' meta is the sync found, to
// the thousandth; two levels' views are grouped, each level on its own timeline; a file no
// reader takes, a reader's refusal and a series that is not one of views or whose lines are
// damaged are refused with the reason.
//
// ge:summary Tests: replay merge groups by level, syncs, writes a views series and reads it back
// ge:keywords test replay-merge merge_views read_views series views meta level sync
// ge:skill replay testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/merge.hpp"
#include "replay/sync.hpp"
#include "replay_merge_sample.hpp"

namespace gr = ge::replay;

namespace {

const gr::ViewReader kReaders[] = {merge_sample::kReader};

std::vector<gr::MergeInput> inputs(const std::vector<std::vector<uint8_t>>& files) {
  std::vector<gr::MergeInput> in;
  for (size_t i = 0; i < files.size(); i++) in.push_back({"view" + std::to_string(i), files[i]});
  return in;
}

}  // namespace

TEST(the_views_of_a_level_become_one_series_with_their_sync) {
  const std::vector<std::vector<uint8_t>> files = {merge_sample::demo("dm2", 0, 0, true),
                                                   merge_sample::demo("dm2", 1, 12345, false),
                                                   merge_sample::demo("dm2", 2, 200000, false)};
  std::vector<uint8_t> out;
  gr::MergedViews m;
  std::string error;
  CHECK_MSG(gr::merge_views(inputs(files), kReaders, {}, "the final", out, m, error), error);
  CHECK(m.levels.size() == 1);
  CHECK(m.views.size() == 3);
  if (m.views.size() != 3) return;
  CHECK(m.views[0].sync.method == gr::SyncMethod::clock);
  CHECK(m.views[1].sync.method == gr::SyncMethod::paths);
  CHECK_MSG(ge::replay::trial::off(m.views[1].sync.offset_ms, 12345) <= 2,
            std::to_string(m.views[1].sync.offset_ms));
  CHECK_MSG(ge::replay::trial::off(m.views[2].sync.offset_ms, 200000) <= 2,
            std::to_string(m.views[2].sync.offset_ms));
  CHECK(m.views[2].player == 2);

  // The series: every entry the reader's own file, the sync in the meta.
  gr::SeriesView s;
  CHECK_MSG(gr::read_series(out, s, error), error);
  CHECK(gr::meta_get(s.meta, gr::kSeriesKind) == "views");
  CHECK(gr::meta_get(s.meta, gr::kSeriesTitle) == "the final");
  CHECK(s.entries.size() == 3);
  if (s.entries.size() != 3) return;
  CHECK(s.entries[1].name == "view1");
  std::vector<gr::ReadView> again;
  CHECK(merge_sample::read(files[1], again, error));
  CHECK(again.size() == 1);
  if (!again.empty())
    CHECK(std::vector<uint8_t>(s.entries[1].bytes.begin(), s.entries[1].bytes.end()) ==
          again[0].ged);

  gr::MergedViews back;
  CHECK_MSG(gr::read_views(s, back, error), error);
  CHECK(back.levels == m.levels);
  CHECK(back.views.size() == 3);
  for (size_t i = 0; i < back.views.size() && i < m.views.size(); i++) {
    const gr::ViewSync& a = m.views[i].sync;
    const gr::ViewSync& b = back.views[i].sync;
    CHECK(back.views[i].player == m.views[i].player);
    CHECK(b.placed == a.placed && b.offset_ms == a.offset_ms && b.method == a.method);
    CHECK(b.evidence == a.evidence && b.error_ms == a.error_ms);
    CHECK(b.spans.size() == a.spans.size());
    for (size_t k = 0; k < a.spans.size() && k < b.spans.size(); k++) {
      CHECK(b.spans[k].from_ms == a.spans[k].from_ms && b.spans[k].to_ms == a.spans[k].to_ms);
      const float d = b.spans[k].confidence - a.spans[k].confidence;
      CHECK(d < 0.001F && d > -0.001F);
    }
  }
  // The eye switches where both are confirmed, and nowhere before the late view began.
  CHECK(gr::can_switch(back.views[0].sync, back.views[1].sync, 300000, 0.5F) ||
        gr::confidence_at(back.views[1].sync, 300000) < 0.5F);
  CHECK(!gr::can_switch(back.views[0].sync, back.views[2].sync, 100000, 0.5F));
}

TEST(a_view_whose_clock_ran_unevenly_keeps_its_bends_cut_and_read_back) {
  // Two views of the made match, the second's clock uneven; the "cut" keeps the file as it is.
  static const auto kTruth = ge::replay::trial::match();
  static const auto recording = [](int player) {
    ge::replay::trial::Recording r;
    r.player = player;
    r.start_ms = int64_t{12345} * player;
    if (player == 1) r.fast_ppm = -20000, r.uneven = 0.04;
    return r;
  };
  const gr::ViewReader reader[] = {
      {[](std::span<const uint8_t> f) { return f.size() == 1; },
       [](std::span<const uint8_t> f, std::vector<gr::ReadView>& out, std::string& error) {
         const bool ok = merge_sample::read(merge_sample::demo("dm2", 0, 0, true), out, error);
         for (gr::ReadView& v : out) v.timeline = ge::replay::trial::view(kTruth, recording(f[0]));
         return ok;
       },
       [](std::span<const uint8_t> ged, int64_t from_ms, int64_t, std::vector<uint8_t>& out,
          gr::TrimCut& cut, std::string&) {
         out.assign(ged.begin(), ged.end());
         cut.from_ms = from_ms;
         return true;
       }}};
  // The uneven view first: what the other began with is cut from it.
  const std::vector<std::vector<uint8_t>> files = {{1}, {2}};
  for (const bool trim : {false, true}) {
    std::vector<uint8_t> out;
    gr::MergedViews m, back;
    gr::SeriesView s;
    std::string error;
    CHECK_MSG(gr::merge_views(inputs(files), reader, {}, "", out, m, error, trim), error);
    CHECK_MSG(gr::read_series(out, s, error) && gr::read_views(s, back, error), error);
    if (back.views.size() != 2) return;
    const gr::ViewSync& bent = m.views[1].sync;
    CHECK(!bent.bends.empty());
    CHECK(back.views[1].sync.bends.size() == bent.bends.size());
    CHECK(back.views[0].sync.bends.empty());
    // One moment of the match in both files, by what was read back.
    const int64_t cut0 = trim ? m.cuts[0].start_ms : 0, cut1 = trim ? m.cuts[1].start_ms : 0;
    CHECK(trim ? cut0 > 10000 : cut0 == 0);
    for (const int64_t server : {int64_t{60000}, int64_t{333000}, int64_t{520000}}) {
      const int64_t a = ge::replay::trial::local(recording(1), server) - cut0;
      const int64_t b = ge::replay::trial::local(recording(2), server) - cut1;
      const int64_t apart = ge::replay::trial::off(gr::to_timeline(back.views[0].sync, a),
                                                   gr::to_timeline(back.views[1].sync, b));
      CHECK_MSG(apart <= 130, std::to_string(apart));
    }
  }
}

TEST(two_levels_views_are_grouped_each_on_its_own_timeline) {
  const std::vector<std::vector<uint8_t>> files = {
      merge_sample::demo("dm2", 0, 0, false), merge_sample::demo("dm3", 0, 0, false),
      merge_sample::demo("dm2", 1, 7000, false), merge_sample::demo("dm3", 1, 90000, false)};
  std::vector<uint8_t> out;
  gr::MergedViews m;
  std::string error;
  CHECK_MSG(gr::merge_views(inputs(files), kReaders, {}, "", out, m, error), error);
  CHECK(m.levels == (std::vector<std::string>{"dm2", "dm3"}));
  CHECK(m.views.size() == 4);
  if (m.views.size() != 4) return;
  // dm2's two views, then dm3's.
  CHECK(m.views[0].name == "view0" && m.views[1].name == "view2");
  CHECK(m.views[2].name == "view1" && m.views[3].name == "view3");
  CHECK(m.views[1].level == 0 && m.views[3].level == 1);
  CHECK_MSG(ge::replay::trial::off(m.views[1].sync.offset_ms, 7000) <= 2,
            std::to_string(m.views[1].sync.offset_ms));
  CHECK_MSG(ge::replay::trial::off(m.views[3].sync.offset_ms, 90000) <= 2,
            std::to_string(m.views[3].sync.offset_ms));
}

TEST(a_recording_kept_across_a_map_change_gives_a_view_a_level) {
  const std::vector<std::vector<uint8_t>> files = {merge_sample::demo("dm2+dm3", 0, 0, false),
                                                   merge_sample::demo("dm3", 1, 7000, false)};
  std::vector<uint8_t> out;
  gr::MergedViews m;
  std::string error;
  CHECK_MSG(gr::merge_views(inputs(files), kReaders, {}, "", out, m, error), error);
  CHECK(m.levels == (std::vector<std::string>{"dm2", "dm3"}));
  CHECK(m.views.size() == 3);
  if (m.views.size() != 3) return;
  CHECK(m.views[0].name == "view0-dm2" && m.views[0].level == 0);
  CHECK(m.views[1].name == "view0-dm3" && m.views[1].level == 1);
  CHECK(m.views[2].name == "view1" && m.views[2].level == 1);
  CHECK(m.views[2].sync.placed);
}

TEST(coarse_coordinates_still_fit) {
  // The second view saw other players in whole units and its own in eighths.
  const ge::replay::trial::Truth t = ge::replay::trial::match();
  ge::replay::trial::Recording a, b;
  b.player = 1;
  b.start_ms = 12345;
  b.jitter_ms = 60;
  std::vector<gr::ViewTimeline> views = {ge::replay::trial::view(t, a),
                                         ge::replay::trial::view(t, b)};
  for (gr::SyncPath& p : views[1].paths) {
    if (p.player == 1) continue;
    p.step = 8;
    for (gr::SyncPoint& q : p.points) {
      q.x = static_cast<float>(static_cast<int>(q.x / 8) * 8);
      q.y = static_cast<float>(static_cast<int>(q.y / 8) * 8);
    }
  }
  std::vector<gr::ViewSync> s;
  CHECK(gr::sync_views(views, {}, s));
  if (s.size() != 2) return;
  CHECK(s[1].method == gr::SyncMethod::paths);
  CHECK_MSG(ge::replay::trial::off(s[1].offset_ms, 12345) <= 5, std::to_string(s[1].offset_ms));
}

TEST(what_cannot_be_merged_or_read_back_is_refused_with_the_reason) {
  std::vector<uint8_t> out;
  gr::MergedViews m;
  std::string error;
  CHECK(!gr::merge_views({}, kReaders, {}, "", out, m, error));
  CHECK(error == "no file to merge");
  const std::vector<std::vector<uint8_t>> junk = {{'n', 'o'}};
  CHECK(!gr::merge_views(inputs(junk), kReaders, {}, "", out, m, error));
  CHECK(error == "view0: no linked game reads it");
  const std::vector<std::vector<uint8_t>> bad = {merge_sample::demo("broken", 0, 0, false)};
  CHECK(!gr::merge_views(inputs(bad), kReaders, {}, "", out, m, error));
  CHECK(error == "view0: the recording ends inside its first frame");

  // A series of matches is not one of views.
  std::vector<uint8_t> plain;
  gr::series_begin(plain, {{std::string(gr::kSeriesKind), "matches"}});
  gr::SeriesView s;
  CHECK(gr::read_series(plain, s, error));
  CHECK(!gr::read_views(s, m, error));
  CHECK(error == "the series is not one of views (its kind is 'matches')");
  // A sync line cut short.
  const std::vector<std::vector<uint8_t>> one = {merge_sample::demo("dm2", 0, 0, true)};
  CHECK(gr::merge_views(inputs(one), kReaders, {}, "", out, m, error));
  CHECK(gr::read_series(out, s, error));
  for (auto& [k, v] : s.meta)
    if (k == "sync.0") v += " 5";
  CHECK(!gr::read_views(s, m, error));
  CHECK(error == "the series' sync for entry 1 is damaged");
}
