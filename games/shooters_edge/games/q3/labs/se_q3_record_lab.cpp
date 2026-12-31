// THE se-q3-record LAB: a Quake III Arena match recorded whole by its dedicated server
// (games/shooters_edge/games/q3/net/q3_serve_tv.hpp through the server core's recorder,
// engine/server/autorecord.hpp). Scripted players of the game's own protocol join and fight to a
// frag limit; the recorder starts when the rules' phase turns to the match and finishes when the
// scores come up. Then the file is read back: is every player's view at every frame the one the
// live server gave, what does a second of it cost, and what does it say of the match (the walk of
// each player from above, the scores as they rose, the report it closes with)?
//
//   --basedir=<install> --map=<name>   one of the game's own maps out of the player's packs
//                                      instead of the fixture's hall
//   --keep=<path>                      the match's file written there too
//
// ge:summary The se-q3-record lab: a Quake III Arena match recorded by the server, read back
// ge:keywords lab q3 record multi-view ged sv_autorecord playback views bytes-a-second scores
// ge:keywords match-report keyframes every-player
// ge:skill net replay labs
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "bsp/write.hpp"
#include "core/num_text.hpp"
#include "gen3/oob.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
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
#include "shooters_edge/games/q3/server/q3_game.hpp"

namespace {

namespace gl = ge::lab;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
namespace gn = ge::net;
namespace gs = ge::server;
namespace fs = std::filesystem;
using ge::core::num::to_fixed;

// The fixture's hall as a map of the game's family in a scratch install, a place to start for each.
bool write_install(const fs::path& root, std::string& error) {
  namespace br = ge::bsp;
  br::Fixture hall = br::sample_fixture();
  for (const char* at : {"256 192 64", "700 256 64", "256 400 64", "600 120 64"}) {
    br::Entity e;
    e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}};
    hall.entities.push_back(e);
  }
  std::vector<uint8_t> bytes;
  if (!br::write_bsp(hall, br::Family::v46, &bytes, &error)) return false;
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "baseq3" / "maps", ec);
  std::ofstream(root / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return true;
}

