// Quake III Arena's recordings converted (games/shooters_edge/games/q3/net/q3_demo_convert.hpp):
// one player's eye of a server's replay file as a client recording, held to that player's own
// recording of the same match; a client recording into a replay file and back, snapshot for
// snapshot; what is neither refused in words.
//
// ge:summary Tests of Quake III Arena's recordings converted to and from the replay file
// ge:keywords test q3 demo-convert dm_68 ged round-trip pov
// ge:skill net replay testing
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>

#include "bsp/write.hpp"
#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/sim_network.hpp"
#include "replay/merge.hpp"
#include "server/playback.hpp"
#include "server/record.hpp"
#include "server/server.hpp"
#include "shooters_edge/cli/demo_formats.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_timeline.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_demo_convert.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/games/q3/net/q3_tv.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "temp_dir.hpp"

using namespace shooters_edge::net;

namespace {
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;
namespace br = ge::bsp;

// The game's folder with two small maps, `hall` and `yard`.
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
  for (const char* level : {"hall.bsp", "yard.bsp"})
    std::ofstream(base / "baseq3" / "maps" / level, std::ios::binary)
        .write(reinterpret_cast<const char*>(map.data()), std::streamsize(map.size()));
  return base;
}

// A dedicated server with two scripted players: its recording, and each player's own.
struct Match {
  fs::path base;
  gn::SimNetwork net = gn::make_sim_network(4, {});
  gn::Transport port, tv_port, ports[2];
  gs::Server server;
  gs::Recording rec;
  std::unique_ptr<Q3Join> joins[2];
  // The first player's height at each time of the match, as the step that reached it left it
  // (his own commands move him again before the next), and the clock then.
  std::map<int32_t, float> where;
  std::map<int32_t, int64_t> when;

  explicit Match(const char* name) : base(install(name)) {
    gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
    gn::open_sim_transport(tv_port, net, gn::sim_address(0, 27970));
    gs::ServerConfig c;
    c.root = base.string();
    c.map = "hall";
    c.maxclients = 4;
    c.tv_delay_s = 2;
    std::string error;
    CHECK_MSG(gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error), error);
    for (int i = 0; i < 2; i++) {
      gn::open_sim_transport(ports[i], net, gn::sim_address(uint32_t(i + 1), kPortQ3));
      joins[i] = std::make_unique<Q3Join>();
      Q3ClientConfig cc;
      cc.info = std::string("\\name\\Player") + char('A' + i) + "\\rate\\25000\\snaps\\20";
      cc.packs = serve().host.end.packs;
      q3_join_start(*joins[i], ports[i], cc, gn::sim_address(0, kPortQ3), true,
                    uint64_t{7} + uint64_t(i), server.now_us);
      q3_client_record(joins[i]->end);  // each player's own recording, from the join
    }
    rec.keyframe_seconds = 2;
    CHECK_MSG(gs::record_begin(rec, server, error), error);
  }
  ~Match() {
    gs::server_close(server);
    ge::test::clear_dir(base);
  }
  Q3Serve& serve() { return q3_dedicated_serve(server.state); }
  // One pass of the server and its players; `others` runs whoever else is on the network.
  template <typename Others>
  void run(double seconds, Others others) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      gn::sim_advance(net, server.now_us);
      const int32_t now = int32_t(server.now_us / 1000);
      for (int i = 0; i < 2; i++) {
        Q3Join& j = *joins[i];
        q3_join_frame(j, server.now_us);
        j.end.events.clear();
        if (j.end.stage >= Q3ClientStage::primed)
          q3_client_move(j.end, q3_scripted_move(j.end, i, now, now, true), now);
        q3_join_flush(j, server.now_us);
      }
      gs::server_frame(server);
      gs::record_frame(rec, server);
      if (serve().running &&
          where.emplace(serve().time, serve().game->clients[0].ps.origin[2]).second)
        when[serve().time] = server.now_us;
      others(server.now_us);
    }
  }
};

