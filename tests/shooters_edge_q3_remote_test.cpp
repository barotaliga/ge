// The window joined to a server of Quake III Arena (q3/net/q3_remote.hpp): the shared remote on
// the game's module against the dedicated server on a simulated network: the join through a
// server that checks packs, the level told once, frames drawn through the recording reader, the
// hands' moves run by the server, a line said and heard, the leave; a window without the
// packs told why it stays out; a pack it lacks fetched, kept in its folder and mounted; and
// a lift ridden on the server's own frames.
//
// ge:summary Tests of the window's join to a Quake III Arena server through the game's module
// ge:keywords q3 remote join window module dedicated pure packs fetch keep hands move say test
// ge:skill net shooter
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <span>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "forward/forward.hpp"
#include "hud/net_graph.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/net/match_record.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/net/window_words.hpp"
#include "shooters_edge/q1/net/qw_remote_sheet.hpp"
#include "shooters_edge/q3/client/q3_cvars.hpp"
#include "shooters_edge/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/q3/client/q3_demo_play.hpp"
#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/net/q3_remote.hpp"
#include "shooters_edge/q3/net/q3_remote_words.hpp"
#include "shooters_edge/q3/net/q3_serve.hpp"
#include "shooters_edge/q3/net/q3_server_sheet.hpp"
#include "shooters_edge/q3/server/q3_oob.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"
#include "temp_dir.hpp"

using namespace shooters_edge::net;

namespace {
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace gs = ge::server;
namespace gc = ge::classic;
namespace br = ge::brush;

void put(std::vector<uint8_t>& to, uint32_t v, int bytes) {
  for (int i = 0; i < bytes; i++) to.push_back(uint8_t(v >> (8 * i)));
}

uint32_t crc32_of(const std::vector<uint8_t>& bytes) {
  uint32_t crc = 0xFFFFFFFFu;
  for (const uint8_t b : bytes) {
    crc ^= b;
    for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

// A zip of stored members: the least a pack is.
std::vector<uint8_t> stored_zip(
    const std::vector<std::pair<std::string, std::vector<uint8_t>>>& members) {
  std::vector<uint8_t> out, directory;
  for (const auto& [name, bytes] : members) {
    const auto at = uint32_t(out.size());
    const uint32_t crc = crc32_of(bytes);
    for (std::vector<uint8_t>* to : {&out, &directory}) {
      const bool central = to == &directory;
      put(*to, central ? 0x02014b50u : 0x04034b50u, 4);
      if (central) put(*to, 20, 2);
      put(*to, 20, 2);
      put(*to, 0, 2);
      put(*to, 0, 2);
      put(*to, 0, 4);
      put(*to, crc, 4);
      put(*to, uint32_t(bytes.size()), 4);
      put(*to, uint32_t(bytes.size()), 4);
      put(*to, uint32_t(name.size()), 2);
      put(*to, 0, 2);
      if (central) {
        put(*to, 0, 2);
        put(*to, 0, 2);
        put(*to, 0, 2);
        put(*to, 0, 4);
        put(*to, at, 4);
      }
      to->insert(to->end(), name.begin(), name.end());
    }
    out.insert(out.end(), bytes.begin(), bytes.end());
  }
  const auto start = uint32_t(out.size());
  out.insert(out.end(), directory.begin(), directory.end());
  put(out, 0x06054b50u, 4);
  put(out, 0, 4);
  put(out, uint32_t(members.size()), 2);
  put(out, uint32_t(members.size()), 2);
  put(out, uint32_t(directory.size()), 4);
  put(out, start, 4);
  put(out, 0, 2);
  return out;
}

std::vector<uint8_t> text(std::string_view s) { return {s.begin(), s.end()}; }

// A game folder with one pack: the two programs' stand-ins and a small level.
// A floor to stand on (the halls are drawn and hold no solids: a player there falls).
std::vector<uint8_t> floor_bsp() {
  br::BrushWorld world;
  const float lo[3] = {-1024, -1024, -64}, hi[3] = {1024, 1024, 0};
  world.models.push_back({br::box_brush(lo, hi)});
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "0 0 32"}};
  world.entities.push_back(spot);
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bytes, &error, br::Family::v46), error);
  return bytes;
}

fs::path game_folder(const char* name, bool floor = false) {
  const fs::path base = fs::temp_directory_path() / name;
  ge::test::clear_dir(base);
  br::Fixture halls = br::sample_fixture();
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 64"}};
  halls.entities.push_back(spot);
  std::vector<uint8_t> map;
  std::string error;
  CHECK_MSG(br::write_bsp(halls, br::Family::v46, &map, &error), error);
  if (floor) map = floor_bsp();
  fs::create_directories(base / "baseq3");
  const std::vector<uint8_t> pak = stored_zip({{"vm/cgame.qvm", text("the client's game")},
                                               {"vm/ui.qvm", text("the menus")},
                                               {"maps/hall.bsp", map}});
  std::ofstream(base / "baseq3" / "pak0.pk3", std::ios::binary)
      .write(reinterpret_cast<const char*>(pak.data()), std::streamsize(pak.size()));
  return base;
}

struct Session {
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port, mine;
  gs::Server server;
  Remote remote;
  gc::content::SearchPath files;
  std::vector<std::string> said, printed;
  int new_levels = 0, frames = 0;
  int jumps_heard = 0;  // the jump's cry among the sounds started, over every step
  RemoteStep last = RemoteStep::waiting;
  std::vector<std::string> feet;    // the console's foot line, each change of it in order
  std::vector<double> pack_shares;  // a coming pack's share, step by step
  // Two hops between the window and the server when `hops` is set: the first lets through to
  // the second only, the second to `second_allows`.
  bool hops = false;
  gn::Address second_allows = gn::sim_address(0, kPortQ3);
  gn::Transport first_port, second_port;
  ge::forward::Forward first, second;
  uint16_t next_up = 31000;
  std::string map = "hall";
  fs::path window_base;  // the window's own install when it is not the server's

  bool sends_files = false;  // the server's sv_allowdownload
  bool synchronous = false;  // the server's g_synchronousClients
  bool open(const fs::path& base, bool with_packs) {
    gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
    gn::open_sim_transport(mine, net, gn::sim_address(1, kPortQ3));
    gs::ServerConfig c;
    c.root = base.string();
    c.map = map;
    c.maxclients = 4;
    if (sends_files) c.created["sv_allowdownload"] = "1";  // the game's default sends none
    if (synchronous) c.created["g_synchronousClients"] = "1";
    std::string error;
    CHECK_MSG(gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error), error);
    if (server.state == nullptr) return false;
    std::string why;
    CHECK_MSG(gc::content::open_game_dir((window_base.empty() ? base : window_base).string(), "",
                                         files, why, *gc::content::find_profile("q3")),
              why);
    remote.game = [] { return net_module("q3"); };
    if (with_packs) remote.packs_from = &files.vfs;
    if (with_packs) remote.pure_files = &files.pure;
    ClientConfig cfg;
    cfg.name = "Windower";
    if (!hops) {
      remote_start(remote, mine, gn::sim_address(0, kPortQ3), cfg);
      return true;
    }
    const gn::Address a = gn::sim_address(20, 30000), b = gn::sim_address(21, 30000);
    gn::open_sim_transport(first_port, net, a);
    gn::open_sim_transport(second_port, net, b);
    const auto opener = [this](uint32_t node) {
      return [this, node](gn::Transport& t) {
        return gn::open_sim_transport(t, net, gn::sim_address(node, next_up++));
      };
    };
    ge::forward::ForwardConfig fc;
    fc.name = "first";
    fc.allow = {b};
    fc.seed = 7;
    ge::forward::forward_init(first, fc, first_port, opener(20));
    fc.name = "second";
    fc.allow = {second_allows};
    fc.seed = 8;
    ge::forward::forward_init(second, fc, second_port, opener(21));
    // As the shared connect leaves it: the first hop the address, the rest and the server in
    // the route.
    const std::vector<gn::Address> rest = {b, gn::sim_address(0, kPortQ3)};
    cfg.prx = ge::forward::route_text(rest);
    remote_start(remote, mine, a, cfg);
    return true;
  }

  void run(double seconds) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      const int64_t before = server.now_us;
      gn::sim_advance(net, server.now_us);
      if (hops) {
        ge::forward::forward_update(first, server.now_us);
        ge::forward::forward_update(second, server.now_us);
      }
      gs::server_frame(server);
      if (!remote.active) continue;
      last = remote_step(remote, double(server.now_us - before) * 1e-6, said);
      if (last == RemoteStep::new_level) new_levels++;
      double share = -1;
      const std::string foot = remote.active ? q3_remote_foot(q3_remote(remote), share) : "";
      if (feet.empty() || feet.back() != foot) feet.push_back(foot);
      if (foot.ends_with(".pk3")) pack_shares.push_back(share);
      if (last == RemoteStep::frame || last == RemoteStep::new_level) frames++;
      for (const auto& p : remote.demo.state.prints) printed.push_back(p.text);
      for (const auto& sound : remote.demo.state.started)
        if (sound.name != nullptr && std::string_view(sound.name).ends_with("jump1.wav"))
          jumps_heard++;
    }
  }
};

