// Quake III Arena's multi-view broadcast (games/q3/net/q3_tv.hpp) and its server hooks
// (q3_serve_tv.hpp): a state written whole and as what changed reads back the same, an entity
// shown to one client reaches that player's view alone, and a dedicated server's match recorded
// by the server core plays back as every player saw it, from the start and from a seek; the
// core's recorder keeps a match from its first frame to its scores, reported once.
//
// ge:summary Tests of Quake III Arena's multi-view broadcast and a served match played back
// ge:keywords q3 tv multi-view keyframe frame audience record playback player-view seek test
// ge:skill net replay
#include <filesystem>
#include <fstream>
#include <memory>

#include "bsp/write.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "server/autorecord.hpp"
#include "server/playback.hpp"
#include "server/record.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/games/q3/net/q3_tv.hpp"
#include "temp_dir.hpp"

using namespace shooters_edge::net;

namespace {
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;
namespace br = ge::bsp;

std::vector<std::vector<uint8_t>> views(const Q3TvState& s) {
  std::vector<std::vector<uint8_t>> out(s.players.size());
  for (size_t p = 0; p < out.size(); p++) q3_tv_view(s, int(p), out[p]);
  return out;
}

Q3TvState sample_state() {
  Q3TvState s;
  s.server_time = 12'350;
  s.strings[0] = "\\mapname\\hall\\sv_hostname\\a server";
  s.strings[544] = "n\\Visor\\t\\0\\model\\visor";
  for (const int n : {0, 3}) {
    s.players[size_t(n)].present = true;
    s.players[size_t(n)].state.client = n;
    s.players[size_t(n)].state.origin[0] = 100.0f * float(n + 1);
    s.players[size_t(n)].state.stats[0] = 100 - n;
    s.entities[size_t(n)].present = true;
    s.entities[size_t(n)].state.type = 1;
    s.entities[size_t(n)].state.origin[0] = 100.0f * float(n + 1);
  }
  s.entities[70] = {true, Q3TvFor::everyone, 0, {}};
  s.entities[70].state.type = 2;
  s.entities[70].state.model = 9;
  s.entities[71] = {true, Q3TvFor::only, 3, {}};
  s.entities[71].state.type = 14;
  s.entities[72] = {true, Q3TvFor::all_but, 3, {}};
  s.entities[72].state.type = 15;
  return s;
}

TEST(a_state_written_whole_and_as_what_changed_reads_back_the_same) {
  const Q3TvState first = sample_state();
  std::vector<uint8_t> key;
  q3_tv_write_keyframe(first, key);
  Q3TvState watch;
  std::string error;
  CHECK_MSG(q3_tv_read(watch, key, error), error);
  CHECK(views(watch) == views(first));
  CHECK(watch.strings == first.strings && watch.server_time == first.server_time);

  // A frame on: a player moved and one left, an entity changed, one went, one came, a string
  // moved, two lines told.
  Q3TvState next = first;
  next.server_time += 50;
  next.players[0].state.origin[0] += 16;
  next.players[3] = Q3TvPlayer{};
  next.entities[3] = Q3TvEntity{};
  next.entities[70].state.origin[2] = 24;
  next.entities[71] = Q3TvEntity{};
  next.entities[200] = {true, Q3TvFor::everyone, 0, {}};
  next.entities[200].state.type = 3;
  next.strings[544] = "";
  next.strings[3] = "The Hall";
  next.lines = {{-1, "print \"Visor left\n\""}, {0, "scores 1 0 0 0"}};
  std::vector<uint8_t> frame;
  q3_tv_write_frame(first, next, frame);
  CHECK_MSG(q3_tv_read(watch, frame, error), error);
  CHECK(views(watch) == views(next));
  CHECK(watch.strings == next.strings && watch.server_time == next.server_time);
  CHECK(watch.lines.size() == 2 && watch.lines[0].client == -1 && watch.lines[1].client == 0 &&
        watch.lines[1].text == "scores 1 0 0 0");
  CHECK(q3_tv_players(watch) == 1 && q3_tv_players(first) == 4);
  // Nothing changed is a frame of a few bytes, and its lines are gone with it.
  Q3TvState same = next;
  same.lines.clear();
  std::vector<uint8_t> still;
  q3_tv_write_frame(next, same, still);
  CHECK_MSG(still.size() < 24, std::to_string(still.size()));
  CHECK_MSG(q3_tv_read(watch, still, error), error);
  CHECK(watch.lines.empty() && views(watch) == views(next));

  // Damage is said, never read as a match.
  std::vector<uint8_t> cut(key.begin(), key.begin() + std::ptrdiff_t(key.size() / 2));
  Q3TvState broken;
  CHECK(!q3_tv_read(broken, cut, error) && !error.empty());
  const std::vector<uint8_t> other = {9, 1, 2, 3};
  CHECK(!q3_tv_read(broken, other, error));
}

TEST(an_entity_shown_to_one_client_reaches_that_players_view_alone) {
  const Q3TvState s = sample_state();
  std::vector<uint8_t> mine, his;
  q3_tv_view(s, 3, mine);
  q3_tv_view(s, 0, his);
  CHECK(!mine.empty() && !his.empty() && mine != his);
  // Without the two entities that have an audience, the two views differ only by the players.
  Q3TvState plain = s;
  plain.entities[71] = plain.entities[72] = Q3TvEntity{};
  std::vector<uint8_t> mine_plain, his_plain;
  q3_tv_view(plain, 3, mine_plain);
  q3_tv_view(plain, 0, his_plain);
  CHECK(mine.size() > mine_plain.size() && his.size() > his_plain.size());
  // A player not in has no view.
  std::vector<uint8_t> nobody;
  q3_tv_view(s, 5, nobody);
  CHECK(nobody.empty());
}

fs::path install(const char* name) {
  const fs::path base = fs::temp_directory_path() / name;
  ge::test::clear_dir(base);
  br::Fixture halls = br::sample_fixture();
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 64"}};
  halls.entities.push_back(spot);
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(br::write_bsp(halls, br::Family::v46, &map, &error), error);
  fs::create_directories(base / "baseq3" / "maps");
  std::ofstream(base / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(map.data()), std::streamsize(map.size()));
  return base;
}

TEST(a_served_match_recorded_by_the_core_plays_back_as_every_player_saw_it) {
  const fs::path base = install("ge_q3_tv_record");
  gn::SimNetwork net = gn::make_sim_network(3, {});
  gn::Transport port, ports[2];
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
  gs::ServerConfig c;
  c.root = base.string();
  c.map = "hall";
  c.maxclients = 4;
  gs::Server server;
  std::string error;
  const gs::ServerGame& game = q3_dedicated_game();
  CHECK_MSG(gs::server_open(server, game, c, &port, nullptr, error), error);
  if (server.state == nullptr) return;
  Q3Serve& serve = q3_dedicated_serve(server.state);
  std::unique_ptr<Q3Join> joins[2];
  int32_t next_move[2] = {};
  for (int i = 0; i < 2; i++) {
    gn::open_sim_transport(ports[i], net, gn::sim_address(uint32_t(i + 1), kPortQ3));
    joins[i] = std::make_unique<Q3Join>();
    Q3ClientConfig cc;
    cc.info = std::string("\\name\\Player") + char('A' + i) + "\\rate\\25000\\snaps\\20";
    cc.packs = serve.host.end.packs;
    q3_join_start(*joins[i], ports[i], cc, gn::sim_address(0, kPortQ3), true,
                  uint64_t{7} + uint64_t(i), server.now_us);
  }
  const auto step = [&] {
    gn::sim_advance(net, server.now_us);
    const int32_t now = int32_t(server.now_us / 1000);
    for (int i = 0; i < 2; i++) {
      Q3Join& j = *joins[i];
      q3_join_frame(j, server.now_us);
      j.end.events.clear();
      if (j.end.stage >= Q3ClientStage::primed && now >= next_move[i]) {
        next_move[i] = now + 10;
        q3_client_move(j.end, q3_scripted_move(j.end, i, now, now, true), now);
      }
      q3_join_flush(j, server.now_us);
    }
    gs::server_frame(server);
  };
  while (server.now_us < 1'500'000) step();
  CHECK(joins[0]->end.stage == Q3ClientStage::active &&
        joins[1]->end.stage == Q3ClientStage::active);

  gs::Recording rec;
  rec.keyframe_seconds = 2;
  CHECK_MSG(gs::record_begin(rec, server, error), error);
  std::vector<std::vector<std::vector<uint8_t>>> live;
  // A pass of the server between two steps of the rules shows what the last step did.
  int32_t looked_at = -1;
  int steps_seen = 0;
  const auto look = [&] {
    std::vector<std::vector<uint8_t>> row;
    if (serve.time == looked_at && !live.empty()) {
      row = live.back();
    } else {
      steps_seen++;
      row.resize(2);
      for (int p = 0; p < 2; p++) game.player_view(server.state, p, row[size_t(p)]);
    }
    looked_at = serve.time;
    live.push_back(std::move(row));
  };
  look();
  const int64_t until = server.now_us + 5'000'000;
  while (server.now_us < until) {
    step();
    gs::record_frame(rec, server);
    look();
  }
  gs::record_finish(rec, server);
  const auto frames = int64_t(live.size()) - 1;
  CHECK(!live.front()[0].empty() && live.front()[0] != live.back()[0]);

  gs::Playback pb;
  CHECK_MSG(gs::playback_open(pb, game, rec.bytes, error), error);
  CHECK_MSG(int64_t(pb.frames.size()) == frames, std::to_string(pb.frames.size()));
  CHECK_MSG(pb.keys.size() >= 3, std::to_string(pb.keys.size()));
  CHECK(gs::playback_players(pb) == 2);
  int wrong = 0;
  const auto same = [&](int64_t frame) {
    for (int p = 0; p < 2; p++) {
      std::vector<uint8_t> v;
      gs::playback_view(pb, p, v);
      if (v != live[size_t(frame)][size_t(p)]) wrong++;
    }
  };
  same(0);
  while (gs::playback_step(pb, error)) same(pb.at);
  CHECK_MSG(error.empty(), error);
  CHECK_MSG(wrong == 0, std::to_string(wrong) + " views differ from the live game's");
  CHECK_MSG(steps_seen > 80, std::to_string(steps_seen));
  for (const int64_t at : {int64_t{1}, frames / 2, frames}) {
    CHECK_MSG(gs::playback_seek(pb, at, error), error);
    same(at);
  }
  CHECK_MSG(wrong == 0, std::to_string(wrong) + " views differ after a seek");
  // Five seconds of two players cost little: the frames are what changed.
  CHECK_MSG(rec.bytes.size() < 64'000, std::to_string(rec.bytes.size()));
  gs::server_close(server);
  ge::test::clear_dir(base);
}

// The core's recorder (sv_autorecord's) on the rules' phase: the file begins with the match and is
// finished when the scores come up, the match's report made once.
TEST(a_match_is_recorded_from_its_first_frame_to_its_scores_and_reported_once) {
  const fs::path base = install("ge_q3_tv_match");
  gn::SimNetwork net = gn::make_sim_network(5, {});
  gn::Transport port, ports[2];
  gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
  gs::ServerConfig c;
  c.root = base.string();
  c.map = "hall";
  c.maxclients = 4;
  gs::Server server;
  std::string error;
  const gs::ServerGame& game = q3_dedicated_game();
  CHECK_MSG(gs::server_open(server, game, c, &port, nullptr, error), error);
  if (server.state == nullptr) return;
  Q3Serve& serve = q3_dedicated_serve(server.state);
  std::unique_ptr<Q3Join> joins[2];
  for (int i = 0; i < 2; i++) {
    gn::open_sim_transport(ports[i], net, gn::sim_address(uint32_t(i + 1), kPortQ3));
    joins[i] = std::make_unique<Q3Join>();
    Q3ClientConfig cc;
    cc.info = std::string("\\name\\") + (i == 0 ? "Winner" : "Other") + "\\rate\\25000\\snaps\\20";
    cc.packs = serve.host.end.packs;
    q3_join_start(*joins[i], ports[i], cc, gn::sim_address(0, kPortQ3), true,
                  uint64_t{9} + uint64_t(i), server.now_us);
  }
  gs::MatchRecorder recorder;
  int started = 0, finished = 0;
  int64_t recorded = 0;
  bool limit_set = false;
  while (server.now_us < 6'000'000 && finished == 0) {
    gn::sim_advance(net, server.now_us);
    const int32_t now = int32_t(server.now_us / 1000);
    for (const std::unique_ptr<Q3Join>& j : joins) {
      q3_join_frame(*j, server.now_us);
      j->end.events.clear();
      if (j->end.stage >= Q3ClientStage::primed)
        q3_client_move(j->end, q3_scripted_move(j->end, 0, now, now, true), now);
      q3_join_flush(*j, server.now_us);
    }
    // Two seconds in, the first player holds the score the limit asks for.
    if (!limit_set && server.now_us >= 2'000'000 && joins[0]->end.stage == Q3ClientStage::active &&
        joins[1]->end.stage == Q3ClientStage::active) {
      limit_set = true;
      CHECK(game.console(server.state, "fraglimit 5"));
      serve.game->clients[0].ps.persistant[ge::classic::kQ3PersScore] = 5;
    }
    gs::server_frame(server);
    switch (gs::match_record_frame(recorder, server, error)) {
      case gs::MatchRecord::started:
        started++;
        break;
      case gs::MatchRecord::recording:
        recorded++;
        break;
      case gs::MatchRecord::finished:
        finished++;
        break;
      default:
        break;
    }
  }
  CHECK(limit_set && started == 1 && finished == 1);
  CHECK(server.phase == gs::LobbyPhase::intermission);
  CHECK_MSG(recorded > 300, std::to_string(recorded));
  CHECK_MSG(server.reports.size() == 1, std::to_string(server.reports.size()));
  if (server.reports.size() == 1) {
    const gn::MatchReport& r = server.reports[0];
    CHECK(r.map == "hall" && r.mode == "ffa" && r.duration_ms > 1500);
    CHECK(r.players.size() == 2 && r.players[0].name == "Winner" && r.players[0].score == 5);
    CHECK(r.players[1].name == "Other" && r.players[1].score < 5);
  }
  // The scores stay up: no second report, and the file plays to its end.
  for (int i = 0; i < 100; i++) gs::server_frame(server);
  CHECK(server.reports.size() == 1);
  gs::Playback pb;
  CHECK_MSG(gs::playback_open(pb, game, recorder.rec.bytes, error), error);
  CHECK(gs::playback_players(pb) == 0);  // nobody had joined at the match's first frame
  while (gs::playback_step(pb, error)) {
  }
  CHECK_MSG(error.empty(), error);
  CHECK(gs::playback_players(pb) == 2);
  gs::server_close(server);
  ge::test::clear_dir(base);
}

}  // namespace