// Every valid snapshot of a client recording: its time, the player's state, its entities.
struct Shot {
  int32_t time = 0;
  Q3PlayerState player = {};
  std::vector<Q3EntityState> entities;
};
struct Read {
  std::vector<Shot> shots;
  std::vector<std::string> lines;  // server commands that carry no config string
  std::string map;
  int32_t client = -1;
  int game_states = 0;
};
bool read_demo(std::span<const uint8_t> file, Read& out, std::string& error) {
  namespace cl = shooters_edge::client;
  cl::Q3DemoReader d;
  d.file = file;
  for (;;) {
    const cl::Q3DemoRead read = cl::q3_demo_next(d, error);
    if (read == cl::Q3DemoRead::error) return false;
    if (read == cl::Q3DemoRead::end) return true;
    if (d.news.game_state) {
      out.game_states++;
      out.client = d.stream.game.client;
      out.map = ge::gen3::packet_info_value(d.stream.game.strings[kQ3CsServerInfo], "mapname");
    }
    for (int32_t c = d.news.first_command; c <= d.news.last_command; c++) {
      const std::string& text = d.stream.command(c);
      if (!text.starts_with("cs ") && !text.starts_with("bcs")) out.lines.push_back(text);
    }
    if (!d.news.snapshot_valid) continue;
    Shot shot;
    shot.time = d.stream.newest.server_time;
    shot.player = d.stream.newest.player;
    for (int i = 0; i < d.stream.newest.entity_count; i++)
      shot.entities.push_back(d.stream.entity(d.stream.newest, i));
    out.shots.push_back(std::move(shot));
  }
}

bool same(const Shot& a, const Shot& b) {
  if (a.time != b.time || !ge::gen3::same_bits(a.player, b.player)) return false;
  if (a.entities.size() != b.entities.size()) return false;
  for (size_t i = 0; i < a.entities.size(); i++)
    if (!ge::gen3::same_bits(a.entities[i], b.entities[i])) return false;
  return true;
}

// `a`'s time and player are `b`'s and each of `a`'s entities is in `b`.
bool within(const Shot& a, const Shot& b) {
  if (a.time != b.time || !ge::gen3::same_bits(a.player, b.player)) return false;
  for (const Q3EntityState& e : a.entities) {
    bool found = false;
    for (const Q3EntityState& other : b.entities) found = found || ge::gen3::same_bits(e, other);
    if (!found) return false;
  }
  return true;
}

std::vector<uint8_t> own_recording(Match& m, int player) {
  q3_client_record_stop(m.joins[player]->end);
  return m.joins[player]->end.recording.bytes;
}

TEST(a_players_eye_of_the_servers_file_is_that_players_own_recording_snapshot_for_snapshot) {
  Match m("ge_q3_demo_convert_eye");
  if (m.server.state == nullptr) return;
  m.run(6, [](int64_t) {});
  gs::record_finish(m.rec, m.server);
  std::string error;
  std::vector<int> players;
  CHECK_MSG(q3_replay_players(m.rec.bytes, players, error), error);
  CHECK(players == std::vector<int>({0, 1}));
  for (const int player : {0, 1}) {
    std::vector<uint8_t> made;
    Q3ConvertNotes notes;
    CHECK_MSG(q3_replay_to_demo(m.rec.bytes, player, made, notes, error), error);
    Read ours, own;
    CHECK_MSG(read_demo(made, ours, error), error);
    CHECK_MSG(read_demo(own_recording(m, player), own, error), error);
    CHECK(ours.client == player && ours.map == "hall" && ours.game_states == 1);
    CHECK_MSG(ours.shots.size() > 60 && int64_t(ours.shots.size()) == notes.snapshots,
              std::to_string(ours.shots.size()));
    // His own body is in no snapshot of either: it would be drawn round his eyes.
    int bodies = 0, others = 0;
    for (const Read* r : {&ours, &own})
      for (const Shot& shot : r->shots)
        for (const Q3EntityState& e : shot.entities) {
          bodies += e.number == player ? 1 : 0;
          others += e.number == 1 - player ? 1 : 0;
        }
    CHECK_MSG(bodies == 0 && others > 0, std::to_string(bodies) + " of his own body");
    // The player's own recording holds the snapshots the server sent him. Each one the file's
    // eye also has, at the same time, has his state bit for bit and every entity he was sent
    // (the file is not cut by what he could see, so its eye may hold more).
    int held = 0, differ = 0;
    size_t at = 0;
    for (const Shot& theirs : own.shots) {
      while (at < ours.shots.size() && ours.shots[at].time < theirs.time) at++;
      if (at == ours.shots.size() || ours.shots[at].time != theirs.time) continue;
      held++;
      differ += within(theirs, ours.shots[at]) ? 0 : 1;
    }
    CHECK_MSG(held > 60 && differ == 0, std::to_string(differ) + " of " + std::to_string(held));
    // The eye is told the scores of both players, though neither asked the server for them.
    int told = 0;
    for (const std::string& line : ours.lines) told += line.starts_with("scores 2 ") ? 1 : 0;
    CHECK_MSG(told > 0, std::to_string(ours.lines.size()) + " lines, no scores");
  }
  std::vector<uint8_t> made;
  Q3ConvertNotes notes;
  CHECK(!q3_replay_to_demo(m.rec.bytes, 7, made, notes, error));
  CHECK(error.find("player 7") != std::string::npos);
}

