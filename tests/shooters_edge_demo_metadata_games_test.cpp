// Quake's, Quake II's and Quake III Arena's recordings read into the demo metadata standard, and
// each game's `.ged`: a level of the campaign with its monsters and secrets, a deathmatch with its
// deaths told, a scoreboard read off a layout, deaths told as events; all of it to the schema.
//
// ge:summary Tests Quake, Quake II and Quake III recordings and .ged read into demo metadata
// ge:keywords test demo-metadata quake quake2 quake3 dem dm2 dm_68 ged campaign scoreboard schema
// ge:skill testing shooter replay
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "check.hpp"
#include "core/json_tree.hpp"
#include "json_schema.hpp"
#include "replay/metadata.hpp"
#include "replay/metadata_own.hpp"
#include "replay/series.hpp"
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"
#include "shooters_edge/client/demos/demo_trim.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/games/q1/client/q1_metadata.hpp"
#include "shooters_edge/games/q2/client/q2_demo.hpp"
#include "shooters_edge/games/q2/client/q2_metadata.hpp"
#include "shooters_edge/games/q3/client/q3_demo_script.hpp"
#include "shooters_edge/games/q3/client/q3_metadata.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace md = ge::replay::metadata;

namespace {

using Bytes = std::vector<uint8_t>;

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

md::Demo read(const Bytes& file, std::string_view name) {
  md::Demo d;
  std::string error;
  CHECK(cl::read_demo_metadata(file, name, d, error));
  CHECK(error.empty());
  md::Demo named = d;
  named.filename = "demos/" + std::string(name);  // the caller's to fill
  static const ge::core::JsonNode schema =
      parsed(text_of(ge::test::root_path("docs/demo-metadata/demo-metadata.schema.json")));
  ge::test::SchemaCheck check(schema, true);
  check.run(parsed(md::write_metadata(named)));
  for (const std::string& f : check.faults) ge::test::fail("written", 0, f);
  return d;
}

const md::MatchPlayer& of(const md::Demo& d, const md::Match& m, std::string_view name) {
  for (const md::MatchPlayer& p : md::known(m.players))
    for (const md::Player& who : md::known(d.players))
      if (who.id == p.player && who.name == name) return p;
  static const md::MatchPlayer none;
  ge::test::fail("nobody called", 0, std::string(name));
  return none;
}

const md::Match& only(const md::Demo& d) {
  static const md::Match none;
  if (d.matches && d.matches->size() == 1) return d.matches->at(0);
  ge::test::fail("matches", 0, std::to_string(md::known(d.matches).size()));
  return none;
}

// One message's bytes.
struct Msg {
  Bytes b;
  Msg& u8(int v) { return b.push_back(static_cast<uint8_t>(v)), *this; }
  Msg& i16(int v) { return u8(v & 255).u8(v >> 8 & 255); }
  Msg& i32(int v) { return i16(v & 0xFFFF).i16(v >> 16 & 0xFFFF); }
  Msg& str(std::string_view t) {
    for (const char c : t) u8(c);
    return u8(0);
  }
};

// `msg` as a block of its own after the first `after` blocks; a block's head is its length and
// `head` bytes more, which the new one takes from the block before it.
void put_after(Bytes& file, size_t start, size_t head, int after, const Bytes& msg) {
  size_t at = start, last = start;
  for (int i = 0; i < after; i++) {
    int32_t n = 0;
    std::memcpy(&n, &file[at], 4);
    last = at;
    at += 4 + head + static_cast<size_t>(n);
  }
  Msg block;
  block.i32(static_cast<int>(msg.size()));
  block.b.insert(block.b.end(), file.begin() + static_cast<std::ptrdiff_t>(last + 4),
                 file.begin() + static_cast<std::ptrdiff_t>(last + 4 + head));
  block.b.insert(block.b.end(), msg.begin(), msg.end());
  file.insert(file.begin() + static_cast<std::ptrdiff_t>(at), block.b.begin(), block.b.end());
}

// --- Quake ---------------------------------------------------------------------------------------

constexpr size_t kTrack = 3, kView = 12;  // the music line; the view's three angles

// Twenty seconds of a level; the signon says how many may play, and whether it is a deathmatch.
Bytes quake(int seats, bool deathmatch) {
  cl::DemoScript s;
  s.map = "e1m1";
  s.frame_s = 0.1f;
  s.origins.assign(200, {0, 0, 24});
  Bytes file = cl::write_single_demo(s);
  const size_t sign = kTrack + 4 + kView;
  file[sign + 10] = static_cast<uint8_t>(seats);
  file[sign + 11] = deathmatch ? 1 : 0;
  return file;
}

void name(Msg& m, int slot, std::string_view who) { m.u8(13).u8(slot).str(who); }
void frags(Msg& m, int slot, int n) { m.u8(14).u8(slot).i16(n); }
void stat(Msg& m, int which, int n) { m.u8(3).u8(which).i32(n); }

// --- Quake II ------------------------------------------------------------------------------------

Bytes quake2() {
  Bytes file = cl::q2_fixture(20, 7, 3, 4, false, true);
  const auto put = [&](int after, const Msg& m) { put_after(file, 0, 0, after, m.b); };
  put(150, Msg().u8(10).u8(1).str("Player2 was railed by Player1\n"));
  put(180, Msg().u8(4).str("xv 0 yv 32 client 0 32 0 1 40 1 xv 0 yv 64 client 0 64 1 0 50 1 "
                           "xv 160 yv 32 client 160 32 2 0 60 1 "));
  return file;
}

// --- Quake III Arena -----------------------------------------------------------------------------

cl::Q3DemoScript quake3() {
  cl::Q3DemoScript s;
  s.snapshots = 240;  // the recorder's own score is 1 at the 80th and 2 at the 160th
  s.seats = true;
  s.level_start = 9500;
  s.deaths = {{80, 1, 0, gc::kQ3MeansRailgun},
              {120, 0, 1, gc::kQ3MeansRocket},
              {160, 1, 0, gc::kQ3MeansRailgun}};
  s.commands = {{161, "cs 6 \"2\""},
                {161, "cs 7 \"1\""},
                {200, "scores 2 2 1 0 2 31 0 0 0 0 0 0 0 0 0 0 0 1 1 47 0 0 0 0 0 0 0 0 0 0 0"}};
  return s;
}

}  // namespace

