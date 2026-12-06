// Tests: the match's phases seen by the server core (ServerGame::phase) and every match recorded by
// itself (engine/server/autorecord.hpp). The core's sample game, given a script of phases (warmup,
// countdown, match, intermission, twice), keeps each change at its frame, says the phase in its
// status record, and records two matches, each from the frame after it began to its last, played
// back to every player's view as the live game gave it; a game with no phases records from its
// first frame to the server's stop. A match's file is named by its map and its start. A clan
// fight's matches (the same line-up, one after another) join one demo series; another line-up
// or a long break starts afresh. A match's recording is named by demo_name_multiview filled from
// its sides, its map and its mode at its start.
//
// ge:summary Tests: the match's phases in the server core and every match recorded by itself
// ge:keywords test phase-events autorecord match_record_stem demo-name sv_autorecord
// ge:keywords match-record playback status-phase
// ge:skill replay net testing
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "console/cvar.hpp"
#include "console/words.hpp"
#include "net/report.hpp"
#include "net/status.hpp"
#include "replay/demo_name.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "server/autorecord.hpp"
#include "server/playback.hpp"
#include "server/sample.hpp"
#include "server/server.hpp"

namespace sv = ge::server;
namespace gn = ge::net;

namespace {

using Views = std::vector<std::vector<uint8_t>>;

// The script: by the frame the core is about to run, in seconds of 60 frames.
int64_t g_frame = 0;
sv::LobbyPhase scripted(const void*) {
  const int64_t sec = g_frame / 60;
  if (sec < 2) return sv::LobbyPhase::warmup;
  if (sec < 3) return sv::LobbyPhase::countdown;
  if (sec < 8) return sv::LobbyPhase::match;
  if (sec < 9) return sv::LobbyPhase::intermission;
  if (sec < 10) return sv::LobbyPhase::warmup;
  if (sec < 11) return sv::LobbyPhase::countdown;
  if (sec < 15) return sv::LobbyPhase::match;
  return sv::LobbyPhase::intermission;
}

sv::ServerGame phased_game() {
  sv::ServerGame g = sv::sample_game();
  g.phase = scripted;
  return g;
}

Views views(const sv::Server& s) {
  Views row(16);
  for (int p = 0; p < 16; p++) s.game->player_view(s.state, p, row[static_cast<size_t>(p)]);
  return row;
}

sv::ServerConfig ring() {
  sv::ServerConfig c;
  c.map = "ring";
  c.bots = 8;
  c.maxclients = 16;
  c.seed = 5;
  c.offline = true;
  return c;
}

}  // namespace