TEST(every_players_recording_comes_out_of_the_servers_file_each_as_his_own_eye) {
  Match m("ge_q3_demo_convert_export");
  if (m.server.state == nullptr) return;
  m.run(4, [](int64_t) {});
  gs::record_finish(m.rec, m.server);
  std::string error;
  std::vector<Q3Exported> all;
  CHECK_MSG(q3_replay_export(m.rec.bytes, kQ3EveryPlayer, all, error), error);
  CHECK(all.size() == 2);
  for (size_t i = 0; i < all.size(); i++) {
    // One level, so no number leads the name: the map, the slot, the player's name.
    CHECK(all[i].level == 0 && all[i].player == int(i) && all[i].map == "hall");
    CHECK_MSG(
        all[i].name.starts_with("hall_p" + std::to_string(i)) && all[i].name.ends_with(".dm_68"),
        all[i].name);
    // A piece is that player's eye as the one-player conversion writes it, byte for byte.
    std::vector<uint8_t> alone;
    Q3ConvertNotes notes;
    CHECK_MSG(q3_replay_to_demo(m.rec.bytes, int(i), alone, notes, error), error);
    CHECK(all[i].bytes == alone && all[i].notes.snapshots == notes.snapshots);
  }
  std::vector<Q3Exported> one;
  CHECK(q3_replay_export(m.rec.bytes, 1, one, error) && one.size() == 1 && one[0].player == 1);
  CHECK(one[0].bytes == all[1].bytes);
  CHECK(!q3_replay_export(m.rec.bytes, 7, one, error));
  CHECK(error.find("player 7") != std::string::npos);
}

// Two players' own recordings of one match are views the engine's merge places by the clock
// every snapshot carries.
TEST(two_players_recordings_merge_as_views_placed_by_the_servers_clock) {
  Match m("ge_q3_convert_views");
  if (m.server.state == nullptr) return;
  m.run(3, [](int64_t) {});
  gs::record_finish(m.rec, m.server);
  std::vector<Q3Exported> all;
  std::string error;
  CHECK_MSG(q3_replay_export(m.rec.bytes, kQ3EveryPlayer, all, error), error);
  CHECK(all.size() == 2);
  if (all.size() != 2) return;
  std::vector<shooters_edge::client::ViewMarks> lines;
  CHECK_MSG(shooters_edge::client::demo_timelines(all[0].bytes, lines, error), error);
  CHECK(lines.size() == 1 && lines[0].player == all[0].player && lines[0].clock.size() > 20);
  // Its own path and the other player's, where it saw him.
  CHECK(lines.size() == 1 && lines[0].paths.size() == 2);
  const std::vector<ge::replay::MergeInput> inputs = {{"one", all[0].bytes}, {"two", all[1].bytes}};
  std::vector<uint8_t> series;
  ge::replay::MergedViews merged;
  CHECK_MSG(ge::replay::merge_views(inputs, shooters_edge::cli::se_view_readers(), {}, "", series,
                                    merged, error),
            error);
  CHECK(merged.views.size() == 2 && merged.levels.size() == 1);
  for (const ge::replay::ViewEntry& v : merged.views)
    CHECK_MSG(v.sync.placed && v.sync.method == ge::replay::SyncMethod::clock, v.sync.note);
  if (merged.views.size() == 2)
    CHECK_MSG(
        merged.views[0].sync.offset_ms - merged.views[1].sync.offset_ms ==
            lines[0].clock.front().server_ms -
                [&] {
                  std::vector<shooters_edge::client::ViewMarks> other;
                  (void)shooters_edge::client::demo_timelines(all[1].bytes, other, error);
                  return other.empty() ? 0 : other[0].clock.front().server_ms;
                }(),
        std::to_string(merged.views[0].sync.offset_ms));
}