TEST(the_window_joins_plays_talks_and_leaves) {
  Session s;
  if (!s.open(game_folder("ge_q3_remote"), true)) return;
  Q3Serve& serve = q3_dedicated_serve(s.server.state);
  CHECK(serve.host.end.packs.pure);
  s.remote.view = {0, 90, 0};
  s.run(3);
  const Q3Remote& q = q3_remote(s.remote);
  CHECK(s.remote.active && q.join != nullptr);
  if (!q.join) return;
  CHECK(q.join->end.stage == Q3ClientStage::active);
  CHECK(joined_end(s.remote) != nullptr && joined_end(s.remote)->stage == ClientStage::active);
  CHECK(serve.host.end.unpure == 0);
  CHECK(s.files.pure);  // joined to a server that checks packs: loose files held to its kinds
  // The level told once, then frames; the drawn state is the reader's.
  const shooters_edge::client::DemoState& st = s.remote.demo.state;
  CHECK_MSG(s.new_levels == 1 && s.frames > 20, std::to_string(s.frames));
  CHECK(st.map == "hall" && st.levels == 1 && st.player == 0);
  CHECK(st.stats[shooters_edge::client::kStatHealth] > 0);
  // What was read is let go: the growing file never holds more than is still to read.
  CHECK(s.remote.demo.bytes.size() < 4096);
  bool playing = false;
  for (const std::string& line : s.said) playing = playing || line.rfind("playing on ", 0) == 0;
  CHECK(playing);

  // The hands walk forward along the view and the server moves the player; the drawn view is
  // the hands' with the server's turn.
  const auto eye = st.eye;
  s.remote.hands.forward = 320;
  s.run(1);
  const float walked = std::abs(st.eye.x - eye.x) + std::abs(st.eye.y - eye.y);
  CHECK_MSG(walked > 60, std::to_string(walked));
  s.remote.hands.forward = 0;
  const float turn = gc::q3_short_to_angle(q.join->end.stream.newest.player.delta_angles[1]);
  CHECK(std::abs(st.angles.y - (90 + turn)) < 0.01f);

  // A line said reaches the server and comes back as chat.
  s.printed.clear();
  remote_command(s.remote, "say windows have hands");
  s.run(1);
  bool heard = false;
  for (const std::string& line : s.printed)
    heard = heard || line.find("windows have hands") != std::string::npos;
  CHECK(heard);

  // A setting that moved while joined is told: the server names the player anew, and nothing is
  // sent while nothing moved.
  std::string name = "Windowed";
  s.remote.setting = [&name](const std::string& key) {
    return key == "name" ? name : std::string();
  };
  CHECK(q3_remote_user_info(s.remote));
  CHECK(!q3_remote_user_info(s.remote));
  s.run(1);
  CHECK_MSG(shooters_edge::server::q3_info_get(serve.game->user_info[0], "name") == "Windowed",
            serve.game->user_info[0]);
  CHECK(shooters_edge::server::q3_info_get(serve.game->user_info[0], "snaps") ==
        "40");  // the rest as it was
  // A head of its own, the team figure and the pickups left to the server reach it too; the
  // server stops leaving the player's own pickups to the window.
  std::map<std::string, std::string> mine = {{"model", "visor"},       {"headmodel", "keel"},
                                             {"team_model", "sarge"},  {"team_headmodel", "*sarge"},
                                             {"cg_predictItems", "0"}, {"teamtask", "2"},
                                             {"sex", "female"}};
  s.remote.setting = [&mine](const std::string& key) {
    const auto at = mine.find(key);
    return at == mine.end() ? std::string() : at->second;
  };
  // A key the player made with `setu` goes too, as a mod's rules would read it.
  s.remote.made_user_info = [] {
    return std::vector<std::pair<std::string, std::string>>{{"cg_mymod", "7"}};
  };
  CHECK(q3_remote_user_info(s.remote));
  s.run(1);
  const std::string& told = serve.game->user_info[0];
  for (const auto& [key, value] : mine)
    CHECK_MSG(shooters_edge::server::q3_info_get(told, key) == value, key);
  CHECK_MSG(shooters_edge::server::q3_info_get(told, "cg_mymod") == "7", told);
  CHECK(!serve.game->clients[0].pers.predict_item_pickup);
  s.remote.setting = nullptr;
  s.remote.made_user_info = nullptr;

  // The lagometer's feed: a packet a snapshot with the server's ping, none lost on this
  // network, and the frame's distance from the newest snapshot under a snapshot's gap.
  const ge::hud::NetHistory& net = q.shared.net;
  CHECK_MSG(
      net.count > 30 && uint64_t(net.count) <= q.join->end.snapshots + q.join->end.snapshots_thrown,
      std::to_string(net.count));
  CHECK(ge::hud::net_mark(net, 0) == ge::hud::PacketMark::arrived);
  CHECK(ge::hud::net_loss_percent(net) == 0 && ge::hud::net_round_trip(net, 0) >= 0);
  CHECK(!q.rate_delayed && q.snapshot_age_ms >= 0 && q.snapshot_age_ms < 200);

  // Leaving frees the place.
  remote_disconnect(s.remote);
  CHECK(!s.remote.active && q3_remote(s.remote).join == nullptr);
  CHECK(!s.files.pure);
  s.run(1);
  CHECK_MSG(serve.host.end.slots[0].state <= Q3SlotState::zombie,
            q3_slot_state_name(serve.host.end.slots[0].state));
}

// The fixture's level as the window would have loaded it.
br::Map hall_map() {
  br::Fixture halls = br::sample_fixture();
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "256 192 64"}};
  halls.entities.push_back(spot);
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK_MSG(br::write_bsp(halls, br::Family::v46, &bytes, &error), error);
  CHECK_MSG(br::read_bsp(bytes, &map, &error), error);
  return map;
}

// A second's walk as drawn: the window frames in which the eye moved at all, those in which it
// moved a stride (more than 8 units), and those in which something was drawn between two
// snapshots.
struct Walk {
  int moved = 0, strides = 0, between = 0, frames = 0;
  int scene_behind = 0;  // frames whose drawn scene is at a moment before the newest snapshot's
};

