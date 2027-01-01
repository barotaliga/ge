// The merge's grouping by level and the sync's lines in a series' meta (merge.hpp).
//
// ge:summary Replay merge: inputs read and grouped by level, synced, written; the meta's lines
// ge:keywords replay-merge merge_views read_views meta view-line sync-line level series
// ge:skill replay
// ge:test tests/replay_merge_test.cpp
#include "replay/merge.hpp"

#include <algorithm>
#include <charconv>
#include <cstdlib>
#include <utility>

namespace ge::replay {

namespace {

// Whole numbers of a meta line, split on `sep`; false when a field is not one.
bool numbers(std::string_view text, char sep, std::vector<int64_t>& out) {
  out.clear();
  if (text.empty()) return true;
  for (size_t at = 0;;) {
    const size_t end = text.find(sep, at);
    const std::string_view field = text.substr(at, end == std::string_view::npos ? end : end - at);
    int64_t v = 0;
    const auto r = std::from_chars(field.data(), field.data() + field.size(), v);
    if (field.empty() || r.ec != std::errc() || r.ptr != field.data() + field.size()) return false;
    out.push_back(v);
    if (end == std::string_view::npos) return true;
    at = end + 1;
  }
}

int64_t rounded(double v) { return static_cast<int64_t>(v + (v >= 0 ? 0.5 : -0.5)); }

// `view.<n>`: level, player, placed, offset, drift in thousandths of a part in a million, error,
// method, evidence.
std::string view_line(const ViewEntry& e) {
  const ViewSync& s = e.sync;
  std::string o;
  for (const int64_t v : {int64_t{e.level}, int64_t{e.player}, int64_t{s.placed}, s.offset_ms,
                          rounded(s.drift_ppm * 1000), s.error_ms, static_cast<int64_t>(s.method),
                          int64_t{s.evidence}}) {
    if (!o.empty()) o += ' ';
    o += std::to_string(v);
  }
  return o;
}

// `sync.<n>`: a span a group of four (from, to, confidence in thousandths, method).
std::string sync_line(const ViewSync& s) {
  std::string o;
  for (const SyncSpan& p : s.spans) {
    if (!o.empty()) o += ' ';
    o += std::to_string(p.from_ms);
    o += ' ';
    o += std::to_string(p.to_ms);
    o += ' ';
    o += std::to_string(rounded(static_cast<double>(p.confidence) * 1000));
    o += ' ';
    o += std::to_string(static_cast<int>(p.method));
  }
  return o;
}

// `bend.<n>`: a bend a pair, the view's own time and the offset there. Written only for a view
// whose clock ran unevenly.
std::string bend_line(const ViewSync& s) {
  std::string o;
  for (const SyncBend& b : s.bends) {
    if (!o.empty()) o += ' ';
    o += std::to_string(b.local_ms);
    o += ' ';
    o += std::to_string(b.offset_ms);
  }
  return o;
}

// One level's views cut to the stretch the placed ones share: `read[i]`, `games[i]` and `views[i]`
// are view i's. False with the reason when they share none.
bool trim_level(std::span<ReadView*> read, std::span<const ViewReader*> games,
                std::span<ViewEntry> views, std::span<ViewCut> cuts, std::string& error) {
  size_t last_in = views.size(), first_out = views.size();
  int64_t from = 0, to = 0;
  for (size_t i = 0; i < views.size(); i++) {
    const ViewSync& s = views[i].sync;
    if (!s.placed) continue;
    const int64_t begins = to_timeline(s, read[i]->timeline.start_ms);
    const int64_t ends = to_timeline(s, read[i]->timeline.end_ms);
    if (last_in == views.size() || begins > from) {
      from = begins;
      last_in = i;
    }
    if (first_out == views.size() || ends < to) {
      to = ends;
      first_out = i;
    }
  }
  if (last_in == views.size()) return true;  // none placed: nothing says what they share
  if (from >= to) {
    error = "nothing to keep on " + read[last_in]->level + ": " + views[last_in].name +
            " begins after " + views[first_out].name + " ends";
    return false;
  }
  for (size_t i = 0; i < views.size(); i++) {
    ViewSync& s = views[i].sync;
    if (!s.placed) continue;
    const ViewTimeline& t = read[i]->timeline;
    const int64_t since = std::max(to_local(s, from), t.start_ms);
    const int64_t until = std::min(to_local(s, to), t.end_ms);
    if (since == t.start_ms && until == t.end_ms) continue;  // all of it is shared
    std::vector<uint8_t> shorter;
    TrimCut cut;
    if (games[i]->cut == nullptr) {
      error = views[i].name + ": a recording of this kind cannot be cut";
      return false;
    }
    if (!games[i]->cut(read[i]->ged, since, until, shorter, cut, error)) {
      error.insert(0, ": ").insert(0, views[i].name);
      return false;
    }
    read[i]->ged = std::move(shorter);
    cuts[i] = {std::max<int64_t>(0, cut.from_ms - t.start_ms), t.end_ms - until};
    // The spans before the offset moves: they are on the timeline, which stays where it was.
    const int64_t begins = to_timeline(s, cut.from_ms), ends = to_timeline(s, until);
    std::erase_if(s.spans,
                  [&](const SyncSpan& p) { return p.to_ms <= begins || p.from_ms >= ends; });
    for (SyncSpan& p : s.spans) {
      p.from_ms = std::max(p.from_ms, begins);
      p.to_ms = std::min(p.to_ms, ends);
    }
    // The file's time starts at 0 there.
    s.offset_ms += cut.from_ms + rounded(s.drift_ppm * static_cast<double>(cut.from_ms) / 1e6);
    for (SyncBend& b : s.bends) {
      b.local_ms -= cut.from_ms;
      b.offset_ms += cut.from_ms;
    }
  }
  return true;
}

}  // namespace

bool merge_views(std::span<const MergeInput> inputs, std::span<const ViewReader> readers,
                 const SyncOptions& options, std::string_view title, std::vector<uint8_t>& out,
                 MergedViews& merged, std::string& error, bool trim) {
  merged = {};
  if (inputs.empty()) {
    error = "no file to merge";
    return false;
  }
  std::vector<ReadView> read;
  std::vector<const ViewReader*> game_of;
  std::vector<std::string> names;
  std::vector<int> level_of;
  for (const MergeInput& in : inputs) {
    const ViewReader* reader = nullptr;
    for (const ViewReader& r : readers)
      if (r.mine && r.read && r.mine(in.bytes)) {
        reader = &r;
        break;
      }
    if (!reader) {
      error = in.name + ": no linked game reads it";
      return false;
    }
    std::string why;
    std::vector<ReadView> views;
    if (!reader->read(in.bytes, views, why) || views.empty()) {
      error = in.name + ": " + (why.empty() ? "its game's reader found no level in it" : why);
      return false;
    }
    for (ReadView& v : views) {
      if (!is_stream(v.ged)) {
        error = in.name + ": its game's reader gave no replay file";
        return false;
      }
      size_t l = 0;
      while (l < merged.levels.size() && merged.levels[l] != v.level) l++;
      if (l == merged.levels.size()) merged.levels.push_back(v.level);
      level_of.push_back(static_cast<int>(l));
      std::string name = in.name;
      if (views.size() > 1) name.append("-").append(v.level);
      names.push_back(std::move(name));
      read.push_back(std::move(v));
      game_of.push_back(reader);
    }
  }
  // Level by level, a level's views in the order given.
  std::vector<size_t> order;
  for (size_t l = 0; l < merged.levels.size(); l++) {
    std::vector<size_t> members;
    std::vector<ViewTimeline> timelines;
    for (size_t i = 0; i < read.size(); i++)
      if (level_of[i] == static_cast<int>(l)) {
        members.push_back(i);
        timelines.push_back(read[i].timeline);
      }
    std::vector<ViewSync> sync;
    sync_views(timelines, options, sync);
    for (size_t k = 0; k < members.size(); k++) {
      order.push_back(members[k]);
      merged.views.push_back(
          {names[members[k]], static_cast<int>(l), timelines[k].player, std::move(sync[k])});
    }
    if (!trim) continue;
    std::vector<ReadView*> of_level;
    std::vector<const ViewReader*> games;
    for (const size_t i : members) {
      of_level.push_back(&read[i]);
      games.push_back(game_of[i]);
    }
    merged.cuts.resize(merged.views.size());
    if (!trim_level(of_level, games, std::span(merged.views).last(members.size()),
                    std::span(merged.cuts).last(members.size()), error))
      return false;
  }
  Meta meta{{std::string(kSeriesKind), std::string(kSeriesKindViews)}};
  if (!title.empty()) meta.emplace_back(std::string(kSeriesTitle), std::string(title));
  for (size_t l = 0; l < merged.levels.size(); l++)
    meta.emplace_back("level." + std::to_string(l), merged.levels[l]);
  for (size_t n = 0; n < merged.views.size(); n++) {
    meta.emplace_back("view." + std::to_string(n), view_line(merged.views[n]));
    meta.emplace_back("sync." + std::to_string(n), sync_line(merged.views[n].sync));
    if (!merged.views[n].sync.bends.empty())
      meta.emplace_back("bend." + std::to_string(n), bend_line(merged.views[n].sync));
  }
  series_begin(out, meta);
  for (size_t n = 0; n < order.size(); n++)
    if (!series_add(out, merged.views[n].name, read[order[n]].ged, error)) {
      error.insert(0, ": ").insert(0, merged.views[n].name);
      return false;
    }
  return true;
}

bool read_views(const SeriesView& series, MergedViews& out, std::string& error) {
  out = {};
  if (meta_get(series.meta, kSeriesKind) != kSeriesKindViews) {
    error =
        "the series is not one of views (its kind is '" + meta_get(series.meta, kSeriesKind) + "')";
    return false;
  }
  for (size_t l = 0;; l++) {
    const std::string key = "level." + std::to_string(l);
    bool found = false;
    for (const auto& [k, v] : series.meta)
      if (k == key) {
        out.levels.push_back(v);
        found = true;
      }
    if (!found) break;
  }
  for (size_t n = 0; n < series.entries.size(); n++) {
    const std::string at = std::to_string(n);
    std::vector<int64_t> v, s, b;
    if (!numbers(meta_get(series.meta, "view." + at), ' ', v) || v.size() != 8 ||
        !numbers(meta_get(series.meta, "sync." + at), ' ', s) || s.size() % 4 != 0 || v[0] < 0 ||
        v[0] >= static_cast<int64_t>(out.levels.size()) || v[6] < 0 || v[6] > 3 ||
        !numbers(meta_get(series.meta, "bend." + at), ' ', b) || b.size() % 2 != 0) {
      error = "the series' sync for entry " + std::to_string(n + 1) + " is damaged";
      return false;
    }
    ViewEntry e;
    e.name = series.entries[n].name;
    e.level = static_cast<int>(v[0]);
    e.player = static_cast<int32_t>(v[1]);
    e.sync.placed = v[2] != 0;
    e.sync.offset_ms = v[3];
    e.sync.drift_ppm = static_cast<double>(v[4]) / 1000;
    e.sync.error_ms = v[5];
    e.sync.method = static_cast<SyncMethod>(v[6]);
    e.sync.evidence = static_cast<int>(v[7]);
    for (size_t i = 0; i < b.size(); i += 2) {
      // Time never stands still or turns round on either side.
      if (!e.sync.bends.empty() &&
          (b[i] <= e.sync.bends.back().local_ms ||
           b[i] + b[i + 1] <= e.sync.bends.back().local_ms + e.sync.bends.back().offset_ms)) {
        error = "the series' sync for entry " + std::to_string(n + 1) + " is damaged";
        return false;
      }
      e.sync.bends.push_back({b[i], b[i + 1]});
    }
    for (size_t i = 0; i < s.size(); i += 4) {
      if (s[i + 3] < 0 || s[i + 3] > 3) {
        error = "the series' sync for entry " + std::to_string(n + 1) + " is damaged";
        return false;
      }
      e.sync.spans.push_back(
          {s[i], s[i + 1], static_cast<float>(s[i + 2]) / 1000, static_cast<SyncMethod>(s[i + 3])});
    }
    out.views.push_back(std::move(e));
  }
  return true;
}

}  // namespace ge::replay