TEST(each_match_is_recorded_by_itself_from_its_start_to_its_end) {
  static const sv::ServerGame game = phased_game();
  g_frame = 0;
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, game, ring(), nullptr, nullptr, error), error);
  CHECK(s.phase == sv::LobbyPhase::warmup);
  CHECK(sv::server_public_status(s).phase == gn::StatusPhase::lobby);
  sv::MatchRecorder m;
  m.keyframe_seconds = 2;
  std::vector<std::vector<uint8_t>> files;
  std::vector<std::vector<Views>> live;  // each match's views, from the frame it began
  int started = 0;
  for (int f = 0; f < 16 * 60; f++) {
    g_frame = f + 1;  // the phase the frame leaves
    sv::server_frame(s);
    switch (sv::match_record_frame(m, s, error)) {
      case sv::MatchRecord::started:
        started++;
        live.push_back({views(s)});
        CHECK(sv::server_public_status(s).phase == gn::StatusPhase::playing);
        break;
      case sv::MatchRecord::recording:
        live.back().push_back(views(s));
        break;
      case sv::MatchRecord::finished:
        files.push_back(m.rec.bytes);
        CHECK(sv::server_public_status(s).phase == gn::StatusPhase::intermission);
        break;
      case sv::MatchRecord::failed:
        CHECK_MSG(false, error);
        break;
      case sv::MatchRecord::none:
        if (s.phase == sv::LobbyPhase::countdown)
          CHECK(sv::server_public_status(s).phase == gn::StatusPhase::countdown);
        break;
    }
  }
  CHECK(!sv::match_record_stop(m, s));  // the second match ended at 15 s: nothing open
  // The changes, each kept at its frame.
  CHECK(s.phase_changed == 7);
  CHECK(s.phase_changes.size() == 7);
  CHECK(s.phase_changes[0].from == sv::LobbyPhase::warmup &&
        s.phase_changes[0].to == sv::LobbyPhase::countdown && s.phase_changes[0].frame == 120);
  CHECK(s.phase_changes[1].to == sv::LobbyPhase::match && s.phase_changes[1].frame == 180);
  CHECK(s.phase_changes[2].to == sv::LobbyPhase::intermission &&
        s.phase_changes[2].now_us == 8000000);
  CHECK(s.phase == sv::LobbyPhase::intermission && s.phase_since_us == 15000000);
  // Two matches, each its own file, played back as the live game gave it from its first frame.
  CHECK(started == 2 && m.matches == 2);
  CHECK(files.size() == 2);
  const int64_t lengths[] = {5 * 60 - 1, 4 * 60 - 1};  // from the frame after the turn
  for (size_t k = 0; k < files.size() && k < live.size(); k++) {
    sv::Playback pb;
    CHECK_MSG(sv::playback_open(pb, game, files[k], error), error);
    CHECK_MSG(static_cast<int64_t>(pb.frames.size()) == lengths[k] - 1,
              "match " + std::to_string(k) + ": " + std::to_string(pb.frames.size()) + " frames");
    int wrong = 0;
    const auto same = [&](int64_t at) {
      for (int p = 0; p < 16; p++) {
        std::vector<uint8_t> v;
        sv::playback_view(pb, p, v);
        wrong += v != live[k][static_cast<size_t>(at)][static_cast<size_t>(p)] ? 1 : 0;
      }
    };
    same(0);
    while (sv::playback_step(pb, error)) same(pb.at);
    CHECK_MSG(wrong == 0, std::to_string(wrong) + " views differ in match " + std::to_string(k));
  }
  sv::server_close(s);
}

TEST(a_game_with_no_phases_is_recorded_from_its_first_frame_to_the_stop) {
  sv::Server s;
  std::string error;
  CHECK_MSG(sv::server_open(s, sv::sample_game(), ring(), nullptr, nullptr, error), error);
  CHECK(s.phase == sv::LobbyPhase::match);
  sv::MatchRecorder m;
  int recording = 0;
  sv::server_frame(s);
  CHECK(sv::match_record_frame(m, s, error) == sv::MatchRecord::none);  // the turn, seen
  sv::server_frame(s);
  CHECK(sv::match_record_frame(m, s, error) == sv::MatchRecord::started);
  for (int f = 0; f < 120; f++) {
    sv::server_frame(s);
    recording += sv::match_record_frame(m, s, error) == sv::MatchRecord::recording ? 1 : 0;
  }
  CHECK(recording == 120 && s.phase_changed == 0);
  CHECK(sv::match_record_stop(m, s) && m.matches == 1 && !m.on);
  sv::Playback pb;
  CHECK_MSG(sv::playback_open(pb, sv::sample_game(), m.rec.bytes, error), error);
  CHECK(pb.frames.size() == 120);
  sv::server_close(s);
}

namespace {

// The sample game's status with two teams of two and a spectator on the side.
void clan_status(const void*, gn::Status& st) {
  st.mode = "";
  st.teams = {{"deathrow", 3, 0}, {"clan9", 5, 0}, {"empty", 0, 0}};
  const auto add = [&](const char* name, const char* team, uint8_t flags) {
    gn::StatusPlayer p;
    p.name = name;
    p.team = team;
    p.flags = flags;
    st.players.push_back(p);
  };
  add("ranger", "deathrow", 0);
  add("niko demus", "clan9", 0);
  add("bj", "deathrow", 0);
  add("sid", "clan9", 0);
  add("watcher", "", gn::kPlayerSpectator);
}

}  // namespace