TEST(a_level_of_quakes_campaign_tells_its_monsters_and_secrets) {
  Bytes file = quake(1, false);
  Msg begin, end;
  name(begin, 0, "Ranger");
  stat(begin, 12, 30), stat(begin, 11, 6), stat(begin, 14, 0), stat(begin, 13, 0);
  put_after(file, kTrack, kView, 2, begin.b);
  stat(end, 14, 28), stat(end, 13, 4);
  end.u8(30);  // the level's closing screen
  put_after(file, kTrack, kView, 190, end.b);
  const md::Demo d = read(file, "run.dem");
  CHECK(d.game == "quake" && d.recording && d.recording->type == "dem" &&
        d.recording->view == "player");
  const md::Match& m = only(d);
  CHECK(m.map == "e1m1" && m.mode == "single" && m.end == "completed");
  CHECK(m.level && m.level->monsters == 28 && m.level->monsters_total == 30 &&
        m.level->secrets == 4 && m.level->secrets_total == 6);
  CHECK(!of(d, m, "Ranger").score);  // a campaign keeps no score
}

TEST(a_quake_deathmatch_is_counted_from_its_lines) {
  Bytes file = quake(4, true);
  Msg begin, kill;
  name(begin, 0, "alpha"), name(begin, 1, "bravo");
  frags(begin, 0, 0), frags(begin, 1, 0);
  put_after(file, kTrack, kView, 2, begin.b);
  kill.u8(8).str("bravo rides alpha's rocket\n");
  frags(kill, 0, 1);
  put_after(file, kTrack, kView, 100, kill.b);
  const md::Demo d = read(file, "dm.dem");
  const md::Match& m = only(d);
  CHECK(m.mode != "single" && !m.level);
  CHECK(of(d, m, "alpha").score == 1 && of(d, m, "bravo").score == 0);
  const md::MatchPlayer& a = of(d, m, "alpha");
  CHECK(a.stats && a.stats->kills == 1);
}

