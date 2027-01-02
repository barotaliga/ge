// QUAKE III ARENA'S ROW IN THE NETWORK'S MODULE TABLE (net/net_module.hpp): its dedicated server
// (`sesv +set fs_basegame q3`, q3_dedicated.hpp), the window joined to its servers
// (q3_remote.hpp), and its TV node, which `setv +set fs_basegame q3` opens: one of our servers'
// broadcast, or a recording one made played round and round, shown to the game's own clients on
// port 27961 unless told another (net/gen3_tv_node.hpp), and with `--wire=<port>` to our own
// windows on the engine's TV wire (q3_tv_wire.hpp).
//
// ge:summary Quake III Arena's network module row: its server game, the window's join, its TV
// ge:keywords q3 net-module module-row q3_net_module dedicated-server fs_basegame q3-tv setv
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_dedicated_test.cpp
#include <chrono>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "gen3/body_move.hpp"
#include "gen3/server_list.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/defs/q3_hub_maps.hpp"
#include "shooters_edge/games/q3/defs/q3_masters.hpp"
#include "shooters_edge/games/q3/net/q3_browse.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_demo_convert.hpp"
#include "shooters_edge/games/q3/net/q3_list.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"
#include "shooters_edge/games/q3/net/q3_remote_words.hpp"
#include "shooters_edge/games/q3/net/q3_tv_relay.hpp"
#include "shooters_edge/net/gen3_tv_node.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::net {
namespace {

namespace gn = ge::net;

// THE WINDOW JOINED TO ITS SERVERS (q3_remote.hpp).

void* on_new() { return new Q3Remote(); }
void on_free(void* state) { delete static_cast<Q3Remote*>(state); }

JoinedEnd* on_end(Remote& r) {
  Q3Remote& q = q3_remote(r);
  return q.join ? &q.shared : nullptr;
}

void on_command(Remote& r, const std::string& line) {
  if (q3_own_server_line(r, line)) return;
  if (Q3Join* join = q3_remote(r).join.get()) q3_client_command(join->end, line);
}

std::string on_foot(const Remote& r, double& progress) {
  const Q3Remote& q = q3_remote(r);
  return gen3_remote_foot(q, q.join.get(), progress);
}

std::string on_frame(Remote& r, double, std::vector<std::string>& said) {
  if (const std::shared_ptr<Q3Sweep>& s = q3_remote(r).sweep)  // `localservers`, `ping`
    q3_sweep_step(*s,
                  std::chrono::duration_cast<std::chrono::microseconds>(
                      std::chrono::steady_clock::now().time_since_epoch())
                      .count(),
                  said);
  return {};
}

// Flying free or in another's eyes: a spectator, whichever way he came to be one.
bool on_spectator(const Remote& r) {
  const Q3Remote& q = q3_remote(r);
  if (!q.join || q.join->end.snapshots == 0) return false;
  const auto& me = q3_player_of(q.join->end.stream);
  return (me.move_flags & ge::classic::kQ3MfFollow) != 0 ||
         me.move_type == ge::classic::kQ3MoveSpectator;
}

void on_status(const Remote& r, std::vector<std::string>& lines) {
  const Q3Remote& q = q3_remote(r);
  if (!q.join) return;
  const Q3ClientEnd& end = q.join->end;
  lines.push_back("  in " + std::to_string(end.messages_in) + " messages, " +
                  std::to_string(end.snapshots) + " snapshots (" +
                  std::to_string(end.snapshots_delta) + " as deltas); out " +
                  std::to_string(end.messages_out) + " messages, " + std::to_string(end.moves_out) +
                  " moves; " + std::to_string(q.frames) + " frames drawn" +
                  (q3_join_carried(*q.join) ? "; inside the engine's link" : ""));
}

std::string stopped(const std::string&, int64_t) { return "Stopped demo."; }

// A server moving players on its own clock records jerkily: said as the recording begins.
std::string record_warning(const Remote& r) {
  if (q3_remote(r).synchronous) return {};
  return "^3WARNING: You should set 'g_synchronousClients 1' for smoother demo recording";
}

// The eyes of a match a server kept or sends live, for the demo reader (gen3_demo_eyes.hpp).
const bool kEyesHandedOver = client::Q3DemoEyes::hand_over(&q3_replay_eye, &q3_live_eye);

// EVERY PLAYER'S RECORDING OUT OF A REPLAY FILE, A LEVEL AT A TIME (q3_demo_convert.hpp).
int demo_export(std::span<const uint8_t> in, int pov, std::vector<DemoPiece>& out,
                std::string& error) {
  if (!ge::replay::is_stream(in)) return 0;
  std::vector<Q3Exported> made;
  if (!q3_replay_export(in, pov < 0 ? kQ3EveryPlayer : pov, made, error)) return -1;
  for (Q3Exported& m : made) {
    DemoPiece& piece = out.emplace_back();
    piece.name = std::move(m.name);
    piece.map = std::move(m.map);
    piece.level = m.level;
    piece.player = m.player;
    piece.player_name = std::move(m.player_name);
    piece.frames = m.notes.snapshots;
    piece.bytes = std::move(m.bytes);
  }
  return int(made.size());
}

// A CLIENT RECORDING INTO A REPLAY FILE, OR ONE EYE OF A REPLAY FILE OUT (q3_demo_convert.hpp).
int demo_convert(std::span<const uint8_t> in, std::string_view to_ext, int pov,
                 std::vector<uint8_t>& out, std::string& said, std::string& error) {
  Q3ConvertNotes notes;
  if (to_ext == "ged") {
    if (!client::is_q3_demo(in)) return 0;
    if (!q3_demo_to_replay(in, out, notes, error)) return -1;
    said = "player " + std::to_string(notes.player) +
           "'s recording as a replay file: " + std::to_string(notes.snapshots) + " snapshots, " +
           std::to_string(notes.levels) + " levels, " + std::to_string(notes.lines) + " lines";
    if (notes.areas_dropped > 0)
      said += "; " + std::to_string(notes.areas_dropped) +
              " snapshots' area bits have no place in a replay file";
    return 1;
  }
  if (to_ext != "dm_68" || !ge::replay::is_stream(in)) return 0;
  if (!q3_replay_to_demo(in, pov, out, notes, error)) {
    std::vector<int> players;
    std::string why;
    if (pov >= 0 && q3_replay_players(in, players, why) && !players.empty()) {
      error += "; the match holds players";
      for (const int p : players) error += " " + std::to_string(p);
    }
    return -1;
  }
  said = "player " + std::to_string(notes.player) +
         "'s eye as a recording: " + std::to_string(notes.snapshots) + " snapshots, " +
         std::to_string(notes.levels) + " levels, " + std::to_string(notes.lines) + " lines";
  return 1;
}

// The slot the window's join was given in the match it hosts; -1 before it was.
int own_slot(const Remote& r) {
  const Q3Remote& q = q3_remote(r);
  return q.join == nullptr ? -1 : q.join->end.stream.newest.player.client;
}

bool served_player(const Remote& r, void* served, server::PlayerPlace& out) {
  if (!q3_served_player(served, own_slot(r), out)) return false;
  // The server runs his last command a picture later. A recording played back command by command
  // is held against where that command brings him: the run ahead has it already.
  if (r.by_picture && r.predicted) {
    const auto& ahead = q3_remote(r).predict.state;
    out.origin = {ahead.origin[0], ahead.origin[1], ahead.origin[2]};
    out.velocity = {ahead.velocity[0], ahead.velocity[1], ahead.velocity[2]};
  }
  return true;
}

bool serve_player_at(const Remote& r, void* served, const server::PlayerPlace& at) {
  return q3_serve_player_at(served, own_slot(r), at, q3_remote(r).move_time);
}

}  // namespace