Walk walk_a_second(Session& s) {
  Walk w;
  const shooters_edge::client::DemoState& st = s.remote.demo.state;
  s.remote.hands.forward = 320;
  s.run(0.5);  // up to speed
  auto eye = st.eye;
  const int64_t until = s.server.now_us + 1000000;
  while (s.server.now_us < until) {
    s.run(0.004);
    const float step = std::abs(st.eye.x - eye.x) + std::abs(st.eye.y - eye.y);
    w.moved += step > 0 ? 1 : 0;
    w.strides += step > 8 ? 1 : 0;
    eye = st.eye;
    w.between += s.remote.lerped > 0 ? 1 : 0;
    const auto* drawn = shooters_edge::client::q3_demo_view(st);
    const auto* newest =
        static_cast<const shooters_edge::client::Q3DemoView*>(q3_remote(s.remote).view_new.get());
    if (drawn != nullptr && newest != nullptr && drawn->scene.time_ms < newest->scene.time_ms)
      w.scene_behind++;
    w.frames++;
  }
  s.remote.hands.forward = 0;
  return w;
}

TEST(between_two_snapshots_the_window_draws_what_moved_between_them) {
  // No level is handed over, so the player is not run ahead: what is drawn is the server's.
  Session smooth;
  if (!smooth.open(game_folder("ge_q3_remote_lerp"), true)) return;
  smooth.remote.view = {0, 90, 0};
  smooth.run(3);
  const Walk on = walk_a_second(smooth);
  Session plain;
  if (!plain.open(game_folder("ge_q3_remote_lerp_off"), true)) return;
  plain.remote.view = {0, 90, 0};
  plain.remote.lerp = false;  // cl_lerp 0
  plain.run(3);
  const Walk off = walk_a_second(plain);
  // Off, the eye stands still between snapshots and jumps a stride at each; on, it is drawn
  // along the stride a window frame at a time.
  CHECK_MSG(off.between == 0 && on.between > on.frames / 2,
            std::to_string(on.between) + " of " + std::to_string(on.frames));
  // The game's own scene is drawn at a moment between the two snapshots as well.
  CHECK_MSG(off.scene_behind == 0 && on.scene_behind > on.frames / 2,
            std::to_string(on.scene_behind));
  CHECK_MSG(off.moved < off.frames / 3 && on.moved > on.frames * 2 / 3,
            std::to_string(on.moved) + " against " + std::to_string(off.moved));
  CHECK_MSG(off.strides > 10 && on.strides < off.strides / 4,
            std::to_string(on.strides) + " against " + std::to_string(off.strides));
}

TEST(with_the_level_loaded_the_players_own_moves_run_ahead_of_the_server) {
  Session s;
  if (!s.open(game_folder("ge_q3_remote_ahead"), true)) return;
  s.remote.view = {0, 90, 0};
  s.run(2);
  Q3Remote& q = q3_remote(s.remote);
  CHECK(q.join != nullptr && !s.remote.predicted);
  if (!q.join) return;
  const br::Map map = hall_map();
  net_module("q3")->remote_world(s.remote, &map);
  CHECK(q.tracer != nullptr);
  s.run(0.5);
  CHECK(s.remote.predicted);
  // Walking, the eye drawn is ahead of the newest snapshot's by the moves not yet answered,
  // and the server's answers are the guesses.
  s.remote.hands.forward = 320;
  s.run(1);
  const ge::classic::Q3PlayerState& sent = q.join->end.stream.newest.player;
  const shooters_edge::client::DemoState& st = s.remote.demo.state;
  const float ahead = std::abs(st.eye.x - sent.origin[0]) + std::abs(st.eye.y - sent.origin[1]);
  CHECK_MSG(s.remote.predicted && s.remote.replayed > 0 && ahead > 2 && ahead < 80,
            std::to_string(ahead) + " units ahead over " + std::to_string(s.remote.replayed));
  CHECK_MSG(q.predict.answers > 10 && q.predict.misses == 0,
            std::to_string(q.predict.misses) + " of " + std::to_string(q.predict.answers) +
                ", worst " + std::to_string(q.predict.worst_miss));
  // A level let go leaves the player as the server sends it.
  net_module("q3")->remote_world(s.remote, nullptr);
  s.run(0.2);
  CHECK(!s.remote.predicted && q.tracer == nullptr);
}

TEST(a_server_that_runs_moves_on_its_own_clock_leaves_the_player_as_it_sends_him) {
  Session s;
  s.synchronous = true;
  if (!s.open(game_folder("ge_q3_remote_synchronous"), true)) return;
  s.run(2);
  Q3Remote& q = q3_remote(s.remote);
  CHECK(q.join != nullptr && q.synchronous);
  if (!q.join) return;
  const br::Map map = hall_map();
  net_module("q3")->remote_world(s.remote, &map);
  s.remote.hands.forward = 320;
  s.run(1);
  CHECK(q.tracer != nullptr && !s.remote.predicted);
}

// Three jumps by the hands: the jump's cry is heard once each, and with the player run ahead it
// starts before the snapshot that tells of it.
int three_jumps(Session& s) {
  const int before = s.jumps_heard;
  for (int i = 0; i < 3; i++) {
    s.remote.hands.up = 320;
    s.run(0.1);
    s.remote.hands.up = 0;
    s.run(1.2);
  }
  return s.jumps_heard - before;
}

TEST(what_the_run_ahead_did_is_heard_at_once_and_once) {
  Session told;
  if (!told.open(game_folder("ge_q3_remote_heard_told", true), true)) return;
  told.run(4);  // spawned and standing
  CHECK(three_jumps(told) == 3);
  CHECK(q3_remote(told.remote).heard_ahead == 0);

  Session ahead;
  if (!ahead.open(game_folder("ge_q3_remote_heard_ahead", true), true)) return;
  ahead.run(2);
  br::Map map;
  std::string error;
  CHECK_MSG(br::read_bsp(floor_bsp(), &map, &error), error);
  net_module("q3")->remote_world(ahead.remote, &map);
  ahead.run(2);
  CHECK(ahead.remote.predicted);
  const int heard = three_jumps(ahead);
  CHECK_MSG(heard == 3, std::to_string(heard));
  CHECK_MSG(q3_remote(ahead.remote).heard_ahead >= 3,
            std::to_string(q3_remote(ahead.remote).heard_ahead));
  CHECK(q3_remote(ahead.remote).predict.misses == 0);
}

// The fire button held for half a second: how many steps the drawn round count stood ahead of
// the newest snapshot's (the round a shot takes gone before the server tells of it), and how
// many rounds the drawn count lost in all.
struct Fired {
  int ahead = 0, behind = 0, spent = 0;
  int most_ahead = 0;  // the most rounds the drawn count was under the server's
};
Fired half_a_second_of_fire(Session& s) {
  const auto drawn = [&s] {
    const auto* view = static_cast<const shooters_edge::client::Q3DemoView*>(
        s.remote.demo.state.module_view.get());
    return view != nullptr ? view->player.ammo[2] : 0;  // the machinegun's
  };
  Fired f;
  const int before = drawn();
  s.remote.hands.buttons = 1;
  for (int i = 0; i < 50; i++) {
    s.run(0.01);
    const Q3Remote& q = q3_remote(s.remote);
    const int told = q.join->end.stream.newest.player.ammo[2];
    f.ahead += drawn() < told ? 1 : 0;
    f.behind += drawn() > told ? 1 : 0;
    f.most_ahead = std::max(f.most_ahead, told - drawn());
  }
  s.remote.hands.buttons = 0;
  s.run(1);
  f.spent = before - drawn();
  return f;
}