TEST(two_colours_that_scored_are_two_teams) {
  Bytes file = quake(8, true);
  Msg begin;
  const int bottoms[] = {4, 4, 12, 12, 0};  // the last one watches
  for (int k = 0; k < 5; k++) {
    name(begin, k, std::string("player") + char('a' + k));
    begin.u8(17).u8(k).u8(bottoms[k]);
    frags(begin, k, k == 4 ? 0 : k + 1);
  }
  put_after(file, kTrack, kView, 2, begin.b);
  const md::Demo d = read(file, "final.dem");
  const md::Match& m = only(d);
  CHECK(m.mode == "team" && m.teams && m.teams->size() == 2);
  if (m.teams) CHECK(m.teams->front().name == "yellow" && m.teams->front().score == 7);
  CHECK(!of(d, m, "playere").team);
}

TEST(a_level_run_in_seconds_is_still_one) {
  Bytes file = quake(1, false);
  Msg begin, end;
  name(begin, 0, "Ranger");
  put_after(file, kTrack, kView, 2, begin.b);
  end.u8(30);
  put_after(file, kTrack, kView, 60, end.b);
  const md::Demo d = read(file, "fast.dem");
  CHECK(only(d).end == "completed");
}

TEST(quake2s_scores_are_its_scoreboards) {
  const Bytes file = quake2();
  const md::Demo d = read(file, "yard.dm2");
  CHECK(d.game == "quake2" && d.recording && d.recording->type == "dm2");
  CHECK(d.players && d.players->size() == 3);
  const md::Match& m = only(d);
  CHECK(m.map == "yard");
  // The recorder's own number is his status bar's; the fixture's keeps none.
  CHECK(of(d, m, "Player2").score == 0 && of(d, m, "Player2").ping_ms == 50);
  CHECK(of(d, m, "Player3").ping_ms == 60);
}

TEST(quake3s_deaths_are_its_events_and_its_scores_the_list) {
  const Bytes file = cl::write_q3_demo(quake3());
  const md::Demo d = read(file, "four.dm_68");
  const md::HowRecorded how = d.recording.value_or(md::HowRecorded{});
  CHECK(d.game == "quake3" && how.type == "dm_68");
  const std::variant<int64_t, std::string> protocol = int64_t{68};
  CHECK(how.protocol == protocol);
  const md::Match& m = only(d);
  CHECK(m.map == "q3dm17" && m.mode == "team" && m.cut_start != true);
  const md::MatchPlayer &a = of(d, m, "Runner"), &b = of(d, m, "Walker");
  CHECK(a.score == 2 && b.score == 1 && b.ping_ms == 47);
  CHECK(a.deaths == 1 && b.deaths == 2);
  CHECK(a.stats && a.stats->kills == 2 && a.stats->weapons.size() == 2 &&
        a.stats->weapons[0].first == "rg" && a.stats->weapons[0].second.kills == 2);
  CHECK(m.teams && m.teams->size() == 2);
  CHECK(md::write_metadata(d).find("a scripted server") != std::string::npos);

  // Recorded from the middle of a match: what was counted is not all of it, so it is left out.
  cl::Q3DemoScript late = quake3();
  late.level_start = 0;
  const md::Demo half = read(cl::write_q3_demo(late), "late.dm_68");
  const md::Match& h = only(half);
  CHECK(h.cut_start == true && of(half, h, "Runner").score == 2);
  CHECK(!of(half, h, "Runner").deaths && !of(half, h, "Runner").stats);
}

