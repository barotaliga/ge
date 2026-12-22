// QUAKE III ARENA'S ROW IN THE NETWORK'S MODULE TABLE (net/net_module.hpp): its dedicated server
// (`sesv +set fs_basegame q3`, q3_dedicated.hpp), the window joined to its servers
// (q3_remote.hpp), and its TV node, which `setv +set fs_basegame q3` opens: one of our servers'
// broadcast, or a recording one made played round and round, shown to the game's own clients on
// port 27961 unless told another (q3_tv_relay.hpp), and with `--wire=<port>` to our own windows on
// the engine's TV wire (q3_tv_wire.hpp).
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

#include "console/ruleset.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/q3/client/q3_demo_play.hpp"
#include "shooters_edge/q3/net/q3_browse.hpp"
#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/net/q3_demo_convert.hpp"
#include "shooters_edge/q3/net/q3_list.hpp"
#include "shooters_edge/q3/net/q3_remote.hpp"
#include "shooters_edge/q3/net/q3_remote_words.hpp"
#include "shooters_edge/q3/net/q3_tv_relay.hpp"

namespace shooters_edge::net {
namespace {

namespace gn = ge::net;
constexpr int kTvPort = 27961;

// ITS TV NODE (q3_tv_relay.hpp): one of our servers' broadcast, or a recording one made, shown to
// the game's own clients.
struct Q3TvNode {
  gn::Transport up, face, wire;  // wire: our own windows' (--wire), when asked for
  Q3TvRelay relay;
  size_t logged = 0;
};

void tv_update(void* node, int64_t now_us, std::vector<std::string>& log) {
  Q3TvNode& n = *static_cast<Q3TvNode*>(node);
  q3_tv_relay_update(n.relay, now_us);
  for (; n.logged < n.relay.log.size(); n.logged++) log.push_back(n.relay.log[n.logged]);
}

std::string tv_status(const void* node) {
  return "Quake III Arena tv: " + q3_tv_relay_status(static_cast<const Q3TvNode*>(node)->relay) +
         ". ";
}

void tv_close(void* node) {
  auto* n = static_cast<Q3TvNode*>(node);
  q3_tv_relay_close(n->relay, n->relay.now_us);
  n->relay.wire_host.reset();
  gn::close_transport(n->up);
  gn::close_transport(n->face);
  gn::close_transport(n->wire);
  delete n;
}

bool tv_open(const TvOpen& o, ModuleTv& out, std::string& said, std::string& error,
             std::string& next) {
  if (o.demo.empty() && !o.has_server && !o.has_watch) {
    error = "a Quake III Arena TV watches one server or plays one recording";
    next =
        "--server=<host:port> (our server's tv_port), --watch=<host:port> (any server of the "
        "game, as a spectator) or --demo=<file.ged or file.dm_68>";
    return false;
  }
  auto n = std::make_unique<Q3TvNode>();
  gn::Address bind = o.bind;
  if (bind.port == 0) bind.port = kTvPort;
  Q3TvRelayConfig rc;
  rc.face.name = o.name.empty() ? "Shooter's Edge TV" : o.name;
  rc.face.password = o.password;
  rc.delay_s = o.delay_s;
  rc.masters = o.masters;
  for (gn::Address& m : rc.masters)
    if (m.port == 0) m.port = kQ3MasterPort;
  if (!o.demo.empty()) {
    if (!q3_tv_relay_play(n->relay, n->face, o.demo_bytes, rc, error)) {
      error = o.demo + ": " + error;
      next =
          "name a recording a Quake III Arena server of ours made (.ged) or a player's own "
          "(.dm_68)";
      return false;
    }
  }
  if (!gn::open_udp_transport(n->face, bind, &error)) {
    error = "the TV's socket did not open on " + gn::to_string(bind) + ": " + error;
    next = "pick a free --port";
    return false;
  }
  if (!o.demo.empty()) {
    said =
        "Quake III Arena tv on " + gn::to_string(bind) + ", playing " + o.demo + " round and round";
  } else {
    if (!gn::open_udp_transport(n->up, gn::ipv4(0, 0, 0, 0, 0), nullptr)) {
      gn::close_transport(n->face);
      error = "the socket to the server did not open";
      next = "check the machine's sockets";
      return false;
    }
    if (o.has_watch) {
      gn::Address game = o.watch;
      if (game.port == 0) game.port = kPortQ3;
      rc.server_password = o.server_password;
      q3_tv_relay_watch(n->relay, n->up, n->face, game, rc, 0);
    } else {
      q3_tv_relay_open(n->relay, n->up, n->face, o.server, rc, 0);
    }
    said = "Quake III Arena tv on " + gn::to_string(bind) +
           (o.has_watch ? ", a spectator on " + gn::to_string(o.watch)
                        : ", watching " + gn::to_string(o.server)) +
           ", " + std::to_string(int(o.delay_s)) + " s behind";
  }
  if (o.wire_bind.port != 0) {  // our own windows on the engine's TV wire too
    if (!gn::open_udp_transport(n->wire, o.wire_bind, &error)) {
      gn::close_transport(n->face);
      gn::close_transport(n->up);
      error = "the socket for our own windows did not open on " + gn::to_string(o.wire_bind) +
              ": " + error;
      next = "pick a free --wire port";
      return false;
    }
    q3_tv_relay_serve_wire(n->relay, n->wire, 32);
    said += "; our own windows on " + gn::to_string(o.wire_bind) + " (se -tv)";
  }
  out.node = n.release();
  out.update = &tv_update;
  out.status = &tv_status;
  out.close = &tv_close;
  return true;
}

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

// ONE EYE OF A MATCH A SERVER KEPT, for the demo reader (q3/client/q3_demo_play.hpp): handed to
// it when this file is linked, since the reader may not reach up to the broadcast's code.
int replay_eye(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
               std::string& error) {
  std::vector<int> players;
  std::string why;
  if (!q3_replay_players(replay, players, why)) return 0;
  if (players.empty()) {
    error = "no one plays in the match the replay file holds";
    return -1;
  }
  Q3ConvertNotes notes;
  if (q3_replay_to_demo(replay, player, out, notes, error)) return 1;
  error += "; the match holds players";
  for (const int p : players) error += " " + std::to_string(p);
  return -1;
}
const struct EyeHandedOver {
  EyeHandedOver() {
    client::q3_set_replay_eye(&replay_eye);
    client::q3_set_live_eye(&q3_live_eye);
  }
} kEyeHandedOver;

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

}  // namespace

extern const NetModule q3_net_module;
const NetModule q3_net_module{
    .id = "q3",
    .name = "Quake III Arena",
    .server_game = &q3_dedicated_game,
    .server_manual = &q3_server_manual,
    .tv_port = kTvPort,
    .tv_open = &tv_open,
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
    .rulesets = [] { return std::span<const ge::console::Ruleset>(); },
    .remote_new = &on_new,
    .remote_free = &on_free,
    .remote_start = &q3_remote_start,
    .remote_step = &q3_remote_step,
    .remote_stop = &q3_remote_stop,
    .remote_end = &on_end,
    .remote_command = &on_command,
    .remote_foot = &on_foot,
    .remote_live_mic = [](const Remote&) { return false; },
    .remote_spectator = [](const Remote&) { return false; },
    .remote_user_info = [](Remote& r) { (void)q3_remote_user_info(r); },
    .weapon_command = [](int) { return std::string(); },
    .remote_commands = &add_q3_remote_words,
    .remote_settings = [](Remote&, const std::function<std::string(const char*, const char*)>&) {},
    .remote_frame = &on_frame,
    .remote_status = &on_status,
    .remote_teleporters = [](Remote&, const ge::brush::Map*) {},
    .remote_world = q3_remote_world,
    .asks = {.query = &q3_query,
             .lan_first = kQ3LanFirstPort,
             .lan_last = kQ3LanLastPort,
             .master_port = kQ3MasterPort,
             .rcon = &pack_rcon,
             .read_rcon = &read_print_packet},
    .demo_convert = &demo_convert,
    .demo_export = &demo_export,
    .release_defaults = [] { q3_ship_masters(true); },
};

}  // namespace shooters_edge::net