// Another game's weapons in the slots (`sv_wear q1`: Quake's shotgun in the machinegun's, a shot
// each half second): the server tells the wear in its system info and the window predicts the
// worn clock, so over a slow link the drawn count runs a shot ahead at most (by the slot's own
// clock, two) and never spends what the server will not.
TEST(a_worn_weapons_clock_is_predicted_as_the_server_runs_it) {
  Session s;
  gn::LinkConditions far;
  far.latency_ms = 100;  // the moves run a fifth of a second ahead of the server's answer
  s.net = gn::make_sim_network(1, far);
  if (!s.open(game_folder("ge_q3_remote_worn", true), true)) return;
  CHECK(q3_dedicated_game().console(s.server.state, "set sv_wear q1"));
  CHECK(q3_dedicated_game().console(s.server.state, "map hall"));
  s.run(3);
  Q3Remote& q = q3_remote(s.remote);
  CHECK(q.join != nullptr);
  if (!q.join) return;
  CHECK(q.predict.worn == &shooters_edge::server::q3_wear("q1")->clock);
  br::Map map;
  std::string error;
  CHECK_MSG(br::read_bsp(floor_bsp(), &map, &error), error);
  net_module("q3")->remote_world(s.remote, &map);
  CHECK(q.predict.worn != nullptr);  // a new level's world keeps the server's wear
  s.run(2);
  const Fired f = half_a_second_of_fire(s);
  CHECK_MSG(f.spent >= 1 && f.spent <= 2, std::to_string(f.spent));
  CHECK_MSG(f.behind == 0 && f.most_ahead <= 1,
            std::to_string(f.behind) + " behind, " + std::to_string(f.most_ahead) + " ahead");
  CHECK(q.predict.misses == 0);
}

TEST(a_shot_takes_its_round_from_the_drawn_count_when_the_button_goes_down) {
  Session told;
  if (!told.open(game_folder("ge_q3_remote_shot_told", true), true)) return;
  told.run(4);
  const Fired as_told = half_a_second_of_fire(told);
  CHECK_MSG(as_told.spent >= 4 && as_told.ahead == 0, std::to_string(as_told.spent));

  Session ahead;
  if (!ahead.open(game_folder("ge_q3_remote_shot_ahead", true), true)) return;
  ahead.run(2);
  br::Map map;
  std::string error;
  CHECK_MSG(br::read_bsp(floor_bsp(), &map, &error), error);
  net_module("q3")->remote_world(ahead.remote, &map);
  ahead.run(2);
  const Fired run_ahead = half_a_second_of_fire(ahead);
  // The same rounds spent, the drawn count never behind what the server told, and ahead of it
  // in some steps; nothing to correct.
  CHECK_MSG(run_ahead.spent == as_told.spent,
            std::to_string(run_ahead.spent) + " against " + std::to_string(as_told.spent));
  CHECK_MSG(run_ahead.ahead > 0 && run_ahead.behind == 0,
            std::to_string(run_ahead.ahead) + " ahead, " + std::to_string(run_ahead.behind));
  CHECK(q3_remote(ahead.remote).predict.misses == 0);
  // Told not to, the count is the server's again.
  ahead.remote.weapon.predict = false;
  const Fired off = half_a_second_of_fire(ahead);
  CHECK_MSG(off.ahead == 0 && off.spent == as_told.spent, std::to_string(off.ahead));
}

void write_pack(const fs::path& at, const std::vector<uint8_t>& bytes) {
  std::ofstream(at, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

// A floor with a slab over it that bobs up and down (a lift that never stops), and the spawn
// above the slab.
std::vector<uint8_t> lift_bsp() {
  br::BrushWorld world;
  const float lo[3] = {-1024, -1024, -64}, hi[3] = {1024, 1024, 0};
  world.models.push_back({br::box_brush(lo, hi)});
  const float slab_lo[3] = {-96, -96, -8}, slab_hi[3] = {96, 96, 8};
  world.models.push_back({br::box_brush(slab_lo, slab_hi)});
  br::Entity lift;
  lift.pairs = {{"classname", "func_bobbing"},
                {"model", "*1"},
                {"origin", "0 0 72"},
                {"height", "48"},
                {"speed", "4"}};
  world.entities.push_back(lift);
  br::Entity spot;
  spot.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "0 0 160"}};
  world.entities.push_back(spot);
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(world, &bytes, &error, br::Family::v46), error);
  return bytes;
}

// Six seconds stood on the lift: how far the drawn eye rode, its longest stride between two
// steps of 10 ms, and how far at most it stood from where the newest snapshot has the player.
struct Ride {
  float travel = 0, stride = 0, apart = 0;
};
Ride six_seconds_on_the_lift(Session& s) {
  Ride ride;
  float low = 1e9f, high = -1e9f, last = s.remote.demo.state.eye.z;
  for (int i = 0; i < 600; i++) {
    s.run(0.01);
    const float z = s.remote.demo.state.eye.z;
    const auto& told = q3_remote(s.remote).join->end.stream.newest.player;
    low = std::min(low, z), high = std::max(high, z);
    ride.stride = std::max(ride.stride, std::abs(z - last));
    ride.apart = std::max(ride.apart, std::abs(z - (told.origin[2] + float(told.view_height))));
    last = z;
  }
  ride.travel = high - low;
  return ride;
}

TEST(a_lift_ridden_on_the_servers_own_frames_carries_the_run_ahead_smoothly) {
  const fs::path base = game_folder("ge_q3_remote_lift");
  write_pack(base / "baseq3" / "lift.pk3", stored_zip({{"maps/lift.bsp", lift_bsp()}}));
  Session told;
  told.map = "lift";
  if (!told.open(base, true)) return;
  told.run(4);
  const Ride as_told = six_seconds_on_the_lift(told);
  remote_disconnect(told.remote);
  told.run(1);

  Session ahead;
  ahead.map = "lift";
  if (!ahead.open(base, true)) return;
  ahead.run(2);
  br::Map map;
  std::string error;
  CHECK_MSG(br::read_bsp(lift_bsp(), &map, &error), error);
  net_module("q3")->remote_world(ahead.remote, &map);
  ahead.run(2);
  CHECK(ahead.remote.predicted);
  const Ride ridden = six_seconds_on_the_lift(ahead);
  // The whole of the lift's travel ridden, no stride longer than the lift's own fastest
  // (75 units a second: 0.75 a step), never further from the server's place for the player
  // than drawn as told, and nothing to correct.
  CHECK_MSG(as_told.travel > 95 && ridden.travel > 95 && ridden.travel < 97,
            std::to_string(ridden.travel));
  CHECK_MSG(ridden.stride < 0.8f, std::to_string(ridden.stride));
  CHECK_MSG(ridden.apart <= as_told.apart && ridden.apart < 4,
            std::to_string(ridden.apart) + " against " + std::to_string(as_told.apart));
  CHECK(q3_remote(ahead.remote).predict.misses == 0);
  ge::test::clear_dir(base);
}

// `record` typed mid-match writes the level from its game state on, so the file plays whole.
TEST(a_recording_begun_while_joined_opens_at_the_levels_game_state) {
  const fs::path dir = fs::temp_directory_path() / "ge_q3_remote_record";
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  Session s;
  if (!s.open(game_folder("ge_q3_remote_rec"), true)) return;
  s.run(2);
  std::string error;
  const fs::path file = dir / "late.dm_68";
  CHECK_MSG(remote_record_open(s.remote, file, error), error);
  s.remote.hands.forward = 320;
  s.run(1);
  ge::console::Console con{false};
  const std::string line = remote_record_close(s.remote, con, 0);
  CHECK_MSG(line == "Stopped demo.", line);
  std::ifstream in(file, std::ios::binary);
  const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
  shooters_edge::client::Q3DemoFacts facts;
  CHECK_MSG(shooters_edge::client::q3_demo_facts(bytes, facts, error), error);
  CHECK(facts.map == "hall" && facts.game_states == 1 && !facts.cut && facts.unusable == 0);
  // Three seconds of the server's twenty snapshots a second, two of them before `record`.
  CHECK_MSG(facts.snapshots > 45, std::to_string(facts.snapshots));
  // What is written is let go: the level kept does not grow with the match.
  s.run(1);
  CHECK(s.remote.file.level.bytes.size() < size_t{65536});
  remote_disconnect(s.remote);
  ge::test::clear_dir(dir);
}

TEST(a_window_without_the_packs_is_told_why_it_stays_out) {
  Session s;
  if (!s.open(game_folder("ge_q3_remote_out"), false)) return;
  s.run(4);
  CHECK(!s.remote.active);
  CHECK_MSG(s.remote.why.find("checks game files") != std::string::npos, s.remote.why);
  CHECK(s.new_levels == 0);
}

