// Recordings read into the demo metadata standard (client/demos/demo_metadata.hpp and QuakeWorld's
// own words): a whole match with its warmup left out, who left and came back, scores against the
// scoreboard, deaths and weapons from the lines, KTX's hidden statistics and its printed tables;
// a recording that begins inside a match; nothing private written; and all of it to the schema.
//
// ge:summary Tests QuakeWorld recordings read into demo metadata, held to the schema
// ge:keywords test demo-metadata quakeworld mvd qwd ktx statistics tables warmup rename schema
// ge:skill testing shooter replay
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "core/json_tree.hpp"
#include "json_schema.hpp"
#include "replay/metadata.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/games/q1/client/qw_metadata.hpp"

namespace cl = shooters_edge::client;
namespace md = ge::replay::metadata;

namespace {

std::string text_of(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), {}};
}

ge::core::JsonNode parsed(const std::string& text) {
  ge::core::JsonNode n;
  std::string error;
  if (!ge::core::parse_json(text, n, error)) ge::test::fail("json", 0, error);
  return n;
}

// What our reader wrote holds to the schema, with no member the schema lacks.
void held_to_schema(md::Demo d) {
  d.filename = "demos/x.mvd";  // the caller's to fill
  static const ge::core::JsonNode schema =
      parsed(text_of(ge::test::root_path("docs/demo-metadata/demo-metadata.schema.json")));
  ge::test::SchemaCheck check(schema, true);
  check.run(parsed(md::write_metadata(d)));
  for (const std::string& f : check.faults) ge::test::fail("written", 0, f);
}

md::Demo read(const cl::MatchScript& s, std::string_view name) {
  md::Demo d;
  std::string error;
  CHECK(cl::kQwMetadataReader.read(cl::write_multiview_match(s), name, d, error));
  CHECK(error.empty());
  held_to_schema(d);
  return d;
}

// One second a frame; the frags follow the kills the lines tell.
struct Staged {
  cl::MatchScript s;
  explicit Staged(int frames) {
    s.map = "dm6";
    s.frame_s = 0.2f;
    s.frames = frames;
  }
  cl::MatchPlayer& player(const std::string& name, const std::string& team) {
    cl::MatchPlayer p;
    p.name = name;
    p.team = team;
    p.origins = {{0, 0, 24}};
    p.frags.assign(static_cast<size_t>(s.frames), 0);
    p.health.assign(static_cast<size_t>(s.frames), 100);
    s.players.push_back(p);
    return s.players.back();
  }
  void print(int frame, std::string_view line) {
    s.messages.emplace_back(frame, cl::match_print(2, line));
  }
  void set(int frame, std::string_view key, std::string_view value) {
    s.messages.emplace_back(frame, cl::match_setting(key, value));
  }
  void score(size_t slot, int frame, int add) {
    for (size_t f = static_cast<size_t>(frame); f < s.players[slot].frags.size(); f++)
      s.players[slot].frags[f] += add;
  }
  void kill(size_t killer, size_t victim, int frame, std::string_view line) {
    print(frame, line);
    score(killer, frame, 1);
    s.players[victim].health[static_cast<size_t>(frame)] = 0;
  }
};

// A duel of a minute with a warmup before it: alpha 3, bravo 1 less his own rocket.
Staged duel() {
  Staged g(500);
  g.player("alpha", "red");
  g.player("bravo", "blue");
  g.s.serverinfo = {{"hostname", "Our server (red vs. blue)"},
                    {"admin", "someone <a@b.example>"},
                    {"rcon_password", "secret"},
                    {"maxfps", "77"},
                    {"timelimit", "1"},
                    {"mode", "duel"},
                    {"ktxver", "1.45"},
                    {"status", "Standby"}};
  g.print(20, "bravo rides alpha's rocket\n");  // the warmup's
  g.set(50, "status", "Countdown");
  g.print(100, "The match has begun!\n");
  g.set(100, "status", "1 min left");
  g.print(101, "matchdate: 2026-12-30 18:00:00 CET\n");
  g.kill(0, 1, 150, "bravo rides alpha's rocket\n");
  g.kill(0, 1, 200, "bravo accepts alpha's shaft\n");
  g.kill(1, 0, 250, "alpha rides bravo's rocket\n");
  g.print(300, "bravo becomes bored with life\n");
  g.score(1, 300, -1);
  g.s.players[1].health[300] = 0;
  g.kill(0, 1, 350, "bravo rides alpha's rocket\n");
  g.print(400, "The match is over\n");
  g.set(401, "status", "Standby");
  return g;
}

// The one match it holds, or an empty one where there is none.
const md::Match& first(const md::Demo& d) {
  static const md::Match none;
  return md::known(d.matches).empty() ? none : md::known(d.matches).front();
}