// A recording kept through a map change holds a game state a level: each level's blocks alone
// are a recording of that level.
TEST(a_recording_through_two_levels_gives_each_level_alone) {
  Match m("ge_q3_convert_levels");
  if (m.server.state == nullptr) return;
  m.run(3, [](int64_t) {});
  gs::record_finish(m.rec, m.server);
  std::vector<Q3Exported> all;
  std::string error;
  CHECK_MSG(q3_replay_export(m.rec.bytes, kQ3EveryPlayer, all, error), error);
  if (all.empty()) return;
  // The level twice over: the first's end mark (two words of -1) left out.
  std::vector<uint8_t> two = all[0].bytes;
  CHECK(two.size() > 8);
  two.resize(two.size() - 8);
  two.insert(two.end(), all[0].bytes.begin(), all[0].bytes.end());
  std::vector<shooters_edge::client::ViewMarks> lines;
  CHECK_MSG(shooters_edge::client::demo_timelines(two, lines, error), error);
  CHECK_MSG(lines.size() == 2, std::to_string(lines.size()));
  for (const shooters_edge::client::ViewMarks& l : lines) {
    std::vector<shooters_edge::client::ViewMarks> alone;
    CHECK_MSG(shooters_edge::client::demo_timelines(l.alone, alone, error), error);
    CHECK(alone.size() == 1);
    if (alone.size() != 1) continue;
    CHECK(alone[0].map == l.map && alone[0].clock.size() == l.clock.size());
    CHECK(alone[0].end_ms == l.end_ms);
  }
}

TEST(the_demo_reader_opens_the_servers_file_as_an_eye_and_follows_another) {
  namespace cl = shooters_edge::client;
  // The game's network module hands the reader the way to make an eye.
  CHECK(net_module("q3") != nullptr && cl::Q3DemoEyes::make != nullptr);
  Match m("ge_q3_demo_convert_follow");
  if (m.server.state == nullptr) return;
  m.run(6, [](int64_t) {});
  gs::record_finish(m.rec, m.server);
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(m.rec.bytes, d, error), error);
  CHECK(d.eyes_source != nullptr && d.replay_v2 && d.multiview_source.empty());
  // The lowest player's eye first.
  int frames = 0;
  while (frames < 40 && cl::next_frame(d, error) == cl::DemoRead::frame) frames++;
  CHECK_MSG(frames == 40 && d.state.player == 0 && d.state.map == "hall", error);
  const double at = d.state.time;
  // The other player's from the same moment on.
  d.track = 1;
  CHECK_MSG(cl::next_frame(d, error) == cl::DemoRead::frame, error);
  CHECK(d.state.player == 1 && d.track == 1 && d.eyes_source != nullptr);
  CHECK_MSG(d.state.time >= at && d.state.time < at + 0.25, std::to_string(d.state.time - at));
  // It is the eye that player's own conversion has at that moment.
  std::vector<uint8_t> made;
  Q3ConvertNotes notes;
  CHECK_MSG(q3_replay_to_demo(m.rec.bytes, 1, made, notes, error), error);
  cl::Demo alone;
  CHECK_MSG(cl::open_demo(made, alone, error), error);
  while (alone.state.frames == 0 || alone.state.time < d.state.time)
    if (cl::next_frame(alone, error) != cl::DemoRead::frame) break;
  CHECK(alone.state.time == d.state.time && alone.state.eye.x == d.state.eye.x &&
        alone.state.eye.y == d.state.eye.y && alone.state.eye.z == d.state.eye.z);
  // His own recording read already, whoever's eyes it shows (dead, he watches another): not made
  // again, so its count of frames stands (made again it would have the other's fewer or more).
  const uint8_t* const read_from = d.bytes.data();
  CHECK(cl::Q3DemoEyes::follow(d, 1, error) && d.bytes.data() == read_from);
  // A slot nobody is in: the eye stays where it was.
  d.track = 7;
  CHECK_MSG(cl::next_frame(d, error) == cl::DemoRead::frame, error);
  CHECK(d.state.player == 1 && d.track == 1);
  int more = 0;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) more++;
  CHECK_MSG(more > 20 && error.empty(), error);
}