// A pack beside the game's own on the server, holding a level the window's install lacks.
std::vector<uint8_t> yard_pack() { return stored_zip({{"maps/yard.bsp", floor_bsp()}}); }

TEST(a_pack_the_window_lacks_is_fetched_kept_and_the_level_loaded_once) {
  const fs::path there = game_folder("ge_q3_remote_fetch_sv");
  const fs::path here = game_folder("ge_q3_remote_fetch_cl");
  const std::vector<uint8_t> yard = yard_pack();
  write_pack(there / "baseq3" / "yard.pk3", yard);
  Session s;
  s.map = "yard";
  s.sends_files = true;
  s.window_base = here;
  s.remote.keep_pack = [&s](const std::string& name, std::span<const uint8_t> bytes,
                            std::string& why) {
    return keep_fetched_pack(s.files, name, bytes, why);
  };
  std::map<std::string, std::vector<std::string>> told;
  s.remote.told = [&told](const std::string& name, const std::string& value) {
    told[name].push_back(value);
  };
  if (!s.open(there, true)) return;
  Q3Serve& serve = q3_dedicated_serve(s.server.state);
  s.run(8);
  const auto said = [&s](std::string_view part) {
    return std::any_of(s.said.begin(), s.said.end(), [part](const std::string& line) {
      return line.find(part) != std::string::npos;
    });
  };
  CHECK_MSG(s.remote.active, s.remote.why);
  CHECK(said("Fetching baseq3/yard.pk3") && said("Fetched baseq3/yard.pk3"));
  CHECK(serve.host.end.packs_sent == 1 && serve.host.end.unpure == 0);
  // The level came once, after its pack: read from the window's own files by then.
  CHECK_MSG(s.new_levels == 1 && s.frames > 20,
            std::to_string(s.new_levels) + " levels, " + std::to_string(s.frames) + " frames");
  CHECK(joined_end(s.remote) != nullptr && joined_end(s.remote)->stage == ClientStage::active);
  CHECK(ge::vfs::find(s.files.vfs, "maps/yard.bsp") != nullptr);
  std::ifstream kept(here / "baseq3" / "yard.pk3", std::ios::binary);
  const std::vector<uint8_t> on_disk((std::istreambuf_iterator<char>(kept)),
                                     std::istreambuf_iterator<char>());
  CHECK(on_disk == yard && !fs::exists(here / "baseq3" / "yard.pk3.part"));
  // The foot of the loading screen named the pack with its share while it came, then the level,
  // and is empty in the match.
  const auto pack_at = std::find(s.feet.begin(), s.feet.end(), "baseq3/yard.pk3");
  const auto level_at = std::find(s.feet.begin(), s.feet.end(), "Loading yard...");
  CHECK(pack_at != s.feet.end() && level_at != s.feet.end() && pack_at < level_at);
  CHECK(!s.feet.empty() && s.feet.back().empty());
  CHECK(!s.pack_shares.empty() && std::is_sorted(s.pack_shares.begin(), s.pack_shares.end()));
  for (const double share : s.pack_shares) CHECK(share == -1 || (share >= 0 && share <= 1));
  CHECK_MSG(s.pack_shares.back() > 0, std::to_string(s.pack_shares.back()));
  // And the window's settings had the fetch while it ran: the pack, its size, bytes that grew.
  CHECK(told["cl_currentserveraddress"].size() == 1 && !told["cl_currentserveraddress"][0].empty());
  const std::vector<std::string>& names = told["cl_downloadname"];
  CHECK(names.size() == 2 && names[0] == "baseq3/yard.pk3" && names[1].empty());
  const std::vector<std::string>& sizes = told["cl_downloadsize"];
  CHECK(sizes.size() == 2 && sizes[0] == std::to_string(yard.size()) && sizes[1] == "0");
  const std::vector<std::string>& counts = told["cl_downloadcount"];
  CHECK(counts.size() >= 2 && counts.back() == "0");
  for (size_t i = 0; i + 1 < counts.size(); i++)
    CHECK(std::atoi(counts[i].c_str()) > 0 && std::atoi(counts[i].c_str()) <= int(yard.size()));
  CHECK(told["cl_downloadtime"].size() == 2 && told["cl_downloadtime"][1] == "0");
  remote_disconnect(s.remote);
  ge::test::clear_dir(there);
  ge::test::clear_dir(here);
}

TEST(the_user_info_settings_a_player_makes_are_listed_for_the_join) {
  ge::console::Console con{false};
  Remote r;
  add_remote_commands(con, r);
  con.execute("setu cg_mymod 7");
  con.execute("set plain 1");  // made, but not user info
  const auto made = r.made_user_info();
  CHECK(made.size() == 1 && made[0].first == "cg_mymod" && made[0].second == "7");
}

TEST(a_join_asked_before_the_game_opened_is_asked_again_in_the_games_own) {
  ge::console::Console con{false};
  Remote r;
  add_remote_commands(con, r);
  con.execute("connect 127.0.0.1");  // no game of its own yet: the first game's protocol and port
  CHECK(r.active && r.joined == net_module("q1") && r.server_name == "127.0.0.1:27500");
  remote_queue_frame(r, con);
  CHECK(r.active && r.joined == net_module("q1"));  // the same game still: the join goes on
  r.game = [] { return net_module("q3"); };
  CHECK(remote_join_outlived_its_game(r));
  remote_queue_frame(r, con);
  CHECK(r.active && r.joined == net_module("q3"));
  CHECK_MSG(r.server_name == "127.0.0.1:27960", r.server_name);
  CHECK(!remote_join_outlived_its_game(r));
  remote_disconnect(r);
  // Given up before the game opened: asked again all the same. Left by hand: not.
  r.game = nullptr;
  con.execute("connect 127.0.0.1");
  remote_disconnect(r);
  r.game = [] { return net_module("q3"); };
  remote_queue_frame(r, con);
  CHECK(r.active && r.joined == net_module("q3"));
  con.execute("disconnect");
  r.game = nullptr;
  CHECK(!remote_join_outlived_its_game(r));
  remote_queue_frame(r, con);
  CHECK(!r.active);
}