extern const NetModule q3_net_module;
const NetModule q3_net_module{
    .id = "q3",
    .name = "Quake III Arena",
    .server_game = &q3_dedicated_game,
    .scale = &q3_scale,
    .server_manual = &q3_server_manual,
    .tv_port = Q3Relayed::kTvPort,
    .tv_open = &gen3_tv_open<Q3Relayed>,
    .tv_watch_web = true,
    .tv_own_masters = true,
    .port = kPortQ3,
    .rcon_unjoined = "You must be connected, or set rcon_address, to send rcon commands.",
    .connect_second = "The second argument to connect is ignored.",
    .record_ext = "dm_68",
    .base_folder = "baseq3",
    .record_tail = [] { return std::vector<uint8_t>(8, 0xff); },  // two words of -1
    .record_stopped = &stopped,
    .record_warning = &record_warning,
    .login_by_message = false,
    .stuffed_local = false,
    .proxy_chain = true,
    .rulesets = &ge::classic::competition_rulesets,
    .remote_new = &on_new,
    .remote_free = &on_free,
    .remote_start = &q3_remote_start,
    .remote_step = &q3_remote_step,
    .remote_stop = &q3_remote_stop,
    .remote_end = &on_end,
    .remote_command = &on_command,
    .remote_foot = &on_foot,
    .remote_live_mic = [](const Remote& r) { return q3_remote(r).shared.voice_on; },
    .remote_spectator = &on_spectator,
    .remote_user_info = [](Remote& r) { (void)q3_remote_user_info(r); },
    .weapon_command = [](int) { return std::string(); },
    .pitch_limit = ge::gen3::kSteepest * (360.0f / 65536),
    .remote_commands = &add_q3_remote_words,
    .remote_settings = [](Remote&, const std::function<std::string(const char*, const char*)>&) {},
    .remote_frame = &on_frame,
    .remote_status = &on_status,
    .remote_teleporters = [](Remote&, const ge::bsp::Map*) {},
    .remote_world = q3_remote_world,
    .asks = {.query = &q3_query,
             .lan_first = kQ3LanFirstPort,
             .lan_last = kQ3LanLastPort,
             .master_port = kQ3MasterPort,
             .rcon = &pack_rcon,
             .read_rcon = &read_print_packet,
             .plain = &ge::gen3::plain_listed_name,
             .watchable = [](const ge::net::ServerInfo&) { return true; },  // any may watch
             .plays = &q3_plays,
             .shipped = q3::kShippedMasters},
    .popular_maps = q3::kPopularMaps,
    .built_in_maps = q3::kBuiltInMaps,
    .demo_convert = &demo_convert,
    .demo_export = &demo_export,
    .release_defaults = [] { q3_ship_masters(true); },
    .served_player = &served_player,
    .serve_player_at = &serve_player_at,
};

}  // namespace shooters_edge::net
