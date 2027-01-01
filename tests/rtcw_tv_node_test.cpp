// A Return to Castle Wolfenstein match watched by others (games/rtcw/net/rtcw_tv_node.hpp,
// rtcw_tv_eye.hpp, games/rtcw/client/rtcw_match_eyes.hpp): a server's file opens in the window as
// one player's eye and changes to another's over a change of map; the TV node passes a live match
// on to the game's own program and to our window, each shown a player where the server had that
// player.
//
// ge:summary Test: a Return to Castle Wolfenstein match watched in the window and through the node
// ge:keywords test rtcw tv node eye replay-file follow viewer window live-eye relay face board
// ge:skill net replay testing
#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "gen3/demo_file.hpp"
#include "gen3/oob.hpp"
#include "net/sim_network.hpp"
#include "rtcw_watched.hpp"
#include "server/record.hpp"
#include "server/spectators.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/tv/tv_live.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_match_eyes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv_eye.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_tv_node.hpp"
#include "shooters_edge/net/gen3_host.hpp"
#include "shooters_edge/net/tv_pages.hpp"
#include "tv/net_link.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
namespace gn = ge::net;
namespace gs = ge::server;
using rtcw_watched::Watched;
using Join = cn::Gen3Join<cn::RtcwMpEndGame>;
using Event = ge::gen3::ClientEvent;

// Bots sit in the last seats of eight, the first of them last.
constexpr int kFritz = 7, kJoe = 6;

// Where every player was at each step, by the level's number and the server's time.
using Places = std::map<std::pair<int32_t, int32_t>, std::map<int, std::array<float, 3>>>;

void note(Places& places, const cn::RtcwTvState& m) {
  const std::string& system = m.strings[1];
  const int32_t level = ge::gen3::packet_number(ge::gen3::packet_info_value(system, "sv_serverid"));
  auto& at = places[{level, m.server_time}];
  for (size_t p = 0; p < m.players.size(); ++p)
    if (m.players[p].present) {
      const float* o = m.players[p].state.origin;
      at[int(p)] = {o[0], o[1], o[2]};
    }
}

// Two bots put in, and the frames before a broadcast starts.
void two_bots(Watched& w) {
  CHECK(w.type("addbot Fritz 4 axis soldier"));
  CHECK(w.type("addbot Joe 4 allies medic"));
  for (int i = 0; i < 200; ++i) gs::server_frame(w.server);
}

// The match as a watcher of the core's reads it, frame by frame.
struct Reader {
  cn::RtcwTvState match;
  void read(const std::vector<uint8_t>& bytes, Places& places) {
    std::string error;
    CHECK_MSG(ge::gen3::tv_read(match, bytes, error), error);
    note(places, match);
  }
};

// A level nobody has named yet and one snapshot of nothing in it, as a recording's first messages.
std::vector<uint8_t> empty_match() {
  namespace g3 = ge::gen3;
  std::vector<uint8_t> file;
  for (const bool level : {true, false}) {
    std::vector<uint8_t> room(1024);
    g3::BitWriter w{room};
    w.write_long(0);
    const gc::RtcwPlayerState nobody = {};
    if (level)
      g3::write_game_state(w, g3::GameState<cn::RtcwMpRecords>{});
    else
      g3::write_snapshot<cn::RtcwMpRecords>(
          w, {.server_time = 900, .areas = {}, .player = &nobody, .entities = {}}, nullptr, 0, {});
    w.write_byte(g3::kSvcEnd);
    g3::demo_append(file, level ? 1 : 2, std::span(room).first(w.size()));
  }
  return file;
}

struct Played {
  int frames = 0;
  std::string map, error;  // the first frame's level
};

Played played(const std::vector<uint8_t>& bytes) {
  Played out;
  cl::Demo demo;
  if (!cl::open_demo(bytes, demo, out.error, cl::client_module("rtcw"))) return out;
  while (cl::next_frame(demo, out.error) == cl::DemoRead::frame)
    if (out.frames++ == 0) out.map = demo.state.map;
  return out;
}

}  // namespace