TEST(each_games_ged_reads_as_the_recording_it_came_from) {
  Bytes q1 = quake(4, true);
  Msg begin;
  name(begin, 0, "alpha"), name(begin, 1, "bravo");
  frags(begin, 0, 3), frags(begin, 1, 1);
  put_after(q1, kTrack, kView, 2, begin.b);
  const struct {
    Bytes file;
    const char *name, *game;
  } all[] = {{q1, "a.dem", "quake"},
             {quake2(), "a.dm2", "quake2"},
             {cl::write_q3_demo(quake3()), "a.dm_68", "quake3"}};
  for (const auto& one : all) {
    Bytes ged;
    std::string error;
    cl::DemoPackOptions options;
    options.meta = {{"start", "1767092400"}, {"title", "the final"}};
    options.name = one.name;
    CHECK(cl::pack_demo(one.file, ged, error, options));
    if (!error.empty()) ge::test::fail(one.name, 0, error);
    const md::Demo from = read(one.file, one.name), to = read(ged, "a.ged");
    CHECK(to.game == one.game && to.recording && to.recording->type == "ged");
    const md::Match &a = only(from), &b = only(to);
    CHECK(a.map == b.map && a.mode == b.mode && a.end == b.end);
    CHECK(md::known(a.players).size() == md::known(b.players).size());
    for (const md::MatchPlayer& p : md::known(a.players)) {
      std::string who;
      for (const md::Player& x : md::known(from.players))
        if (x.id == p.player) who = x.name;
      CHECK(of(to, b, who).score == p.score && of(to, b, who).deaths == p.deaths);
    }
  }
}

TEST(a_ged_describes_itself_and_so_does_what_is_cut_from_it) {
  const Bytes files[] = {quake(4, true), quake2(), cl::write_q3_demo(quake3())};
  for (const Bytes& file : files) {
    Bytes ged, cut;
    std::string error, why;
    cl::DemoPackOptions options;
    options.meta = {{"start", "1767092400"}, {"title", "the final"}};
    CHECK(cl::pack_demo(file, ged, error, options));
    md::Demo own;
    CHECK_MSG(md::take_own(ge::replay::ged_meta(ged), own, why), why);
    CHECK(own.start == "2025-12-30T11:00:00Z" && own.title == "the final");
    CHECK(md::known(own.players).size() == md::known(read(ged, "a.ged").players).size());
    CHECK(md::known(own.matches).size() == 1 && own.duration_ms.value_or(0) > 0);

    const int64_t whole = own.duration_ms.value_or(0);
    ge::replay::TrimCut kept;
    CHECK_MSG(cl::trim_ged(ged, 0, whole / 2, cut, kept, error), error);
    md::Demo shorter;
    CHECK_MSG(md::take_own(ge::replay::ged_meta(cut), shorter, why), why);
    CHECK(shorter.duration_ms.value_or(0) < whole && shorter.title == "the final");
    CHECK(shorter.start && shorter.game == own.game);

    // One nobody keeps goes without.
    options.describe = false;
    Bytes plain;
    CHECK(cl::pack_demo(file, plain, error, options));
    CHECK(!md::take_own(ge::replay::ged_meta(plain), own));
  }
}

TEST(a_date_inside_the_recording_is_the_demos_start) {
  Bytes file = cl::write_q3_demo(quake3());
  gc::mark_game_state_start(file, 0, gc::recorded_start_line(1767092400));
  const md::Demo d = read(file, "four.dm_68");
  CHECK(d.start == "2025-12-30T11:00:00Z");
  CHECK(only(d).map == "q3dm17");
}

TEST(a_recording_nobody_can_read_says_why) {
  md::Demo d;
  std::string error;
  CHECK(!cl::read_demo_metadata(Bytes(64, 7), "x.dm_68", d, error));
  CHECK(!error.empty() && error.find('`') == std::string::npos);
}