TEST(a_matchs_recording_is_named_by_demo_name_multiview_at_its_start) {
  sv::Server s;
  std::string error;
  sv::ServerConfig c = ring();
  c.hostname = "Clan Arena";
  CHECK_MSG(sv::server_open(s, sv::sample_game(), c, nullptr, nullptr, error), error);
  // Eight walkers, no teams: a free-for-all, said once; the game's mode word after the map.
  std::string stem = sv::match_record_stem(s, 1794732612, 0);
  CHECK_MSG(stem == "2026-11-15_ffa_ring_walk_multiview", stem);
  s.config.demo_name_multiview = "{server}_{teams}_{date}";
  stem = sv::match_record_stem(s, 1794732612, 3600);
  CHECK_MSG(stem.rfind("Clan_Arena_walker1_vs_walker2_vs_", 0) == 0, stem);
  sv::server_close(s);

  static const sv::ServerGame clans = [] {
    sv::ServerGame g = sv::sample_game();
    g.fill_status = clan_status;
    return g;
  }();
  CHECK_MSG(sv::server_open(s, clans, ring(), nullptr, nullptr, error), error);
  const ge::replay::DemoNameFacts f = sv::match_name_facts(s, 1794732612, 0);
  CHECK(f.teams && f.sides.size() == 2 &&
        f.map == "ring");  // the empty team and the spectator left out
  CHECK(f.sides[0].players == std::vector<std::string>({"ranger", "bj"}));
  stem = sv::match_record_stem(s, 1794732612, 0);
  CHECK_MSG(stem == "2026-11-15_deathrow_vs_clan9_ring_2on2_multiview", stem);
  ge::replay::DemoNameFacts pov = f;
  pov.pov = "niko demus";
  stem = ge::replay::fill_demo_name(s.config.demo_name_pov, pov);
  CHECK_MSG(stem == "2026-11-15_clan9_vs_deathrow_ring_2on2_pov-niko_demus", stem);
  sv::server_close(s);
}

TEST(a_matchs_file_is_named_by_its_map_and_its_start) {
  CHECK(sv::match_record_name("dm4", 1794732612) == "dm4-20261115-085012.ged");
  CHECK(sv::match_record_name("q2dm1", 946684799) == "q2dm1-19991231-235959.ged");
  CHECK(sv::match_record_name("maps/odd map", 951825600) == "maps_odd_map-20000229-120000.ged");
  CHECK(sv::match_record_name("", 0) == "match-19700101-000000.ged");
}

namespace {

std::vector<uint8_t> tiny_ged(const std::string& map) {
  ge::replay::StreamHeader h;
  h.game = "sample";
  h.meta = {{"map", map}};
  h.tracks = {{1, ge::replay::TrackKind::state, ge::replay::TrackCodec::stored, "frames"}};
  std::vector<uint8_t> out;
  ge::replay::StreamWriter w;
  ge::replay::stream_begin(w, h, out);
  const std::vector<uint8_t> frame = {1, 2, 3};
  ge::replay::stream_add(w, 1, 0, frame);
  ge::replay::stream_end_block(w, true);
  ge::replay::stream_finish(w, {});
  return out;
}

std::string put(const std::filesystem::path& dir, const std::string& name,
                const std::vector<uint8_t>& b) {
  const std::filesystem::path f = dir / name;
  std::ofstream(f, std::ios::binary)
      .write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
  return f.string();
}

gn::MatchReport report(const std::vector<std::pair<std::string, std::string>>& players) {
  gn::MatchReport r;
  for (const auto& [name, team] : players) {
    gn::ReportPlayer p;
    p.name = name;
    p.team = team;
    r.players.push_back(p);
  }
  return r;
}

}  // namespace

TEST(a_line_up_reads_the_same_whatever_order_the_report_lists_it) {
  const gn::MatchReport a =
      report({{"dan", "red"}, {"ann", "blue"}, {"cid", "red"}, {"bob", "blue"}});
  const gn::MatchReport b =
      report({{"bob", "blue"}, {"cid", "red"}, {"ann", "blue"}, {"dan", "red"}});
  CHECK_MSG(sv::match_lineup(a) == "blue: ann, bob | red: cid, dan", sv::match_lineup(a));
  CHECK(sv::match_lineup(a) == sv::match_lineup(b));
  CHECK(sv::match_lineup_title(a) == "blue vs red");
  const gn::MatchReport duel = report({{"zed", ""}, {"amy", ""}});
  CHECK(sv::match_lineup(duel) == "amy, zed" && sv::match_lineup_title(duel) == "amy vs zed");
  CHECK(sv::match_lineup(
            report({{"ann", "blue"}, {"eve", "blue"}, {"cid", "red"}, {"dan", "red"}})) !=
        sv::match_lineup(a));
  CHECK(sv::match_lineup(gn::MatchReport{}).empty());
}