TEST(a_servers_file_opens_as_one_players_eye_and_changes_to_anothers) {
  Watched w("ge_rtcw_tv_eye");
  if (!w.open) return;
  two_bots(w);
  gs::Recording rec;
  std::string error;
  CHECK_MSG(gs::record_begin(rec, w.server, error), error);
  Places places;
  Reader reader;
  std::vector<uint8_t> key;
  w.server.game->tv_keyframe(w.server.state, key);
  reader.read(key, places);
  for (int i = 0; i < 1600; ++i) {
    if (i == 900) CHECK(w.type("map mp_far"));
    gs::server_frame(w.server);
    gs::record_frame(rec, w.server);
    reader.read(w.server.tv_frame_bytes, places);
  }
  gs::record_finish(rec, w.server);

  // The level's clock runs ahead of the file's by the frames a level is settled in, more after the
  // second level: what the players pressed is timed by it.
  std::vector<uint8_t> eye;
  std::vector<ge::gen3::TvClockStep> clock;
  CHECK_MSG(cn::rtcw_replay_eye(rec.bytes, 7, eye, clock, error) == 1, error);
  CHECK(clock.size() >= 2);
  if (clock.size() >= 2)
    CHECK(clock.front().ahead_ms > 0 && clock.back().ahead_ms > clock.front().ahead_ms);
  const auto live = cn::rtcw_live_eye(rec.bytes);
  CHECK(live != nullptr);
  if (live == nullptr || clock.empty()) return;
  eye.clear();
  (void)live->more(rec.bytes, eye, error);  // false at the recording's end
  CHECK_MSG(error.empty() && !eye.empty(), error);
  for (const ge::gen3::TvClockStep& s : clock) CHECK(live->ahead_ms(s.stream_ms) == s.ahead_ms);

  cl::Demo demo;
  CHECK_MSG(cl::open_demo(rec.bytes, demo, error, cl::client_module("rtcw")), error);
  CHECK(demo.replay_v2 && demo.eyes_source != nullptr);
  int frames = 0, wrong = 0, boards = 0;
  bool kept = false;
  std::map<int, int> eyes;
  std::map<std::string, int> maps;
  while (cl::next_frame(demo, error) == cl::DemoRead::frame) {
    const cl::RtcwDemoView* v = cl::rtcw_demo_view(demo.state);
    CHECK(v != nullptr);
    if (v == nullptr) return;
    ++frames;
    ++eyes[demo.state.player];
    ++maps[demo.state.map];
    boards = std::max(boards, int(v->match.rows.size()));
    cl::Gen3EyeAt stands;
    CHECK(cl::RtcwDemoEyes::where(demo, stands));
    const auto at = places.find({stands.level, stands.time_ms});
    const float* o = v->player.origin;
    wrong += at != places.end() && at->second.contains(demo.state.player) &&
                     at->second[demo.state.player] == std::array{o[0], o[1], o[2]}
                 ? 0
                 : 1;
    if (demo.state.map == "mp_far" && demo.track < 0) demo.track = kFritz;
    if (demo.state.player != kFritz || kept) continue;
    // Out of the round he sees through Joe's eyes: the eye made for him stays, and stays his.
    demo.state.player = kJoe;
    const uint8_t* const made = demo.bytes.data();
    CHECK(cl::next_frame(demo, error) == cl::DemoRead::frame);
    kept = demo.bytes.data() == made && demo.track == kFritz;
    CHECK(kept);
  }
  CHECK_MSG(error.empty(), error);
  CHECK_MSG(frames > 100 && wrong == 0, std::to_string(wrong) + " of " + std::to_string(frames));
  CHECK_MSG(eyes[kFritz] > 40 && eyes[kJoe] > 40,
            std::to_string(eyes[kFritz]) + ", " + std::to_string(eyes[kJoe]));
  CHECK(maps["mp_near"] > 40 && maps["mp_far"] > 40 && boards == 2);

  // Every player's own recording of each level, and one of them back into a file.
  std::vector<cn::DemoPiece> pieces;
  CHECK_MSG(cn::rtcw_demo_export(rec.bytes, -1, pieces, error) == 4, error);
  if (pieces.size() != 4) return;
  CHECK_MSG(pieces[1].name.ends_with("mp_near_p7_Fritz.dm_60"), pieces[1].name);
  std::vector<uint8_t> back;
  std::string said;
  CHECK_MSG(cn::rtcw_demo_convert(pieces[1].bytes, "ged", -1, back, said, error) == 1, error);
  std::vector<uint8_t> none;
  CHECK(cn::rtcw_demo_convert(rec.bytes, "dm_60", 3, none, said, error) == -1);
  CHECK_MSG(error.ends_with("the match holds players 6 7"), error);
  CHECK(cn::rtcw_demo_convert({}, "dm_60", 0, none, said, error) == 0);

  // A hub that watches as a spectator is shown an empty match while the server lets it in: the
  // recording opens as the multiplayer game's still, and nothing is drawn before its first level.
  std::vector<uint8_t> late = empty_match();
  late.insert(late.end(), pieces[1].bytes.begin(), pieces[1].bytes.end());
  const Played plain = played(pieces[1].bytes), after = played(late);
  CHECK_MSG(after.error.empty(), after.error);
  CHECK(plain.frames > 40 && after.frames == plain.frames && after.map == plain.map);
}