void run(gl::Lab& lab) {
  std::string error;
  std::string root = lab.arg("basedir");
  std::string map = lab.arg("map");
  const int players = std::clamp(int(lab.arg_num("players")), 2, 8);
  const int frag_limit = std::max(1, int(lab.arg_num("fraglimit")));
  const double seconds = lab.arg_num("seconds");
  fs::path scratch;
  if (root.empty()) {
    scratch = fs::temp_directory_path() / "ge_lab_se_q3_record";
    if (!write_install(scratch, error)) {
      lab.fail("se-q3-record: the fixture's map was not written: " + error,
               "next: read kits/bsp/write.hpp's `write_bsp`; skill: bsp");
      return;
    }
    root = scratch.string();
    map = "hall";
  }

  gs::ServerConfig c;
  c.root = root;
  c.map = map;
  c.hostname = "The lab's";
  c.maxclients = 8;
  c.seed = uint32_t(lab.arg_num("seed"));
  gn::SimNetwork net = gn::make_sim_network(c.seed, {});
  gn::Transport port;
  gn::open_sim_transport(port, net, gn::sim_address(0, cn::kPortQ3));
  gs::Server server;
  const gs::ServerGame& game = cn::q3_dedicated_game();
  if (!gs::server_open(server, game, c, &port, nullptr, error) || server.state == nullptr) {
    lab.fail("se-q3-record: the server did not open: " + error,
             "next: point --basedir at the folder that holds the game's base folder and name "
             "one of its maps in --map; skill: classic");
    return;
  }
  cn::Q3Serve& serve = cn::q3_dedicated_serve(server.state);
  game.console(server.state, "fraglimit " + std::to_string(frag_limit));
  game.console(server.state, "timelimit 1");
  std::vector<gn::Transport> ports(static_cast<size_t>(players));
  std::vector<std::unique_ptr<cn::Q3Join>> joins;
  std::vector<int32_t> snapshot_ms(size_t(players), 0);
  for (int i = 0; i < players; i++) {
    gn::open_sim_transport(ports[size_t(i)], net, gn::sim_address(uint32_t(i + 1), cn::kPortQ3));
    joins.push_back(std::make_unique<cn::Q3Join>());
    cn::Q3ClientConfig cc;
    cc.info = std::string("\\name\\Player") + char('A' + i) + "\\rate\\25000\\snaps\\20";
    cc.packs = serve.host.end.packs;
    cn::q3_join_start(*joins.back(), ports[size_t(i)], cc, gn::sim_address(0, cn::kPortQ3), true,
                      uint64_t{7} + uint64_t(i), server.now_us);
  }

  // The match played, the core's recorder beside it; each player's live view kept a frame.
  gs::MatchRecorder recorder;
  recorder.keyframe_seconds = int(lab.arg_num("keyframe"));
  std::vector<std::vector<std::vector<uint8_t>>> live;
  // (A pass of the server between two steps of the rules shows what the last step did.)
  int32_t looked_at = -1;
  const auto look = [&] {
    std::vector<std::vector<uint8_t>> row;
    if (serve.time == looked_at && !live.empty()) {
      row = live.back();
    } else {
      row.resize(static_cast<size_t>(players));
      for (int p = 0; p < players; p++) game.player_view(server.state, p, row[size_t(p)]);
    }
    looked_at = serve.time;
    live.push_back(std::move(row));
  };
  bool finished = false;
  double began_s = 0, ended_s = 0;
  while (!finished && double(server.now_us) / 1e6 < seconds) {
    gn::sim_advance(net, server.now_us);
    const int32_t now = int32_t(server.now_us / 1000);
    for (int i = 0; i < players; i++) {
      cn::Q3Join& j = *joins[size_t(i)];
      cn::q3_join_frame(j, server.now_us);
      for (const cn::Q3ClientEvent& e : j.end.events)
        if (e.kind == cn::Q3ClientEvent::Kind::snapshot) snapshot_ms[size_t(i)] = now;
      j.end.events.clear();
      if (j.end.stage >= cn::Q3ClientStage::primed)
        cn::q3_client_move(j.end,
                           cn::q3_scripted_move(j.end, i, now, snapshot_ms[size_t(i)], false), now);
      cn::q3_join_flush(j, server.now_us);
    }
    gs::server_frame(server);
    switch (gs::match_record_frame(recorder, server, error)) {
      case gs::MatchRecord::started:
        began_s = double(server.now_us) / 1e6;
        live.clear();
        looked_at = -1;
        look();
        break;
      case gs::MatchRecord::recording:
        look();
        break;
      case gs::MatchRecord::finished:
        ended_s = double(server.now_us) / 1e6;
        finished = true;
        break;
      case gs::MatchRecord::failed:
        lab.fail("se-q3-record: the recording did not start: " + error,
                 "next: read games/shooters_edge/games/q3/net/q3_serve_tv.cpp's keyframe hook; "
                 "skill: net");
        return;
      case gs::MatchRecord::none:
        break;
    }
  }
  if (!finished && gs::match_record_stop(recorder, server)) ended_s = double(server.now_us) / 1e6;
  const gs::Recording& rec = recorder.rec;
  const std::string name = gs::match_record_name(map, 0);
  if (const std::string keep = lab.arg("keep"); !keep.empty())
    std::ofstream(keep, std::ios::binary)
        .write(reinterpret_cast<const char*>(rec.bytes.data()), std::streamsize(rec.bytes.size()));

  // The file read back by the core's player: every player's view at every frame against the
  // live server's, then again after seeks.
  gs::Playback pb;
  if (!gs::playback_open(pb, game, rec.bytes, error)) {
    lab.fail("se-q3-record: the recording does not open: " + error,
             "next: run make test T=shooters_edge_q3_tv; skill: replay");
    return;
  }
  const int64_t frames = int64_t(pb.frames.size());
  int differ = 0, seeks_differ = 0;
  int64_t compared = 0;
  const auto same = [&](int64_t frame, int& count) {
    if (frame >= int64_t(live.size())) return;
    compared += players;
    for (int p = 0; p < players; p++) {
      std::vector<uint8_t> v;
      gs::playback_view(pb, p, v);
      count += v != live[size_t(frame)][size_t(p)] ? 1 : 0;
    }
  };
  same(0, differ);
  while (gs::playback_step(pb, error)) same(pb.at, differ);
  for (const int64_t at : {int64_t{1}, frames / 3, frames / 2, frames - 1})
    if (at >= 0 && at <= frames && gs::playback_seek(pb, at, error)) same(at, seeks_differ);

  const int64_t views_compared = compared;
  // The same bytes read as the match itself: where everyone walked, the scores as they rose.
  cn::Q3TvState state;
  const double frame_s = game.frame_seconds(server.state);
  const auto count = static_cast<size_t>(players);
  std::vector<std::vector<double>> px{count}, py{count}, score{count};
  std::vector<double> t_s, second_s, second_bytes;
  uint64_t lines = 0, in_second = 0;
  int entities_most = 0;
  bool read_whole = !pb.keys.empty() && cn::q3_tv_read(state, pb.keys[0].bytes, error);
  for (int64_t f = 0; read_whole && f < frames; f++) {
    read_whole = cn::q3_tv_read(state, pb.frames[size_t(f)], error);
    lines += state.lines.size();
    in_second += pb.frames[size_t(f)].size();
    if ((f + 1) % rec.per_block == 0) {
      second_s.push_back(double(f + 1) * frame_s);
      second_bytes.push_back(double(in_second));
      in_second = 0;
    }
    if (f % 2 != 0) continue;
    t_s.push_back(double(f) * frame_s);
    int shown = 0;
    for (const cn::Q3TvEntity& e : state.entities) shown += e.present ? 1 : 0;
    entities_most = std::max(entities_most, shown);
    for (int p = 0; p < players; p++) {
      const gc::Q3PlayerState& ps = state.players[size_t(p)].state;
      px[size_t(p)].push_back(ps.origin[0]);
      py[size_t(p)].push_back(ps.origin[1]);
      score[size_t(p)].push_back(ps.persistant[gc::kQ3PersScore]);
    }
  }
  const double length_s = double(frames) * frame_s;

  gl::LabTable file{
      "the match's file as the server wrote it",
      {"what", "value"},
      {{"its name under demos/ (the clock at 0)", name},
       {"the match in it (s)", to_fixed(length_s, 1)},
       {"recorded from, to (s on the server's clock)",
        to_fixed(began_s, 2) + " to " + to_fixed(ended_s, 2)},
       {"frames", std::to_string(frames)},
       {"keyframes", std::to_string(pb.keys.size())},
       {"bytes", std::to_string(rec.bytes.size())},
       {"bytes a second", to_fixed(length_s > 0 ? double(rec.bytes.size()) / length_s : 0, 0)},
       {"bytes a second and player",
        to_fixed(length_s > 0 ? double(rec.bytes.size()) / length_s / players : 0, 0)},
       {"a frame's bytes, on average",
        to_fixed(frames > 0 ? double(rec.frame_bytes) / double(frames) : 0, 0)},
       {"a keyframe's bytes, on average",
        to_fixed(rec.keyframes > 0 ? double(rec.keyframe_bytes) / double(rec.keyframes) : 0, 0)},
       {"most entities shown at once", std::to_string(entities_most)},
       {"lines told to players", std::to_string(lines)},
       {"views that differ from the live server's",
        std::to_string(differ) + " of " + std::to_string(views_compared)},
       {"views that differ after a seek", std::to_string(seeks_differ)}}};
  lab.table(file);

  gl::LabTable board{"the scoreboard read out of the file's last frame",
                     {"slot", "name", "score", "deaths", "health", "where"},
                     {}};
  for (int p = 0; read_whole && p < players; p++) {
    const gc::Q3PlayerState& ps = state.players[size_t(p)].state;
    board.rows.push_back(
        {std::to_string(p),
         ge::gen3::packet_info_value(
             state.strings[size_t(shooters_edge::server::kQ3CsPlayers) + size_t(p)], "n"),
         std::to_string(ps.persistant[gc::kQ3PersScore]),
         std::to_string(ps.persistant[gc::kQ3PersKilled]),
         std::to_string(ps.stats[gc::kQ3StatHealth]),
         to_fixed(ps.origin[0], 0) + " " + to_fixed(ps.origin[1], 0) + " " +
             to_fixed(ps.origin[2], 0)});
  }
  lab.table(board);
  int reported = 0;
  if (!server.reports.empty()) {
    const gn::MatchReport& r = server.reports.back();
    gl::LabTable report{"the report the server made at the match's end (" + r.mode + " on " +
                            r.map + ", " + to_fixed(double(r.duration_ms) / 1000.0, 1) + " s)",
                        {"name", "score", "deaths", "seconds played"},
                        {}};
    for (const gn::ReportPlayer& p : r.players)
      report.rows.push_back(
          {p.name, std::to_string(p.score), std::to_string(p.deaths), std::to_string(p.seconds)});
    reported = int(r.players.size());
    lab.table(report);
  }

  int top = 0;
  for (int p = 0; read_whole && p < players; p++)
    top = std::max(top, state.players[size_t(p)].state.persistant[gc::kQ3PersScore]);
  lab.metric("frames", double(frames), "count");
  lab.metric("keyframes", double(pb.keys.size()), "count");
  lab.metric("bytes", double(rec.bytes.size()), "bytes");
  lab.metric("bytes-a-second", length_s > 0 ? double(rec.bytes.size()) / length_s : 0, "bytes");
  lab.metric("views-differ", double(differ + seeks_differ), "count");
  lab.metric("top-score", double(top), "count");
  lab.metric("players-reported", double(reported), "count");
  lab.metric("match-ended", finished ? 1 : 0, "flag");
  if (!read_whole || frames < 20 || differ + seeks_differ != 0 || !serve.fault.empty())
    lab.fail("se-q3-record: the file does not play back as the match was (" +
                 std::to_string(differ + seeks_differ) + " views differ, " +
                 std::to_string(frames) + " frames" + (error.empty() ? "" : ": " + error) + ")",
             "next: run make test T=shooters_edge_q3_tv, then read "
             "games/shooters_edge/games/q3/net/q3_tv.cpp's frame writer; skill: net");
  else if (scratch.empty() && (!finished || reported == 0))
    lab.fail(
        "se-q3-record: the match did not end inside --seconds, so no file was closed by the "
        "rules",
        "next: lower --fraglimit or raise --seconds; skill: labs");

  if (!t_s.empty()) {
    const std::string sub = map + ", " + std::to_string(players) + " players to " +
                            std::to_string(frag_limit) + " frags";
    gl::LineChart above;
    above.frame = {"EVERY PLAYER'S WALK, READ OUT OF THE SERVER'S FILE", sub, "x (units)",
                   "y (units)"};
    above.frame.height = 720;
    above.points = true;
    above.spikes = false;
    for (int p = 0; p < players; p++)
      above.traces.push_back({std::string("Player") + char('A' + p), px[size_t(p)], py[size_t(p)]});
    lab.shot({"walks",
              above.frame.title,
              "One file holds every player: each dot is where a player stood at a frame of the "
              "recording, seen from above. A single-view recording would hold one of these "
              "colours and what that player could see.",
              "a cloud of dots for each player over the map's floors, the clouds meeting where "
              "they fought",
              {{"map", map}, {"frames", std::to_string(frames)}}},
             gl::to_picture(gl::line_chart(above).plot));
    gl::LineChart scores;
    scores.frame = {"THE SCORES AS THE FILE TELLS THEM", sub, "seconds into the match", "score"};
    scores.spikes = false;
    for (int p = 0; p < players; p++)
      scores.traces.push_back({std::string("Player") + char('A' + p), t_s, score[size_t(p)]});
    scores.rules = {double(frag_limit)};
    lab.shot({"scores",
              scores.frame.title,
              "Each player's score at every frame, out of that player's own state in the file: "
              "the scoreboard is whole at any moment a viewer seeks to.",
              "steps upward (a step down is a fall or a self-inflicted death), the first to "
              "touch the dashed frag limit ending the file",
              {{"map", map}}},
             gl::to_picture(gl::line_chart(scores).plot));
    gl::LineChart cost;
    cost.frame = {"WHAT A SECOND OF THE MATCH COSTS IN THE FILE",
                  sub + ": frames only, before the file's packing", "seconds into the match",
                  "bytes"};
    cost.spikes = false;
    cost.traces = {{"the second's frames (bytes)", second_s, second_bytes}};
    for (const gs::Playback::Key& k : pb.keys)
      if (k.frame > 0) cost.marks.push_back({double(k.frame) * frame_s, "keyframe"});
    lab.shot({"cost",
              cost.frame.title,
              "The bytes of each second's frames as the server wrote them (what changed since "
              "the frame before, for everyone at once), with the keyframes a seek starts from "
              "marked.",
              "a band that rises while the players fight and falls while they look for each "
              "other; no step at a keyframe, which is written beside the frames",
              {{"map", map}}},
             gl::to_picture(gl::line_chart(cost).plot));
  }
  gs::server_close(server);
  if (!scratch.empty()) {
    std::error_code ec;
    fs::remove_all(scratch, ec);
  }
}

const gl::LabSpec kSpec{
    "se-q3-record",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/games/q3/net/q3_serve_tv (a Quake III Arena match recorded by its "
    "server): "
    "the server core's recorder on the rules' phase, the file played back against the live views",
    "net",
    "Does the dedicated server record a Quake III Arena match from its first frame to its scores "
    "as one file with every player in it, and does the file play back as each player saw it?",
    {
        {"seed", "1", "the server's and the network's seed"},
        {"players", "4", "scripted players in the match (2 to 8)"},
        {"fraglimit", "5", "the match ends at this score (or at a minute)"},
        {"seconds", "75", "the longest the lab waits for the match's end"},
        {"keyframe", "5", "seconds between the file's keyframes"},
        {"basedir", "", "an install whose packs hold --map (empty: the fixture's hall)"},
        {"map", "", "with --basedir: the map served"},
        {"keep", "", "a path the match's file is also written to (empty: nowhere)"},
    },
    "--seconds=8",
    run,
};
GE_LAB(kSpec);

}  // namespace
