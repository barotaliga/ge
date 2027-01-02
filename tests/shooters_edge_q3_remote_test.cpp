// The window's join to a Quake III Arena server through the game's module: it joins, plays,
// talks and leaves; between two snapshots it draws what moved; with the level loaded its own
// moves run ahead of the server, and what the run ahead did is heard once.
//
// ge:summary Tests of the window's join to a Quake III Arena server: join, snapshots, the run ahead
// ge:keywords test q3 remote join snapshot interpolation run-ahead predict
// ge:skill net shooter

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <span>
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "hops/forward/forward.hpp"
#include "hud/net_graph.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/games/q3/client/q3_cvars.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"
#include "shooters_edge/games/q3/net/q3_remote_words.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_server_sheet.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/net/match_record.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/net/remote_sheet.hpp"
#include "shooters_edge/net/window_words.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "temp_dir.hpp"

namespace {

using namespace shooters_edge::net;

namespace fs = std::filesystem;

namespace gn = ge::net;

namespace gs = ge::server;

namespace gc = ge::classic;

namespace br = ge::bsp;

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

  bool spectator = false;    // joins to watch
  Remote* beside = nullptr;  // another player's, stepped with this one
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
    JoinConfig cfg;
    cfg.name = "Windower";
    cfg.spectator = spectator;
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
      if (beside != nullptr) {
        std::vector<std::string> heard;
        remote_step(*beside, double(server.now_us - before) * 1e-6, heard);
      }
      if (!remote.active) continue;
      last = remote_step(remote, double(server.now_us - before) * 1e-6, said);
      if (last == RemoteStep::new_level) new_levels++;
      double share = -1;
      const std::string foot =
          remote.active ? gen3_remote_foot(q3_remote(remote), q3_remote(remote).join.get(), share)
                        : "";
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

// The fire button held for half a second: how many steps the drawn round count stood ahead of
// the newest snapshot's (the round a shot takes gone before the server tells of it), and how
// many rounds the drawn count lost in all.
struct Fired {
  int ahead = 0, behind = 0, spent = 0;
  int most_ahead = 0;  // the most rounds the drawn count was under the server's
};

[[maybe_unused]] Fired half_a_second_of_fire(Session& s) {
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

}  // namespace

TEST(a_game_the_window_hosts_itself_shows_the_player_s_own_pictures) {
  Session s;
  s.remote.hosted_here = [] { return true; };
  if (!s.open(game_folder("ge_q3_remote_own"), true)) return;
  CHECK(q3_dedicated_serve(s.server.state).host.end.packs.pure);
  s.run(3);
  CHECK(joined_end(s.remote) != nullptr && joined_end(s.remote)->stage == ClientStage::active);
  CHECK(!s.files.pure);
}

// A mod's server may ask, seconds after the player enters, for what only the mod's own program
// tells it: a window loads the level off the snapshot made while he stays out, and enters once it
// has drawn it.
TEST(a_window_enters_a_level_once_it_has_drawn_it) {
  Session s;
  s.remote.enters_loaded = true;
  if (!s.open(game_folder("ge_q3_remote_loads"), true)) return;
  const auto slot = [&] { return q3_dedicated_serve(s.server.state).host.end.slots[0].state; };
  s.run(4);
  CHECK(s.new_levels == 1 && s.remote.demo.state.map == "hall");  // the level to load is told
  CHECK(slot() == Q3SlotState::primed);
  CHECK(joined_end(s.remote)->stage != ClientStage::active);
  s.remote.drawn_level = s.remote.demo.state.levels;
  s.run(1);
  CHECK(slot() == Q3SlotState::active);
  CHECK(joined_end(s.remote)->stage == ClientStage::active);
  CHECK(s.new_levels == 1 && s.remote.demo.state.stats[shooters_edge::client::kStatHealth] > 0);
}

// One that never draws it (a window out of sight) is not kept out for good.
TEST(a_window_that_draws_no_level_enters_after_a_while) {
  Session s;
  s.remote.enters_loaded = true;
  if (!s.open(game_folder("ge_q3_remote_undrawn"), true)) return;
  s.run(23);
  CHECK(joined_end(s.remote)->stage == ClientStage::active);
}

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
  CHECK_MSG(ge::gen3::info_get(serve.game->user_info[0], "name") == "Windowed",
            serve.game->user_info[0]);
  CHECK(ge::gen3::info_get(serve.game->user_info[0], "snaps") == "40");  // the rest as it was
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
  for (const auto& [key, value] : mine) CHECK_MSG(ge::gen3::info_get(told, key) == value, key);
  CHECK_MSG(ge::gen3::info_get(told, "cg_mymod") == "7", told);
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

#if SE_REMIX_Q1_Q3
// Another game's physics under the players (`sv_physics q1`, classic remix's `cr_physics`): the
// match served takes it with the next map and tells the window, which runs ahead by it. Quake's
// ground brakes at 4 where the game's own brakes at 6, so a run let go slides on for longer.
TEST(the_match_served_moves_the_players_by_another_games_physics_and_the_window_foresees_it) {
  const auto pace_after_letting_go = [](const char* physics) {
    Session s;
    const std::string folder = "ge_q3_remote_physics_" + std::string(physics);
    if (!s.open(game_folder(folder.c_str(), true), true)) return -1.0;
    CHECK(q3_dedicated_game().console(
        s.server.state,
        std::string("map hall sv_physics \"") + physics + "\" sv_body \"" + physics + "\""));
    s.run(3);
    Q3Remote& q = q3_remote(s.remote);
    CHECK(q.join != nullptr);
    if (!q.join) return -1.0;
    br::Map map;
    std::string error;
    CHECK_MSG(br::read_bsp(floor_bsp(), &map, &error), error);
    net_module("q3")->remote_world(s.remote, &map);
    const bool worn = *physics != '\0';
    CHECK((q.predict.collision != nullptr) == worn && (q.predict.body != nullptr) == worn);
    CHECK(q.predict.feel.friction == (worn ? 4 : 6));
    s.run(1);
    s.remote.hands.forward = 320;
    s.run(1);
    s.remote.hands.forward = 0;
    s.run(0.2);
    const auto& v = q.predict.state.velocity;
    CHECK_MSG(q.predict.misses == 0, std::to_string(q.predict.worst_miss));
    return std::hypot(double(v[0]), double(v[1]));
  };
  const double own = pace_after_letting_go(""), quake = pace_after_letting_go("q1");
  CHECK_MSG(own >= 0 && quake > own + 30, std::to_string(own) + " " + std::to_string(quake));
}

// The same changed while the match runs: the server's players move by it at once, the window is
// told and goes on foreseeing them without a miss, and the empty name gives the game's own back.
TEST(another_games_physics_taken_during_a_match_is_foreseen_too) {
  Session s;
  if (!s.open(game_folder("ge_q3_remote_physics_live", true), true)) return;
  s.run(3);
  Q3Remote& q = q3_remote(s.remote);
  CHECK(q.join != nullptr);
  if (!q.join) return;
  br::Map map;
  std::string error;
  CHECK_MSG(br::read_bsp(floor_bsp(), &map, &error), error);
  net_module("q3")->remote_world(s.remote, &map);
  s.run(1);
  CHECK(q.predict.collision == nullptr);
  for (const char* physics : {"q1", ""}) {
    CHECK(q3_dedicated_game().console(s.server.state,
                                      std::string("set sv_physics \"") + physics + "\""));
    s.run(1);
    const bool worn = *physics != '\0';
    CHECK((q.predict.collision != nullptr) == worn);
    CHECK(q.predict.feel.friction == (worn ? 4 : 6));
    const auto misses = q.predict.misses;  // the change itself may cost one
    s.remote.hands.forward = 320;
    s.run(1);
    s.remote.hands.forward = 0;
    s.run(1);
    CHECK(s.remote.predicted);
    CHECK_MSG(q.predict.misses == misses, std::to_string(q.predict.worst_miss));
  }
}
#endif

#if SE_BUILT_Q1  // Quake's weapons worn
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
#endif

TEST(a_spectator_just_joined_sees_through_the_player_s_eyes) {
  Session s;
  s.spectator = true;
  if (!s.open(game_folder("ge_q3_first_follow", true), true)) return;
  s.run(3);
  const auto own = q3_remote(s.remote).join->end.stream.newest.player.client;
  CHECK(joined_end(s.remote) != nullptr && joined_end(s.remote)->stage == ClientStage::active);
  // Nobody to follow yet: he flies, and nothing is asked of the server.
  CHECK(s.remote.first_follow.on && s.remote.first_follow.asks == 0);

  // A player joins, and the spectator is behind his eyes with no key pressed.
  gn::Transport port;
  gn::open_sim_transport(port, s.net, gn::sim_address(2, kPortQ3));
  Remote player;
  player.game = [] { return net_module("q3"); };
  player.packs_from = &s.files.vfs;
  player.pure_files = &s.files.pure;
  JoinConfig cfg;
  cfg.name = "Runner";
  remote_start(player, port, gn::sim_address(0, kPortQ3), cfg);
  s.beside = &player;
  s.run(6);
  const auto& seen = q3_remote(s.remote).join->end.stream.newest.player;
  const auto& runs = q3_remote(player).join->end.stream.newest.player;
  CHECK_MSG(seen.client == runs.client && seen.client != own, std::to_string(seen.client));
  CHECK(!s.remote.first_follow.on);

  // Followed as he walks.
  player.hands.forward = 320;
  s.run(1);
  CHECK(std::abs(seen.origin[0] - runs.origin[0]) + std::abs(seen.origin[1] - runs.origin[1]) < 40);
}