// A match over two levels: the eye changed in the second stays in it, though the new eye starts in
// the first; and a player who is gone by then is not followed.
TEST(an_eye_changed_in_a_later_level_stays_in_it) {
  namespace cl = shooters_edge::client;
  Match m("ge_q3_demo_convert_follow_level");
  if (m.server.state == nullptr) return;
  m.run(3, [](int64_t) {});
  CHECK(q3_dedicated_game().console(m.server.state, "map yard"));
  m.run(5, [](int64_t) {});
  CHECK(m.serve().map_name == "yard");
  // The first player leaves; the second plays on.
  q3_dedicated_game().console(m.server.state, "clientkick 0");
  m.joins[0]->end.stage = Q3ClientStage::idle;
  m.run(3, [](int64_t) {});
  gs::record_finish(m.rec, m.server);
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(m.rec.bytes, d, error), error);
  while (d.state.map != "yard")
    if (cl::next_frame(d, error) != cl::DemoRead::frame) break;
  for (int i = 0; i < 20; i++) (void)cl::next_frame(d, error);
  CHECK_MSG(d.state.map == "yard" && d.state.player == 0 && d.state.levels == 2, error);
  const double at = d.state.time;
  CHECK_MSG(cl::Q3DemoEyes::follow(d, 1, error), error);
  CHECK(d.state.map == "yard" && d.state.player == 1 && d.state.levels == 2);
  CHECK_MSG(d.state.time >= at && d.state.time < at + 0.25, std::to_string(d.state.time - at));
  // Past the first player's last frame his eye is refused, and the second's plays on.
  while (cl::next_frame(d, error) == cl::DemoRead::frame && d.state.time < at + 6) {
  }
  const double late = d.state.time;
  CHECK(!cl::Q3DemoEyes::follow(d, 0, error));
  CHECK_MSG(error.find("player 0 is not in the match from this moment on") == 0, error);
  CHECK(d.state.player == 1 && d.state.time == late && d.eyes_source != nullptr);
}

// The scoreboard is told again when an award moves, though no score did.
TEST(an_eye_is_told_the_scores_again_when_an_award_moves) {
  Match m("ge_q3_demo_convert_award");
  if (m.server.state == nullptr) return;
  const auto told = [&](const char* award) {
    std::vector<uint8_t> bytes = m.rec.bytes, made;
    Q3ConvertNotes notes;
    Read read;
    std::string error;
    CHECK_MSG(q3_replay_to_demo(bytes, 0, made, notes, error), error);
    CHECK_MSG(read_demo(made, read, error), error);
    int n = 0;
    for (const std::string& line : read.lines)
      n += line.starts_with("scores 2 ") && line.find(award) != std::string::npos ? 1 : 0;
    return n;
  };
  m.run(3, [](int64_t) {});
  m.serve().game->clients[1].ps.persistant[ge::classic::kQ3PersImpressive] = 77;
  m.run(3, [](int64_t) {});
  gs::record_finish(m.rec, m.server);
  CHECK(told(" 77 ") > 0);
}

TEST(a_client_recording_goes_into_a_replay_file_and_comes_back_snapshot_for_snapshot) {
  Match m("ge_q3_demo_convert_round");
  if (m.server.state == nullptr) return;
  m.run(6, [](int64_t) {});
  const std::vector<uint8_t> recording = own_recording(m, 1);
  std::string error;
  std::vector<uint8_t> replay, back;
  Q3ConvertNotes in, out;
  CHECK_MSG(q3_demo_to_replay(recording, replay, in, error), error);
  CHECK(in.player == 1 && in.levels == 1 && in.snapshots > 60);
  // The file is one the server core's player opens, with the one player in it.
  gs::Playback pb;
  CHECK_MSG(gs::playback_open(pb, q3_dedicated_game(), replay, error), error);
  CHECK(int64_t(pb.frames.size()) == in.snapshots && pb.keys.size() >= 2);
  std::vector<int> players;
  CHECK(q3_replay_players(replay, players, error) && players == std::vector<int>({1}));
  CHECK_MSG(q3_replay_to_demo(replay, -1, back, out, error), error);
  CHECK(out.player == 1 && out.snapshots == in.snapshots);
  Read first, second;
  CHECK_MSG(read_demo(recording, first, error), error);
  CHECK_MSG(read_demo(back, second, error), error);
  CHECK(second.client == 1 && second.map == "hall");
  CHECK(first.shots.size() == second.shots.size());
  int differ = 0;
  for (size_t i = 0; i < std::min(first.shots.size(), second.shots.size()); i++)
    differ += same(first.shots[i], second.shots[i]) ? 0 : 1;
  CHECK_MSG(differ == 0, std::to_string(differ));
  CHECK(first.lines == second.lines);
}

TEST(what_is_neither_kind_of_recording_is_refused_in_words) {
  const std::vector<uint8_t> junk = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
  std::vector<uint8_t> out;
  Q3ConvertNotes notes;
  std::string error;
  CHECK(!q3_demo_to_replay(junk, out, notes, error) && !error.empty());
  error.clear();
  CHECK(!q3_replay_to_demo(junk, -1, out, notes, error));
  CHECK(error.find("not a replay file") != std::string::npos);
}

}  // namespace