TEST(the_connections_words_say_what_the_join_holds) {
  Session s;
  // Before any join each says where the window is not.
  CHECK(q3_remote_strings(s.remote).size() == 1 &&
        q3_remote_strings(s.remote)[0] == "Not connected to a Quake III Arena server.");
  CHECK(q3_remote_client_info(s.remote).size() == 1 && q3_remote_packs_read(s.remote).size() == 1);
  s.remote.setting = [](const std::string& name) {
    return name == "cl_showtimedelta" || name == "cg_stats" ? std::string("1") : std::string();
  };
  if (!s.open(game_folder("ge_q3_remote_words"), true)) return;
  s.run(3);
  // The server's info is string 0 and names the map; the last line counts them.
  const std::vector<std::string> strings = q3_remote_strings(s.remote);
  CHECK(strings.size() > 3 && strings[0].starts_with("0: \\"));
  CHECK_MSG(strings[0].find("\\mapname\\") != std::string::npos, strings[0]);
  CHECK(strings.back() == std::to_string(strings.size() - 1) + " config strings set");
  // SERVER INFO: the sheet read from that info, the map's row named as the page names it.
  remote_sheet_command(s.remote, "open", 0);
  const ge::server::SettingsSheet& sheet = s.remote.sheet.sheet;
  const ge::server::SheetRow* map = ge::server::sheet_find(sheet, "map");
  CHECK_MSG(map != nullptr && map->value == "hall", map != nullptr ? map->value : "no map row");
  CHECK(ge::server::sheet_find(sheet, "mapname") == nullptr);
  CHECK(ge::server::sheet_find(sheet, "protocol") != nullptr);
  remote_sheet_command(s.remote, "close", 0);
  const std::vector<std::string> info = q3_remote_client_info(s.remote);
  CHECK(info.size() > 4 && info[0] == "state: active" && info[1].starts_with("server: "));
  const bool named = std::any_of(info.begin(), info.end(), [](const std::string& line) {
    return line.starts_with("  name ") && line.size() > 23;
  });
  CHECK(named);
  // The packs the level is played out of: the game folder's, by their names without endings.
  const std::vector<std::string> packs = q3_remote_packs_read(s.remote);
  CHECK_MSG(packs.size() == 1 && packs[0].find("baseq3/") != std::string::npos, packs[0]);
  // The one the level's map comes out of among them.
  const ge::vfs::FileRef* level = ge::vfs::find(s.files.vfs, "maps/hall.bsp");
  CHECK(level != nullptr);
  if (level != nullptr) {
    const ge::vfs::Source& source = s.files.vfs.sources[level->source];
    const std::string from = source.game + "/" + fs::path(source.path).stem().string();
    CHECK_MSG(packs[0].find(from) != std::string::npos, packs[0] + " lacks " + from);
  }
  // cl_showtimedelta: a line a snapshot, a number of milliseconds.
  const auto deltas = std::count_if(s.said.begin(), s.said.end(), [](const std::string& line) {
    return line.starts_with("time delta ") && line.size() > 11;
  });
  CHECK_MSG(deltas > 10, std::to_string(deltas));
  // cg_stats: a line a drawn frame, its snapshot count and how far between the last two.
  const auto frames = std::count_if(s.said.begin(), s.said.end(), [](const std::string& line) {
    return line.starts_with("Frame ") && line.ends_with(" of the way");
  });
  CHECK_MSG(frames > 10, std::to_string(frames));
  remote_disconnect(s.remote);
}

TEST(a_server_looked_for_from_the_console_is_a_line_and_the_count) {
  Session s;
  if (!s.open(game_folder("ge_q3_remote_sweep"), true)) return;
  gn::Transport asker;
  gn::open_sim_transport(asker, s.net, gn::sim_address(2, 40000));
  Q3Sweep sweep;
  sweep.link = &asker;
  std::string why;
  CHECK(q3_sweep_start(sweep, false, {}, {gn::sim_address(0, kPortQ3)}, s.server.now_us, why));
  std::vector<std::string> lines;
  for (int i = 0; i < 400 && sweep.on; i++) {
    s.run(0.01);
    q3_sweep_step(sweep, s.server.now_us, lines);
  }
  CHECK_MSG(lines.size() == 2, lines.empty() ? "" : lines[0]);
  if (lines.size() == 2) {
    CHECK_MSG(lines[0].starts_with(gn::to_string(gn::sim_address(0, kPortQ3)) + " "), lines[0]);
    CHECK_MSG(lines[0].find(" ms 0/4 hall ") != std::string::npos, lines[0]);  // not in yet
    CHECK(lines[1] == "1 of 1 servers answered.");
  }
  // Slower than cl_maxping: asked and counted, never listed.
  sweep.max_ping_ms = 1;
  lines.clear();
  CHECK(q3_sweep_start(sweep, false, {}, {gn::sim_address(0, kPortQ3)}, s.server.now_us, why));
  for (int i = 0; i < 400 && sweep.on; i++) {
    s.run(0.01);
    q3_sweep_step(sweep, s.server.now_us, lines);
  }
  CHECK_MSG(lines.size() == 1 && lines[0] == "0 of 1 servers answered.",
            lines.empty() ? "" : lines[0]);
  remote_disconnect(s.remote);
}

// A master's list is counted as it comes in: how many it named and how many are known.
TEST(a_masters_list_is_counted_as_it_comes_in) {
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport asker, master;
  gn::open_sim_transport(asker, net, gn::sim_address(2, 40000));
  gn::open_sim_transport(master, net, gn::sim_address(3, 27950));
  Q3Sweep sweep;
  sweep.link = &asker;
  std::string why;
  CHECK(q3_sweep_start(sweep, false, {gn::sim_address(3, 27950)}, {}, 0, why));
  std::vector<std::string> lines;
  bool answered = false;
  for (int64_t now = 0; now < 4'000'000 && sweep.on; now += 10'000) {
    gn::sim_advance(net, now);
    uint8_t buf[1500];
    gn::Address from;
    while (gn::transport_receive(master, buf, sizeof buf, from, now) > 0 && !answered) {
      // Two servers, each a backslash and its six bytes, then the list's end.
      const std::string list = std::string("\xff\xff\xff\xffgetserversResponse") +
                               std::string("\\\x0a\x00\x00\x01\x6d\x38", 7) +
                               std::string("\\\x0a\x00\x00\x02\x6d\x38", 7) + "\\EOT";
      gn::transport_send(master, from, reinterpret_cast<const uint8_t*>(list.data()), list.size(),
                         now);
      answered = true;
    }
    q3_sweep_step(sweep, now, lines);
  }
  CHECK(answered);
  CHECK_MSG(!lines.empty() && lines[0] == "2 servers parsed (total 2)",
            lines.empty() ? "" : lines[0]);
}

TEST(the_moves_carry_the_numbered_buttons_the_walk_and_the_talk) {
  Session s;
  std::string action = "set cl_seen_level 1";
  std::map<std::string, std::string> told;
  s.remote.setting = [&action](const std::string& name) {
    return name == "activeaction" ? action : name == "cl_anonymous" ? "1" : std::string();
  };
  s.remote.told = [&](const std::string& name, const std::string& value) {
    told[name] = value;
    if (name == "activeaction") action = value;
  };
  ge::console::Console con{false};
  s.remote.ignore.con = &con;
  if (!s.open(game_folder("ge_q3_remote_buttons"), true)) return;
  s.run(3);
  // The connect says where the server's name led.
  CHECK(std::any_of(s.said.begin(), s.said.end(), [](const std::string& line) {
    return line.find(" resolved to ") != std::string::npos;
  }));
  // A server without cheats holds the window's cheats while joined.
  CHECK(con.cvars().cheats_held() && !con.cvars().cheats());
  Q3Serve& serve = q3_dedicated_serve(s.server.state);
  const auto sent = [&] { return serve.game->last_cmd[0].buttons; };
  // activeAction handed to the console once, to run as the player's own, and emptied.
  CHECK(told.count("activeaction") == 1 && told["activeaction"].empty());
  CHECK(s.remote.own_run == std::vector<std::string>{"set cl_seen_level 1"});
  CHECK_MSG(shooters_edge::server::q3_info_get(serve.game->user_info[0], "cl_anonymous") == "1",
            serve.game->user_info[0]);
  // Nothing held: no bits.
  CHECK_MSG(sent() == 0, std::to_string(sent()));
  // A numbered button pressed and let go between two moves still reaches the next one.
  shooters_edge::client::Q3HeldButtons& held = shooters_edge::client::q3_held_buttons();
  held.pressed |= 1 << 7;
  s.run(0.05);
  CHECK(held.pressed == 0);                        // taken by a move
  CHECK_MSG(sent() == 0, std::to_string(sent()));  // and the moves after it have it no more
  held.held = 1 << 3;                              // the gesture, held
  s.run(0.05);
  CHECK_MSG(sent() == (gc::kQ3ButtonGesture | gc::kQ3ButtonAny), std::to_string(sent()));
  held.held = 0;
  // Walking: the walk's bit, a key at half the run, and no "any key" for the walk alone.
  s.remote.walking = true;
  s.run(0.05);
  CHECK_MSG(sent() == gc::kQ3ButtonWalking, std::to_string(sent()));
  s.remote.hands.forward = 320;
  s.run(0.05);
  CHECK(serve.game->last_cmd[0].forward_move == 64);
  s.remote.hands.forward = 0;
  s.remote.walking = false;
  // The console up: the talk button, and no "any key" though a button is held.
  s.remote.keys_caught = true;
  held.held = 1 << 11;
  s.run(0.05);
  CHECK_MSG(sent() == ((1 << 11) | gc::kQ3ButtonTalk), std::to_string(sent()));
  held.held = 0;
  s.remote.keys_caught = false;
  remote_disconnect(s.remote);
  CHECK(!con.cvars().cheats_held());  // let go with the join
}

