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

std::string plain_name(std::string_view raw, PlainName plain) {
  if (plain == nullptr) return std::string(raw);
  std::string name = plain(raw);
  return name.empty() ? "?" : name;
}

Player& add_player(Demo& demo, std::string_view raw, PlainName plain) {
  std::vector<Player>& all = demo.players ? *demo.players : demo.players.emplace();
  Player& p = all.emplace_back();
  p.id = static_cast<int64_t>(all.size());
  give_name(p, raw, plain);
  return p;
}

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

// A server's word for what is played: the standard's for it, and its own where that says more.
void set_mode(Match& m, std::string_view word) {
  static constexpr std::pair<std::string_view, std::string_view> kSaid[] = {
      {"1on1", "duel"}, {"2on2", "team"}, {"3on3", "team"}, {"4on4", "team"}, {"tdm", "team"}};
  m.mode = text(word);
  for (const auto& [theirs, ours] : kSaid)
    if (word == theirs) {
      m.mode = ours;
      m.mode_name = word;
    }
}

struct Gather {
  Demo& d;
  Match match;
  size_t taken = 0;  // the match's rows a report has filled: two may bear one name
  PlainName plain = nullptr;

  MatchPlayer& player(std::string_view name) {
    std::vector<MatchPlayer>& rows = match.players ? *match.players : match.players.emplace();
    std::vector<Player>& all = d.players ? *d.players : d.players.emplace();
    for (size_t i = taken; i < rows.size(); i++)
      if (const Player* p = d.player(rows[i].player); p && is_named(*p, name, plain))
        return rows[i];
    int64_t id = 0;
    for (const Player& p : all) {
      const bool here = std::any_of(rows.begin(), rows.end(),
                                    [&p](const MatchPlayer& r) { return r.player == p.id; });
      if (!here && is_named(p, name, plain)) id = p.id;
    }
    if (id == 0) id = add_player(d, name, plain).id;
    MatchPlayer row;
    row.player = id;
    return rows.emplace_back(std::move(row));
  }
  Team& team(std::string_view name) {
    if (!match.teams) match.teams.emplace();
    for (Team& t : *match.teams)
      if (is_named(t, name, plain)) return t;
    Team t;
    give_name(t, name, plain);
    return match.teams->emplace_back(std::move(t));
  }