const md::MatchPlayer& of(const md::Demo& d, const md::Match& m, std::string_view name) {
  for (const md::MatchPlayer& p : md::known(m.players))
    for (const md::Player& who : md::known(d.players))
      if (who.id == p.player && who.name == name) return p;
  static const md::MatchPlayer none;
  ge::test::fail("nobody called", 0, std::string(name));
  return none;
}

const md::Weapon& gun(const md::MatchPlayer& p, std::string_view name) {
  static const md::Weapon none;
  if (p.stats)
    for (const auto& [key, w] : p.stats->weapons)
      if (key == name) return w;
  ge::test::fail("no figures for", 0, std::string(name));
  return none;
}

}  // namespace

TEST(a_whole_match_is_read_and_its_warmup_is_not) {
  const md::Demo d = read(duel().s, "x.mvd");
  CHECK(d.game == "quakeworld" && d.recording && d.recording->type == "mvd" &&
        d.recording->view == "multiview");
  CHECK(d.players && d.players->size() == 2);
  CHECK(d.matches && d.matches->size() == 1);
  const md::Match& m = first(d);
  CHECK(m.map == "dm6" && m.mode == "duel" && m.end == "limit");
  CHECK(m.start_ms && *m.start_ms >= 19800 && *m.start_ms <= 20200);
  const int64_t lasted = m.end_ms.value_or(0) - m.start_ms.value_or(0);
  CHECK(lasted >= 59800 && lasted <= 60200);
  const md::MatchPlayer &a = of(d, m, "alpha"), &b = of(d, m, "bravo");
  CHECK(a.score == 3 && a.deaths == 1 && b.score == 0 && b.deaths == 4);
  CHECK(a.stats && a.stats->kills == 3 && b.stats && b.stats->suicides == 1);
  CHECK(gun(a, "rl").kills == 2 && gun(a, "lg").kills == 1 && gun(b, "rl").kills == 1);
  // The clock was told a fifth of a second into the match, twenty seconds into the recording.
  CHECK(d.start && d.start->starts_with("2026-12-30T17:59:") && d.start->ends_with("+01:00"));
}

TEST(nothing_private_is_written) {
  const std::string text = md::write_metadata(read(duel().s, "x.mvd"));
  for (const char* secret : {"someone", "b.example", "secret", "rcon", "admin"})
    CHECK(text.find(secret) == std::string::npos);
  CHECK(text.find("\"maxfps\"") != std::string::npos);
  CHECK(text.find("Our server") != std::string::npos && text.find("vs. blue") == std::string::npos);
}

TEST(hidden_statistics_stand_before_what_is_counted) {
  Staged g = duel();
  g.s.statistics = {{402, R"({"version":3,"date":"2026-12-30 18:01:00 +0100","mode":"duel","tl":1,
    "duration":60,"ip":"192.0.2.7","players":[{"name":"alpha","team":"red","ping":12,
    "stats":{"frags":3,"deaths":1,"tk":0,"kills":3,"suicides":0},"dmg":{"given":412,"taken":90},
    "weapons":{"lg":{"acc":{"attacks":200,"hits":70},"kills":{"total":1,"enemy":1},"deaths":0},
    "rl":{"acc":{"attacks":9,"hits":2,"virtual":4},"kills":{"total":2,"enemy":0},"deaths":1}},
    "items":{"ra":{"took":3,"time":21}}}]})"}};
  const md::Demo d = read(g.s, "x.mvd");
  const md::Match& m = first(d);
  const md::MatchPlayer& a = of(d, m, "alpha");
  CHECK(a.stats && a.stats->damage_given == 412 && a.ping_ms == 12);
  CHECK(gun(a, "lg").accuracy_pct == 35.0 && gun(a, "rl").blast_hits == 4);
  CHECK(a.stats && !a.stats->items.empty() && a.stats->items[0].first == "armor_red" &&
        a.stats->items[0].second.held_ms == 21000);
  // Whom the statistics leave out keeps what was counted.
  CHECK(of(d, m, "bravo").deaths == 4);
  CHECK(md::write_metadata(d).find("192.0.2.7") == std::string::npos);
}

TEST(a_printed_table_tells_what_the_file_does_not_hide) {
  Staged g = duel();
  g.print(402, "alpha: 3 (2) 0\n");
  g.print(402, "Wp: lg35.0% (70/200) rl 2\n");
  g.print(402, "Damage: Tkn:90 Gvn:412 Tm:0\n");
  const md::Demo d = read(g.s, "x.mvd");
  const md::MatchPlayer& a = of(d, first(d), "alpha");
  CHECK(a.score == 3 && a.deaths == 1);
  CHECK(a.stats && a.stats->damage_given == 412 && a.stats->damage_taken == 90);
  CHECK(gun(a, "lg").accuracy_pct == 35.0 && gun(a, "lg").shots == 200);
}