// The board says more than scores, so it is told again when any of it moves.
TEST(an_eye_is_told_the_board_again_when_something_in_it_moves) {
  cn::RtcwTvState match;
  for (const size_t slot : {size_t(2), size_t(5)})
    match.players[slot].present = match.entities[slot].present = true;
  cn::RtcwTvEye::Told told;
  const auto line = [&] { return cn::RtcwTvEye::scores_line(told, match); };
  CHECK(line().starts_with("scores 2 0 0 2 0 "));
  CHECK(line().empty());
  match.entities[5].state.powerups = 32;
  CHECK_MSG(line().find(" 5 0 0 0 0 32 ") != std::string::npos, "what he carries");
  match.players[5].state.persistant[gc::kRtcwListEntries - 1] = 1;  // on no board
  CHECK(line().empty());
  match.players[5].state.stats[gc::kRtcwStatPlayerClass] = 3;
  CHECK(!line().empty() && line().empty());
  match.strings[7] = "5";  // the Allies' score, which comes a frame after its scorer's
  CHECK(line().starts_with("scores 2 0 5 "));
}

TEST(a_live_match_reaches_the_games_own_program_and_our_window_through_the_node) {
  Watched w("ge_rtcw_tv_node");
  if (!w.open) return;
  two_bots(w);
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport tv_port, up_port, face_port, wire_port, viewer_port, window_port;
  gn::open_sim_transport(tv_port, net, gn::sim_address(1, 27970));
  gn::open_sim_transport(up_port, net, gn::sim_address(2, 27971));
  gn::open_sim_transport(face_port, net, gn::sim_address(2, uint16_t(cn::RtcwTvNode::kTvPort)));
  gn::open_sim_transport(wire_port, net, gn::sim_address(2, 27962));
  gn::open_sim_transport(viewer_port, net, gn::sim_address(3, 27960));
  gn::open_sim_transport(window_port, net, gn::sim_address(4, 27900));
  gs::Recording rec;
  rec.keyframe_seconds = 2;
  gs::ServerTv tv;
  std::string error;
  CHECK_MSG(gs::record_begin(rec, w.server, error), error);
  gs::server_tv_open(tv, w.server, tv_port);
  Places places;
  Reader reader;
  std::vector<uint8_t> key;
  w.server.game->tv_keyframe(w.server.state, key);
  reader.read(key, places);

  auto relay = std::make_unique<cn::RtcwTvRelay>();
  cn::Gen3TvRelayConfig how;
  how.delay_s = 0.5;
  cn::gen3_tv_relay_open(*relay, up_port, face_port, tv_port.local, how, w.server.now_us);
  cn::gen3_tv_relay_serve_wire(*relay, wire_port, 4);
  auto viewer = std::make_unique<Join>();
  ge::gen3::ClientConfig who;
  who.info = "\\name\\Viewer\\rate\\25000\\snaps\\20";
  cn::gen3_join_start(*viewer, viewer_port, who, face_port.local, false, 3, w.server.now_us);
  ge::tv::TvClient window;
  ge::tv::tv_client_init(window, window_port, wire_port.local, "window", false, 5, w.server.now_us);
  cl::TvLive live;
  cl::Timedemo watched;

  // The level's number is the face's own there: the server's times alone are held.
  std::map<int32_t, std::map<int, std::array<float, 3>>> by_time;
  std::map<int, int> viewer_eyes, window_eyes;
  int wrong = 0, not_marked = 0;
  std::string window_failed;
  const auto hold = [&](const gc::RtcwPlayerState& ps, int32_t time_ms, std::map<int, int>& eyes) {
    const auto at = by_time.find(time_ms);
    ++eyes[ps.client];
    wrong += at != by_time.end() && at->second.contains(ps.client) &&
                     at->second[ps.client] == std::array{ps.origin[0], ps.origin[1], ps.origin[2]}
                 ? 0
                 : 1;
  };
  const int64_t start_us = w.server.now_us, half_us = start_us + 6'000'000;
  while (w.server.now_us < start_us + 12'000'000) {
    gs::server_frame(w.server);
    const int64_t now_us = w.server.now_us;
    gn::sim_advance(net, now_us);
    gs::record_frame(rec, w.server);
    reader.read(w.server.tv_frame_bytes, places);
    for (const auto& [slot, at] : places.rbegin()->second)
      by_time[reader.match.server_time][slot] = at;
    CHECK(gs::server_tv_frame(tv, gs::record_fresh(rec), now_us));
    cn::gen3_tv_relay_update(*relay, now_us);

    cn::gen3_join_frame(*viewer, now_us);
    for (const Event& e : viewer->end.events) {
      if (e.kind != Event::Kind::snapshot) continue;
      const auto& snap = viewer->end.stream.newest;
      if ((snap.flags & ge::gen3::kSnapNotActive) != 0) continue;  // it waits for the match
      hold(snap.player, snap.server_time, viewer_eyes);
      not_marked +=
          cn::RtcwTvNode::riding(snap.player) && (snap.player.move_flags & gc::kRtcwFlagLimbo) == 0
              ? 0
              : 1;
    }
    viewer->end.events.clear();
    if (viewer->end.stage >= ge::gen3::ClientStage::primed) {
      cn::RtcwCommand move{};
      move.server_time = int32_t(now_us / 1000);
      if (now_us > half_us && now_us < half_us + 300'000) move.buttons = gc::kRtcwButtonAttack;
      ge::gen3::client_move(viewer->end, move, int32_t(now_us / 1000));
    }
    cn::gen3_join_flush(*viewer, now_us);

    ge::tv::tv_client_update(window, now_us);
    std::string line;
    if (cl::tv_live_take(live, window.watch, watched, line, error) == cl::TvLiveTake::failed)
      window_failed.assign(line).append(" ").append(error);
    if (!live.open) continue;
    if (now_us > half_us && watched.demo.track < 0) watched.demo.track = kFritz;
    while (cl::next_frame(watched.demo, error) == cl::DemoRead::frame)
      if (const cl::RtcwDemoView* v = cl::rtcw_demo_view(watched.demo.state))
        hold(v->player, v->time_ms, window_eyes);
  }
  CHECK_MSG(relay->error.empty() && window_failed.empty(), relay->error + window_failed);
  CHECK_MSG(wrong == 0, std::to_string(wrong) + " eyes not where the server had the player");
  CHECK(not_marked == 0);
  const auto count = [](std::map<int, int>& eyes) {
    return std::to_string(eyes[kFritz]) + ", " + std::to_string(eyes[kJoe]);
  };
  CHECK_MSG(viewer_eyes[kFritz] > 40 && viewer_eyes[kJoe] > 40, count(viewer_eyes));
  CHECK_MSG(window_eyes[kFritz] > 40 && window_eyes[kJoe] > 40, count(window_eyes));
}

// The hub's page: the node has no port for the game's own program, holds the match back itself and
// says whose it is; the page draws whom it was told to follow, where the server had him.
TEST(a_page_is_shown_a_match_through_the_node_and_told_whose_it_is) {
  Watched w("ge_rtcw_tv_pages");
  if (!w.open) return;
  two_bots(w);
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport tv_port, up_port, no_face, page_port;
  gn::open_sim_transport(tv_port, net, gn::sim_address(1, 27970));
  gn::open_sim_transport(up_port, net, gn::sim_address(2, 27971));
  gn::open_sim_transport(page_port, net, gn::sim_address(4, 27900));
  auto pages = std::make_unique<cn::TvPages>();
  gn::open_sim_transport(pages->port, net, gn::sim_address(2, 27962));
  cn::TvPagesConfig shown;
  shown.source = "192.0.2.9:27960";
  shown.delay_s = 2;
  cn::tv_pages_start(*pages, shown);
  gs::Recording rec;
  rec.keyframe_seconds = 2;
  gs::ServerTv tv;
  std::string error;
  CHECK_MSG(gs::record_begin(rec, w.server, error), error);
  gs::server_tv_open(tv, w.server, tv_port);
  auto relay = std::make_unique<cn::RtcwTvRelay>();
  cn::Gen3TvRelayConfig how;
  how.delay_s = 0;
  cn::gen3_tv_relay_open(*relay, up_port, no_face, tv_port.local, how, w.server.now_us);
  cn::gen3_tv_relay_serve_pages(*relay, *pages);
  ge::tv::TvClient page;
  ge::tv::tv_client_init(page, page_port, pages->port.local, "page", false, 5, w.server.now_us);
  cl::TvLive live;
  cl::Timedemo watched;
  watched.demo.track = kJoe;
  Reader reader;
  std::vector<uint8_t> key;
  Places places;
  w.server.game->tv_keyframe(w.server.state, key);
  reader.read(key, places);
  int seen = 0, wrong = 0;
  std::string failed;
  const int64_t end_us = w.server.now_us + 12'000'000;
  while (w.server.now_us < end_us) {
    gs::server_frame(w.server);
    const int64_t now_us = w.server.now_us;
    gn::sim_advance(net, now_us);
    gs::record_frame(rec, w.server);
    reader.read(w.server.tv_frame_bytes, places);
    CHECK(gs::server_tv_frame(tv, gs::record_fresh(rec), now_us));
    cn::gen3_tv_relay_update(*relay, now_us);
    ge::tv::tv_client_update(page, now_us);
    std::string line;
    if (cl::tv_live_take(live, page.watch, watched, line, error) == cl::TvLiveTake::failed)
      failed.assign(line).append(" ").append(error);
    if (!live.open) continue;
    watched.demo.track = kJoe;
    while (cl::next_frame(watched.demo, error) == cl::DemoRead::frame) {
      const cl::RtcwDemoView* v = cl::rtcw_demo_view(watched.demo.state);
      if (v == nullptr || v->player.client != kJoe) continue;
      ++seen;
      const float* o = v->player.origin;
      cl::Gen3EyeAt stands;
      CHECK(cl::RtcwDemoEyes::where(watched.demo, stands));
      wrong += places[{stands.level, v->time_ms}][kJoe] == std::array{o[0], o[1], o[2]} ? 0 : 1;
    }
  }
  CHECK_MSG(failed.empty() && relay->error.empty(), failed + relay->error);
  CHECK_MSG(seen > 60 && wrong == 0, std::to_string(wrong) + " of " + std::to_string(seen));
  const gn::Status said = ge::tv::tv_host_status(pages->host);
  CHECK(said.phase == gn::StatusPhase::playing && said.map == "mp_near");
  CHECK_MSG(std::ranges::any_of(said.keys,
                                [&](const auto& kv) {
                                  return kv.first == ge::tv::kSourceKey &&
                                         kv.second == shown.source;
                                }),
            "whose match it is");
  cn::tv_pages_close(*pages, w.server.now_us);
}