TEST(the_server_words_say_what_they_need) {
  ge::console::Console con{false};
  Remote r;
  r.game = [] { return net_module("q3"); };
  add_q3_remote_words(con, r);
  con.execute("ping");
  CHECK(con.output().back() == "Usage: ping <server>");
  con.execute("ping not..an..address..");
  CHECK(con.output().back() == "Bad server address: not..an..address..");
  con.execute("globalservers 0");
  CHECK(con.output().back() == "Usage: globalservers <master# 0-1> <protocol> [keywords]");
  con.execute("globalservers 0 68");  // no sb_masters here
  CHECK(con.output().back() == "No master server address given.");
  // Each says what it does as it starts.
  // A list of addresses is text: as a number it would read 127, which only some systems'
  // resolvers take for an address.
  con.cvars().add(
      {.name = "sb_masters", .fallback = "127.0.0.1:27950", .kind = ge::console::CvarKind::text});
  CHECK(con.cvars().find("sb_masters")->value == "127.0.0.1:27950");
  con.execute("globalservers 0 68");
  std::string said;
  for (const std::string& l : con.output()) said += "\n    " + l;
  CHECK_MSG(std::find(con.output().begin(), con.output().end(),
                      "Requesting servers from the master...") != con.output().end(),
            "globalservers with a master did not say it asks; the console said:" + said);
  con.execute("localservers");
  CHECK(std::find(con.output().begin(), con.output().end(),
                  "Scanning for servers on the local network...") != con.output().end());
}

// The game's own server console words typed in the window reach the server this machine started
// (as a game hosted in the window hears them), and only that one.
TEST(the_server_consoles_words_reach_the_server_this_machine_started) {
  ge::console::Console con{false};
  std::vector<std::string> ran;
  con.add_command(
      "hostline", "hostline <line>: test",
      [&ran](ge::console::Console&, const ge::console::Args& a) { ran.push_back(a.rest(0)); });
  Remote r;
  r.ignore.con = &con;
  CHECK(!q3_own_server_line(r, "addbot sarge 4"));  // another server's: a player's line
  r.own_server = true;
  CHECK(q3_own_server_line(r, "addbot sarge 4 red"));
  CHECK(q3_own_server_line(r, "botlist"));
  CHECK(!q3_own_server_line(r, "say hello"));
  CHECK(!q3_own_server_line(r, "addbotx"));
  CHECK(ran == std::vector<std::string>({"addbot sarge 4 red", "botlist"}));
}

TEST(the_games_packet_rate_and_time_nudge_reach_the_end) {
  Session s;
  s.remote.setting = [](const std::string& name) {
    return name == "cl_timenudge"   ? std::string("-45")
           : name == "net_qport"    ? std::string("4321")
           : name == "cl_packetdup" ? std::string("9")
           : name == "cl_nodelta"   ? std::string("1")
           : name == "cl_timeout"   ? std::string("30")
           : name == "showpackets"  ? std::string("1")
           : name == "showdrop"     ? std::string("1")
                                    : std::string();
  };
  s.remote.c2spps = 60;
  if (!s.open(game_folder("ge_q3_remote_settings"), true)) return;
  s.run(3);
  const Q3Remote& q = q3_remote(s.remote);
  CHECK(q.join != nullptr && q.join->end.config.max_packets == 60 && q.time_nudge_ms == -30);
  CHECK(q.join != nullptr && q.join->end.config.qport == 4321);  // net_qport: the player's own
  // Repeats held to what a packet can carry, whole snapshots asked, the silence allowed.
  const shooters_edge::net::Q3ClientConfig& own = q.join->end.config;
  CHECK(own.packet_repeats == 5 && own.no_delta && own.timeout_ms == 30000);
  CHECK(own.show_net == 1 && own.show_send && own.show_drop);  // showpackets, showdrop
  CHECK(q.join->end.snapshots > 0 && q.join->end.snapshots_delta == 0);
  remote_disconnect(s.remote);
}

TEST(with_downloads_off_a_level_the_game_lacks_ends_the_join_naming_the_setting) {
  const fs::path there = game_folder("ge_q3_remote_nodl_sv");
  const fs::path here = game_folder("ge_q3_remote_nodl_cl");
  write_pack(there / "baseq3" / "yard.pk3", yard_pack());
  Session s;
  s.map = "yard";
  s.window_base = here;
  s.remote.setting = [](const std::string& name) {
    return name == "cl_allowdownload" ? std::string("0") : std::string();
  };
  s.remote.keep_pack = [&s](const std::string& name, std::span<const uint8_t> bytes,
                            std::string& why) {
    return keep_fetched_pack(s.files, name, bytes, why);
  };
  if (!s.open(there, true)) return;
  s.run(6);
  CHECK(!s.remote.active && s.new_levels == 0);
  CHECK_MSG(s.remote.why.find("Set cl_allowdownload to 1") != std::string::npos, s.remote.why);
  CHECK(q3_dedicated_serve(s.server.state).host.end.packs_sent == 0);
  CHECK(!fs::exists(here / "baseq3" / "yard.pk3"));
  ge::test::clear_dir(there);
  ge::test::clear_dir(here);
}

TEST(a_server_that_sends_no_files_ends_the_join_in_words) {
  const fs::path there = game_folder("ge_q3_remote_nofetch_sv");
  const fs::path here = game_folder("ge_q3_remote_nofetch_cl");
  write_pack(there / "baseq3" / "yard.pk3", yard_pack());
  Session s;
  s.map = "yard";
  s.window_base = here;
  s.remote.keep_pack = [&s](const std::string& name, std::span<const uint8_t> bytes,
                            std::string& why) {
    return keep_fetched_pack(s.files, name, bytes, why);
  };
  if (!s.open(there, true)) return;
  CHECK(q3_dedicated_game().console(s.server.state, "sv_allowdownload 0"));
  CHECK(q3_dedicated_game().console(s.server.state, "map yard"));
  s.run(6);
  CHECK(!s.remote.active && s.new_levels == 0);
  CHECK_MSG(s.remote.why.find("will not send baseq3/yard.pk3") != std::string::npos, s.remote.why);
  CHECK(!fs::exists(here / "baseq3" / "yard.pk3"));
  ge::test::clear_dir(there);
  ge::test::clear_dir(here);
}

TEST(a_pack_the_server_keeps_is_played_without_when_the_level_is_at_hand) {
  const fs::path there = game_folder("ge_q3_remote_without_sv");
  const fs::path here = game_folder("ge_q3_remote_without_cl");
  write_pack(there / "baseq3" / "yard.pk3", yard_pack());
  write_pack(here / "baseq3" / "yard.pk3", yard_pack());
  // The server's own later copy of the level: the pack it reads the level from, so every player is
  // asked for it, though the player's own yard.pk3 holds the same level.
  write_pack(there / "baseq3" / "zextra.pk3",
             stored_zip({{"maps/yard.bsp", floor_bsp()}, {"scripts/extra.txt", {'x', '\n'}}}));
  Session s;
  s.map = "yard";
  s.window_base = here;
  s.remote.keep_pack = [&s](const std::string& name, std::span<const uint8_t> bytes,
                            std::string& why) {
    return keep_fetched_pack(s.files, name, bytes, why);
  };
  if (!s.open(there, true)) return;
  CHECK(q3_dedicated_game().console(s.server.state, "sv_allowdownload 0"));
  CHECK(q3_dedicated_game().console(s.server.state, "map yard"));
  s.run(8);
  CHECK_MSG(s.remote.active, s.remote.why);
  const auto told = std::count_if(s.said.begin(), s.said.end(), [](const std::string& line) {
    return line.find("will not send baseq3/zextra.pk3, so the match is played without it") !=
           std::string::npos;
  });
  CHECK_MSG(told == 1, std::to_string(told));
  CHECK_MSG(s.new_levels == 1 && s.frames > 20,
            std::to_string(s.new_levels) + " levels, " + std::to_string(s.frames) + " frames");
  CHECK(!fs::exists(here / "baseq3" / "zextra.pk3"));
  remote_disconnect(s.remote);
  ge::test::clear_dir(there);
  ge::test::clear_dir(here);
}

