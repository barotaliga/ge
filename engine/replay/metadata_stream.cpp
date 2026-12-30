// The generic words of a `.ged` read into one match.
//
// ge:summary Demo metadata of a .ged: its header, its final meta, its report, its last block
// ge:keywords demo-metadata ged header trailer score team_score report cut-short duration
// ge:skill replay
// ge:test tests/replay_metadata_index_test.cpp
#include "replay/metadata_stream.hpp"

#include <algorithm>
#include <charconv>
#include <optional>
#include <utility>

#include "net/report.hpp"
#include "replay/stream.hpp"

namespace ge::replay::metadata {

namespace {

std::pair<std::string_view, std::string_view> at_tab(std::string_view s) {
  const size_t t = s.find('\t');
  if (t == s.npos) return {s, {}};
  return {s.substr(0, t), s.substr(t + 1)};
}

std::optional<int64_t> whole(std::string_view s) {
  int64_t v = 0;
  const auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), v);
  if (ec != std::errc() || p != s.data() + s.size()) return std::nullopt;
  return v;
}

Text text(std::string_view s) { return s.empty() ? Text() : Text(std::string(s)); }

struct Gather {
  Demo& d;
  Match match;

  MatchPlayer& player(std::string_view name) {
    if (!d.players) d.players.emplace();
    if (!match.players) match.players.emplace();
    for (size_t i = 0; i < d.players->size(); i++)
      if ((*d.players)[i].name == name) return (*match.players)[i];
    Player p;
    p.id = static_cast<int64_t>(d.players->size()) + 1;
    p.name = name;
    MatchPlayer row;
    row.player = p.id;
    d.players->push_back(std::move(p));
    return match.players->emplace_back(std::move(row));
  }
  Team& team(std::string_view name) {
    if (!match.teams) match.teams.emplace();
    for (Team& t : *match.teams)
      if (t.name == name) return t;
    Team t;
    t.name = name;
    return match.teams->emplace_back(std::move(t));
  }

  void header(const StreamHeader& h) {
    d.recording.emplace().type = "ged";
    if (!h.game.empty()) d.game = h.game;
    for (const auto& [k, v] : h.meta) {
      if (k == "map") {
        match.map = v;
      } else if (k == "mode") {
        match.mode = text(v);
      } else if (k == "server") {
        if (!v.empty()) d.server.emplace().name = v;
      } else if (k == "title") {
        d.title = text(v);
      } else if (k == "start") {
        if (const auto s = whole(v); s && *s > 0) d.start = date_text(*s);
      } else if (k == "tag") {
        if (!d.tags) d.tags.emplace();
        d.tags->push_back(v);
      } else if (k == "team") {
        team(v);
      } else if (k == "player") {
        const auto [name, side] = at_tab(v);
        player(name).team = text(side);
      }
    }
  }

  void report(const net::MatchReport& r) {
    match.duration_ms = r.duration_ms;
    if (r.start_s > 0) match.start = date_text(r.start_s);
    match.end = r.ended == net::MatchEnd::limit     ? "limit"
                : r.ended == net::MatchEnd::forfeit ? "forfeit"
                                                    : "aborted";
    for (const net::ReportTeam& t : r.teams) team(t.name).score = t.score;
    for (const net::ReportPlayer& p : r.players) {
      MatchPlayer& row = player(p.name);
      if (!p.team.empty()) row.team = p.team;
      row.score = p.score;
      row.deaths = p.deaths;
      row.played_ms = p.seconds * 1000;
      if (p.ping_avg > 0) row.ping_ms = p.ping_avg;
      if (d.players) d.players->at(static_cast<size_t>(row.player - 1)).bot = p.bot;
      Stats s;  // no kills: a report's frags are a sum with what was taken off
      s.suicides = std::max<int64_t>(p.suicides, 0);
      s.team_kills = std::max<int64_t>(p.team_kills, 0);
      if (p.ping_max > 0) {
        s.ping_min_ms = p.ping_min;
        s.ping_avg_ms = p.ping_avg;
        s.ping_max_ms = p.ping_max;
      }
      row.stats = std::move(s);
    }
  }

  void trailer(const Trailer& t) {
    for (const auto& [k, v] : t.meta) {
      if (k == "duration_ms") {
        d.duration_ms = whole(v);
      } else if (k == "score") {
        const auto [name, score] = at_tab(v);
        player(name).score = whole(score);
      } else if (k == "team_score") {
        const auto [name, score] = at_tab(v);
        team(name).score = whole(score);
      } else if (k == "report") {
        net::MatchReport r;
        std::string why;
        if (net::report_from_text(v, r, why)) report(r);  // a damaged one is passed over
      }
    }
  }
};

// How far the whole blocks of a recording with no final meta reach: from the first one's start to
// the last one's. A recorder may count from its server's start, so the first need not be at 0.
int64_t reach_ms(const StreamReader& r) {
  int64_t first = -1, last = 0;
  size_t at = r.at;
  BlockPeek b;
  std::string error;
  while (at < r.bytes.size() && peek_block(r.bytes, at, b, error) > 0) {
    if (first < 0) first = b.time_ms;
    last = b.time_ms;
    at += b.size;
  }
  return first < 0 ? 0 : last - first;
}

bool read_stream(std::span<const uint8_t> file, std::string_view, Demo& out, std::string& error) {
  return demo_of_stream(file, out, error);
}
bool stream_mine(std::span<const uint8_t> file, std::string_view) { return is_stream(file); }

constexpr std::string_view kEndings[] = {".ged"};

}  // namespace

bool demo_of_stream(std::span<const uint8_t> file, Demo& out, std::string& error) {
  StreamReader r;
  if (!read_stream_header(file, r, error)) return false;
  const std::optional<Trailer> end = read_trailer(file);
  if (end)
    for (const auto& [k, v] : end->meta) {
      if (k != kMetadataWord) continue;
      Metadata own;
      std::string why;
      if (!read_metadata(v, own, why) || own.index) break;  // the plain words say less, and still
      const std::string name = std::move(out.filename);
      out = std::move(own.demos.front());
      out.filename = name;
      return true;
    }
  Gather g{out, {}};
  g.header(r.header);
  if (end) {
    g.trailer(*end);
  } else {
    out.duration_ms = reach_ms(r);
    set_source(out.sources, "duration_ms", kCalculated);
    if (out.recording) out.recording->complete = false;
  }
  if (!g.match.map.empty() || g.match.players || g.match.teams)
    out.matches.emplace().push_back(std::move(g.match));
  return true;
}

const DemoReader& stream_reader() {
  static const DemoReader reader{kEndings, stream_mine, read_stream};
  return reader;
}

}  // namespace ge::replay::metadata