TEST(a_line_nobody_heard_leaves_the_figures_unknown) {
  Staged g = duel();
  g.score(0, 370, 1);  // a frag with no line
  const md::Demo d = read(g.s, "x.mvd");
  const md::MatchPlayer& a = of(d, first(d), "alpha");
  CHECK(a.score == 4 && (!a.stats || !a.stats->kills));
  CHECK(!a.stats || a.stats->weapons.empty());
}

TEST(who_comes_goes_and_changes_name_is_told) {
  Staged g = duel();
  g.s.messages.emplace_back(120, cl::match_player(0, 1, "\\name\\al\\team\\red"));
  g.s.messages.emplace_back(30, cl::match_player(5, 9, "\\name\\looker\\*spectator\\1"));
  g.s.messages.emplace_back(60, cl::match_player(5, 9, ""));
  // Lines name him as he is called now.
  for (auto& [frame, bytes] : g.s.messages) {
    std::string t(bytes.begin(), bytes.end());
    if (frame <= 120) continue;
    if (const size_t at = t.find("alpha"); at != std::string::npos) {
      t.replace(at, 5, "al");
      bytes.assign(t.begin(), t.end());
    }
  }
  const md::Demo d = read(g.s, "x.mvd");
  CHECK(d.players && d.players->size() == 3);
  bool renamed = false, looked = false;
  for (const md::Player& p : *d.players) {
    if (p.name == "al") renamed = md::known(p.names) == std::vector<std::string>{"alpha"};
    if (p.name == "looker") {
      const std::vector<md::Stretch>& there = md::known(p.present);
      CHECK(there.size() == 1);
      looked = there.at(0).as == "spectator" && there[0].from_ms / 1000 == 6 &&
               there[0].to_ms / 1000 == 12;
    }
  }
  CHECK(renamed);
  CHECK(looked);
  CHECK(of(d, first(d), "al").score == 3);
  CHECK(md::known(first(d).players).size() == 2);  // a spectator plays no match
}

TEST(one_who_watches_has_the_last_ping_told_for_him_and_no_one_elses) {
  const auto ping = [](uint8_t slot, uint8_t ms) {
    return std::vector<uint8_t>{36, slot, ms, 0};  // updateping
  };
  Staged g = duel();
  g.s.messages.emplace_back(10, cl::match_player(5, 9, "\\name\\looker\\*spectator\\1"));
  g.s.messages.emplace_back(12, ping(5, 100));
  g.s.messages.emplace_back(20, ping(5, 110));
  g.s.messages.emplace_back(40, cl::match_player(5, 9, ""));
  g.s.messages.emplace_back(50, cl::match_player(5, 11, "\\name\\later\\*spectator\\1"));
  g.s.messages.emplace_back(60, ping(0, 25));
  const md::Demo d = read(g.s, "x.mvd");
  const std::vector<md::Player>& players = md::known(d.players);
  CHECK(players.size() == 4);
  int seen = 0;
  for (const md::Player& p : players) {
    const std::vector<md::Stretch>& there = md::known(p.present);
    if (p.name == "looker") seen += there.at(0).ping_ms == 110;
    if (p.name == "later") seen += !there.at(0).ping_ms;  // the slot's old one is not his
    if (p.name == "alpha") seen += !there.at(0).ping_ms;  // a player's is in the match
  }
  CHECK(seen == 3);
  CHECK(of(d, first(d), "alpha").ping_ms == 25);
}

TEST(a_recording_begun_inside_a_match_says_so) {
  Staged g(200);
  g.player("alpha", "red");
  g.player("bravo", "blue");
  g.s.serverinfo = {{"timelimit", "10"}, {"status", "4 min left"}};
  g.score(0, 0, 7);
  g.kill(0, 1, 100, "bravo rides alpha's rocket\n");
  const md::Demo d = read(g.s, "duel_alpha_vs_bravo[dm6]20040312-2101.mvd");
  CHECK(d.matches && d.matches->size() == 1);
  const md::Match& m = first(d);
  CHECK(m.cut_start == true && m.start_ms == 0 && m.cut_end == true && !m.end);
  CHECK(of(d, m, "alpha").score == 8 && !of(d, m, "bravo").deaths);
  CHECK(d.start && d.start->starts_with("2004-03-12"));
}

TEST(a_file_that_breaks_off_keeps_what_was_read) {
  std::vector<uint8_t> bytes = cl::write_multiview_match(duel().s);
  bytes.resize(bytes.size() * 9 / 10);
  md::Demo d;
  std::string error;
  cl::kQwMetadataReader.read(bytes, "x.mvd", d, error);
  CHECK(d.players && d.players->size() == 2 && d.matches && d.matches->size() == 1);
  held_to_schema(d);
  md::Demo packed;
  CHECK(!cl::kQwMetadataReader.read(bytes, "a.qwz", packed, error));
  CHECK(error.find("Qizmo") != std::string::npos);
}