TEST(with_downloads_off_packs_the_game_lacks_are_named_when_the_level_is_at_hand) {
  const fs::path there = game_folder("ge_q3_remote_lacked_sv");
  const fs::path here = game_folder("ge_q3_remote_lacked_cl");
  write_pack(there / "baseq3" / "yard.pk3", yard_pack());
  write_pack(here / "baseq3" / "yard.pk3", yard_pack());
  write_pack(there / "baseq3" / "zextra.pk3",
             stored_zip({{"maps/yard.bsp", floor_bsp()}, {"scripts/extra.txt", {'x', '\n'}}}));
  Session s;
  s.map = "yard";
  s.window_base = here;
  s.remote.setting = [](const std::string& name) {
    return name == "cl_allowdownload" ? std::string("0") : std::string();
  };
  s.remote.keep_pack = [&s](const std::string& name, std::span<const uint8_t> bytes,
                            std::string& why) {
    return keep_fetched_pack(s.files, name, bytes, why);
  };
  if (!s.open(there, true)) return;
  s.run(8);
  CHECK_MSG(s.remote.active, s.remote.why);
  const auto named = std::count_if(s.said.begin(), s.said.end(), [](const std::string& line) {
    return line.find("packs this game does not have: baseq3/zextra.pk3.") != std::string::npos;
  });
  CHECK_MSG(named == 1, std::to_string(named));
  CHECK(q3_dedicated_serve(s.server.state).host.end.packs_sent == 0);
  CHECK(!fs::exists(here / "baseq3" / "zextra.pk3"));
  remote_disconnect(s.remote);
  ge::test::clear_dir(there);
  ge::test::clear_dir(here);
}

TEST(only_a_plain_new_pack_of_the_games_own_folder_is_kept) {
  const fs::path here = game_folder("ge_q3_remote_keep");
  gc::content::SearchPath files;
  std::string why;
  CHECK_MSG(
      gc::content::open_game_dir(here.string(), "", files, why, *gc::content::find_profile("q3")),
      why);
  const std::vector<uint8_t> yard = yard_pack();
  const size_t mounted = files.vfs.sources.size();
  for (const char* name :
       {"baseq3/../yard.pk3", "missionpack/yard.pk3", "baseq3/yard.cfg", "baseq3/sub/yard.pk3",
        "baseq3/_yard.pk3", "baseq3/pak0.pk3", "yard.pk3"}) {
    why.clear();
    CHECK_MSG(!keep_fetched_pack(files, name, yard, why) && !why.empty(), name);
  }
  const std::vector<uint8_t> junk = text("no archive at all");
  CHECK(!keep_fetched_pack(files, "baseq3/junk.pk3", junk, why));
  CHECK_MSG(why.find("does not open") != std::string::npos, why);
  CHECK(files.vfs.sources.size() == mounted && !fs::exists(here / "baseq3" / "junk.pk3"));
  CHECK_MSG(keep_fetched_pack(files, "baseq3/yard.pk3", yard, why), why);
  CHECK(files.vfs.sources.size() == mounted + 1 && fs::exists(here / "baseq3" / "yard.pk3"));
  ge::test::clear_dir(here);
}

}  // namespace

TEST(the_window_plays_through_a_chain_of_two_forwarders) {
  CHECK(net_module("q3")->proxy_chain);
  Session s;
  s.hops = true;
  if (!s.open(game_folder("ge_q3_remote_hops"), true)) return;
  s.remote.view = {0, 90, 0};
  s.run(4);
  const Q3Remote& q = q3_remote(s.remote);
  CHECK(s.remote.active && q.join != nullptr);
  if (!q.join) return;
  // The route was dialled, the game's session rides the engine's link through both hops, and
  // the server knows the player by the second hop's address.
  CHECK(q.join->dial.state == ge::forward::DialState::routed);
  CHECK(q.join->end.stage == Q3ClientStage::active && q3_join_carried(*q.join));
  const Q3Serve& serve = q3_dedicated_serve(s.server.state);
  CHECK(gn::sim_node(serve.host.end.slots[0].address) == 21);
  CHECK(s.first.stats.routed == 1 && s.second.stats.routed == 1);
  CHECK(s.first.stats.bytes_in > 1000 && s.second.stats.bytes_out > 1000);
  // Played as it is straight: the hands walk and the server moves the player.
  const shooters_edge::client::DemoState& st = s.remote.demo.state;
  const auto eye = st.eye;
  s.remote.hands.forward = 320;
  s.run(1);
  const float walked = std::abs(st.eye.x - eye.x) + std::abs(st.eye.y - eye.y);
  CHECK_MSG(walked > 60, std::to_string(walked));
}

TEST(a_route_a_forwarder_refuses_drops_the_window_with_the_reason) {
  Session s;
  s.hops = true;
  s.second_allows = gn::sim_address(9, kPortQ3);  // not the server
  if (!s.open(game_folder("ge_q3_remote_refused"), true)) return;
  s.run(8);
  CHECK(joined_end(s.remote) == nullptr || joined_end(s.remote)->stage == ClientStage::dropped);
  bool told = false;
  std::string all;
  for (const std::string& line : s.said) {
    all += line + " | ";
    told = told || line.find("forward") != std::string::npos ||
           line.find("route") != std::string::npos;
  }
  CHECK_MSG(told, all);
}

TEST(server_info_lists_the_matchs_settings_first_then_every_other_pair) {
  ge::server::SettingsSheet sheet;
  q3_sheet_from_info(sheet,
                     "\\sv_hostname\\Noisy\\g_gametype\\4\\mapname\\q3ctf1"
                     "\\sv_maxclients\\12\\version\\Q3 1.32\\g_needpass\\1");
  CHECK(sheet.whole && sheet.rows.size() == 9);
  CHECK(sheet.rows[0].name == "map" && sheet.rows[0].value == "q3ctf1" &&
        sheet.rows[0].how == ge::server::SheetHow::admin);
  CHECK(ge::server::sheet_change_line(sheet.rows[0], "q3ctf2") == "map q3ctf2");
  const ge::server::SheetRow* type = ge::server::sheet_find(sheet, "g_gametype");
  CHECK(type != nullptr && type->value == "4" && type->group.empty());
  CHECK(ge::server::sheet_find(sheet, "timelimit")->value == "0");  // left out: no limit
  CHECK(ge::server::sheet_find(sheet, "sv_maxclients")->how == ge::server::SheetHow::fixed);
  CHECK(sheet.rows[7].name == "version" && sheet.rows[7].group == "Server");
  CHECK(sheet.rows[8].name == "g_needpass" && sheet.rows[8].value == "1");
}

TEST(a_fading_game_speed_moves_toward_its_end_by_game_time_and_stops_there) {
  using shooters_edge::net::q3_timescale_fade;
  CHECK(std::fabs(q3_timescale_fade(1.0f, 0.2f, 0.5f, 0.5) - 0.75f) < 1e-6f);
  CHECK(q3_timescale_fade(0.3f, 0.2f, 0.5f, 1.0) == 0.2f);  // never past the end
  CHECK(std::fabs(q3_timescale_fade(0.2f, 1.0f, 2.0f, 0.1) - 0.4f) < 1e-6f);
  CHECK(q3_timescale_fade(0.9f, 1.0f, 2.0f, 1.0) == 1.0f);
}