TEST(a_clan_fights_matches_join_one_series_and_another_line_up_starts_afresh) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_autorecord_series_test";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir);
  const std::string lineup = "blue: ann, bob | red: cid, dan";
  sv::SeriesKeeper k;
  std::string said, error;
  const int64_t minute = int64_t{60} * 1000000;
  const std::vector<uint8_t> g1 = tiny_ged("dm2"), g2 = tiny_ged("dm3"), g3 = tiny_ged("e1m2");
  const std::string f1 = put(dir, "dm2-20261128-200000.ged", g1);
  CHECK_MSG(sv::series_keep(k, f1, lineup, "blue vs red", 10 * minute, said, error), error);
  CHECK(said.empty() && fs::exists(f1));  // alone: kept loose
  const std::string f2 = put(dir, "dm3-20261128-202500.ged", g2);
  CHECK_MSG(sv::series_keep(k, f2, lineup, "blue vs red", 35 * minute, said, error), error);
  const fs::path series = dir / "dm2-20261128-200000.geds";
  CHECK(fs::exists(series) && !fs::exists(f1) && !fs::exists(f2));
  CHECK_MSG(said.find("2 matches") != std::string::npos, said);
  const std::string f3 = put(dir, "e1m2-20261128-205000.ged", g3);
  CHECK_MSG(sv::series_keep(k, f3, lineup, "blue vs red", 60 * minute, said, error), error);
  CHECK(!fs::exists(f3) && k.entries == 3);
  std::vector<uint8_t> bytes;
  {
    std::ifstream in(series, std::ios::binary);
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  }
  ge::replay::SeriesView v;
  CHECK_MSG(ge::replay::read_series(bytes, v, error), error);
  CHECK(v.entries.size() == 3 && v.cut.empty());
  CHECK(ge::replay::meta_get(v.meta, ge::replay::kSeriesLineup) == lineup);
  CHECK(ge::replay::meta_get(v.meta, ge::replay::kSeriesTitle) == "blue vs red");
  if (v.entries.size() == 3) {
    CHECK(v.entries[1].name == "dm3-20261128-202500");
    CHECK(std::vector<uint8_t>(v.entries[2].bytes.begin(), v.entries[2].bytes.end()) == g3);
  }
  // Another line-up: a file of its own, the series left as it was.
  const std::string f4 = put(dir, "dm4-20261128-211500.ged", g1);
  CHECK(sv::series_keep(k, f4, "amy, zed", "amy vs zed", 70 * minute, said, error));
  CHECK(said.empty() && fs::exists(f4) && k.series.empty());
  // The same line-up after a long break (the next week's fight) starts afresh too.
  const std::string f5 = put(dir, "dm6-20261128-235900.ged", g2);
  CHECK(sv::series_keep(k, f5, "amy, zed", "amy vs zed", 70 * minute + sv::kSeriesGapUs + 1, said,
                        error));
  CHECK(said.empty() && fs::exists(f4) && fs::exists(f5));
  fs::remove_all(dir, ec);
}

TEST(the_name_templates_are_server_settings_with_sound_words) {
  sv::ServerConfig c;
  ge::console::Cvars cv(true);
  sv::add_server_cvars(cv, c, sv::sample_game());
  for (const char* name : {"demo_name_pov", "demo_name_multiview"}) {
    const ge::console::Cvar* v = cv.find(name);
    CHECK_MSG(v != nullptr, name);
    if (v == nullptr) continue;
    CHECK_MSG(ge::console::words_fault(*v).empty(),
              std::string(name) + ": " + ge::console::words_fault(*v));
  }
  CHECK(cv.find("demo_name_multiview")->value == ge::replay::kDemoNameMultiview);
  cv.set("demo_name_multiview", "{map}_{date}", ge::console::Source::code);
  CHECK(c.demo_name_multiview == "{map}_{date}");
}