  void header(const StreamHeader& h) {
    d.recording.emplace().type = "ged";
    if (!h.game.empty()) d.game = h.game;
    for (const auto& [k, v] : h.meta) {
      if (k == "map") {
        match.map = v;
      } else if (k == "mode") {
        set_mode(match, v);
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
    std::vector<MatchPlayer>& rows = match.players ? *match.players : match.players.emplace();
    std::vector<Player>& all = d.players ? *d.players : d.players.emplace();
    if (match.map.empty()) match.map = r.map;
    if (!match.mode) set_mode(match, r.mode);
    match.duration_ms = r.duration_ms;
    if (r.start_s > 0) match.start = date_text(r.start_s);
    match.end = r.ended == net::MatchEnd::limit     ? "limit"
                : r.ended == net::MatchEnd::forfeit ? "forfeit"
                                                    : "aborted";
    for (const net::ReportTeam& t : r.teams) team(t.name).score = t.score;
    for (const net::ReportPlayer& p : r.players) {
      // Each of the report's rows is one player: the next in its order, moved up to stand there.
      MatchPlayer& found = player(p.name);
      MatchPlayer& row = rows[taken++];
      std::swap(found, row);
      if (!p.team.empty()) row.team = plain_name(p.team, plain);
      row.score = p.score;
      row.deaths = p.deaths;
      row.played_ms = p.seconds * 1000;
      if (p.ping_avg > 0) row.ping_ms = p.ping_avg;
      for (Player& who : all)
        if (who.id == row.player) who.bot = p.bot;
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
    if (r.ended == net::MatchEnd::limit) winner();
  }

  // Who had the most, where the most wins; level scores are a draw.
  void winner() {
    static constexpr std::string_view kOther[] = {"race", "objective", "coop", "single"};
    if (match.mode &&
        std::find(std::begin(kOther), std::end(kOther), *match.mode) != std::end(kOther))
      return;
    const auto best = [](const auto& rows) {
      size_t at = 0;
      bool level = false;
      for (size_t i = 1; i < rows.size(); i++) {
        if (rows[i].score == rows[at].score) level = true;
        if (rows[i].score > rows[at].score) at = i, level = false;
      }
      return level ? rows.size() : at;
    };
    const auto known_scores = [](const auto& rows) {
      return rows.size() > 1 && std::all_of(rows.begin(), rows.end(),
                                            [](const auto& x) { return x.score.has_value(); });
    };
    Winner w;
    if (const std::vector<Team>& teams = known(match.teams); !teams.empty()) {
      if (!known_scores(teams)) return;
      if (const size_t at = best(teams); at < teams.size()) w.team = teams[at].name;
    } else {
      const std::vector<MatchPlayer>& rows = known(match.players);
      if (!known_scores(rows)) return;
      if (const size_t at = best(rows); at < rows.size()) w.player = rows[at].player;
    }
    match.winner = std::move(w);
    set_source(match.sources, "winner", kCalculated);
  }

  void trailer(const Trailer& t) {
    bool reported = false;
    for (const auto& [k, v] : t.meta) {
      if (k == "duration_ms") {
        d.duration_ms = whole(v);
      } else if (k == "score" && !reported) {
        const auto [name, score] = at_tab(v);
        player(name).score = whole(score);
      } else if (k == "team_score" && !reported) {
        const auto [name, score] = at_tab(v);
        team(name).score = whole(score);
      } else if (k == "report") {
        net::MatchReport r;
        std::string why;
        if (!net::report_from_text(v, r, why)) continue;  // a damaged one is passed over
        report(r);
        reported = true;  // the plain words after it say the same, by name alone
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

void add_header(Demo& demo, const StreamHeader& header) {
  Demo plain;
  Gather words{plain, {}};
  words.header(header);
  if (!demo.game) demo.game = plain.game;
  if (!demo.recording) demo.recording = plain.recording;
  if (!demo.server) demo.server = plain.server;
  if (!demo.start) demo.start = plain.start;
  if (!demo.title) demo.title = plain.title;
  if (!demo.tags) demo.tags = plain.tags;
  // The match that was on, where none is told of: its map, its mode and who played it.
  if (demo.matches) return;
  if (demo.players)
    words.match.players.reset();  // these are known better than by the header's names
  else
    demo.players = std::move(plain.players);
  if (!words.match.map.empty() || words.match.players || words.match.teams)
    demo.matches.emplace().push_back(std::move(words.match));
}

namespace {

// A recording that broke off, or is still being written: what it last said of itself on the way,
// after each match (a `meta` track named as the final meta's word).
bool told_so_far(StreamReader r, Demo& own) {
  const int64_t reach = reach_ms(r);
  const auto& tracks = r.header.tracks;
  const auto t = std::find_if(tracks.begin(), tracks.end(), [](const TrackInfo& i) {
    return i.kind == TrackKind::meta && i.name == kMetadataWord;
  });
  if (t == tracks.end()) return false;
  const uint32_t id = t->id;
  std::string why;
  Block b;
  bool any = false;
  while (next_block(r, b, why))
    for (const Chunk& c : b.chunks)
      if (Demo d; c.track == id && unpack_own(c.bytes, d, why)) {
        own = std::move(d);
        any = true;
      }
  if (!any) return false;
  own.recording.emplace().type = "ged";
  own.recording->complete = false;
  own.duration_ms = std::max(own.duration_ms.value_or(0), reach);
  return true;
}

}  // namespace

bool demo_of_stream(std::span<const uint8_t> file, Demo& out, std::string& error) {
  StreamReader r;
  if (!read_stream_header(file, r, error)) return false;
  const std::optional<Trailer> end = read_trailer(file);
  Demo own;
  if (end ? take_own(end->meta, own) : told_so_far(r, own)) {
    own.filename = std::move(out.filename);
    // Who wrote it into the file is not who reads it now.
    own.generator.reset();
    own.generated.reset();
    out = std::move(own);
    add_header(out, r.header);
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

Match& add_match(Demo& demo, const net::MatchReport& report, PlainName plain) {
  Gather g{demo, {}};
  g.plain = plain;
  g.report(report);
  std::vector<Match>& all = demo.matches ? *demo.matches : demo.matches.emplace();
  return all.emplace_back(std::move(g.match));
}

const DemoReader& stream_reader() {
  static const DemoReader reader{kEndings, stream_mine, read_stream};
  return reader;
}

}  // namespace ge::replay::metadata
