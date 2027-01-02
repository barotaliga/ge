// The window joined to a Quake III Arena server, in play: a worn weapon's clock predicted; a shot
// takes its round at once; a lift carries the run ahead; a recording begun while joined; packs
// lacking told, fetched and kept; the user info listed; a join asked before the game opened; the
// connection's words.
//
// ge:summary Tests: the window on a Quake III Arena server in play: weapon clocks, lifts, packs,
// ge:summary user info
// ge:keywords test q3 remote weapon-clock lift recording download pack userinfo connect-words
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
#include "shooters_edge/server/game_module.hpp"
#include "temp_dir.hpp"
#include "vfs/search.hpp"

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
  fs::path window_base;     // the window's own install when it is not the server's
  std::string window_game;  // the game folder the window opens ("" the install alone)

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
    CHECK_MSG(gc::content::open_game_dir((window_base.empty() ? base : window_base).string(),
                                         window_game, files, why, *gc::content::find_profile("q3")),
              why);
    remote.game = [] { return net_module("q3"); };
    if (with_packs) remote.packs_from = &files.vfs;
    if (with_packs) remote.pure_files = &files.pure;
    JoinConfig cfg;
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

// A floor with a teleporter ahead of the spawn, its exit far to the side and looking +y.
std::vector<uint8_t> teleporter_bsp() {
  br::BrushWorld world;
  const float lo[3] = {-1024, -1024, -64}, hi[3] = {1024, 1024, 0};
  world.models.push_back({br::box_brush(lo, hi)});
  const float pad_lo[3] = {200, -96, 0}, pad_hi[3] = {232, 96, 96};
  world.models.push_back({br::box_brush(pad_lo, pad_hi)});
  world.entities.resize(3);
  world.entities[0].pairs = {{"classname", "info_player_deathmatch"}, {"origin", "0 0 32"}};
  world.entities[1].pairs = {{"classname", "trigger_teleport"}, {"model", "*1"}, {"target", "far"}};
  world.entities[2].pairs = {{"classname", "misc_teleporter_dest"},
                             {"targetname", "far"},
                             {"origin", "-500 -500 32"},
                             {"angle", "90"}};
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

// A pack beside the game's own on the server, holding a level the window's install lacks.
std::vector<uint8_t> yard_pack() { return stored_zip({{"maps/yard.bsp", floor_bsp()}}); }

}  // namespace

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

// Walked into looking steeply down (or up), a teleporter leaves the mouse its whole range: as far
// as the move lets a view look each way, the first count back shows, and he fires where he looks.
TEST(the_mouse_keeps_its_range_through_a_teleporter_of_the_games_own_server) {
  const fs::path base = game_folder("ge_q3_remote_teleporter");
  write_pack(base / "baseq3" / "tele.pk3", stored_zip({{"maps/tele.bsp", teleporter_bsp()}}));
  for (const double way : {1.0, -1.0}) {
    Session s;
    s.map = "tele";
    if (!s.open(base, true)) return;
    s.run(2);
    br::Map map;
    std::string error;
    CHECK_MSG(br::read_bsp(teleporter_bsp(), &map, &error), error);
    net_module("q3")->remote_world(s.remote, &map);
    s.run(2);
    shooters_edge::client::ControlSettings feel;
    feel.m_pitch = 0.022f;
    feel.sensitivity = 1;
    shooters_edge::client::Moves keys;
    const auto steps = [&](int n, double degrees_down) {
      for (int i = 0; i < n; i++) {
        ge::input::InputState in;
        in.mouse.dy = degrees_down / n / 0.022;
        remote_hands(s.remote, keys, in, feel, 0.01);
        s.run(0.01);
      }
    };
    const auto pitch = [&s] { return std::remainder(double(s.remote.demo.state.angles.x), 360.0); };
    steps(50, 80 * way);
    CHECK_MSG(std::abs(pitch() - 80 * way) < 0.1, std::to_string(pitch()));
    keys.forward = true;
    for (int i = 0; i < 300 && s.remote.demo.state.eye.x > -100; i++) steps(1, 0);
    keys.forward = false;
    steps(30, 0);
    CHECK_MSG(s.remote.demo.state.eye.x < -100, "he never reached the exit");
    CHECK_MSG(std::abs(pitch()) < 0.1, "came out at pitch " + std::to_string(pitch()));
    for (const double side : {1.0, -1.0}) {
      steps(60, side * 200);
      CHECK_MSG(std::abs(pitch() - 87.89 * side) < 0.1, "reached " + std::to_string(pitch()));
      steps(1, -2 * side);
      CHECK_MSG(std::abs(pitch() - 85.89 * side) < 0.1, "came back to " + std::to_string(pitch()));
      steps(20, 0);
      const float fires = q3_remote(s.remote).join->end.stream.newest.player.view_angles[0];
      CHECK_MSG(std::abs(std::remainder(fires - pitch(), 360.0)) < 0.1,
                "fires at pitch " + std::to_string(fires));
    }
    remote_disconnect(s.remote);
    s.run(1);
  }
  ge::test::clear_dir(base);
}

// Stood somewhere with a speed of his own (a play-back's start), a player is not moved by the
// commands he sent before: they were made for where he was.
TEST(a_player_stood_somewhere_is_not_moved_by_what_he_sent_before) {
  Session s;
  if (!s.open(game_folder("ge_q3_remote_stood"), true)) return;
  s.run(2);
  s.remote.hands.side = 320;  // on their way: a step to the right, every frame
  s.run(0.1);
  shooters_edge::server::PlayerPlace was, to, now;
  const NetModule& m = *net_module("q3");
  const auto coming = [&s] {
    return q3_remote(s.remote).move_time >
           q3_dedicated_serve(s.server.state).game->clients[0].ps.command_time;
  };
  for (int i = 0; i < 40 && !coming(); i++) s.run(0.001);
  CHECK(coming());
  CHECK(m.served_player(s.remote, s.server.state, was));
  to = was;
  to.view = to.velocity = {};
  CHECK(m.serve_player_at(s.remote, s.server.state, to));
  s.remote.hands.side = 0;  // he lets go; what he sent with the key held arrives now
  s.run(0.1);
  CHECK(m.served_player(s.remote, s.server.state, now));
  CHECK_MSG(std::abs(now.velocity.y) < 0.01f && std::abs(now.origin.y - to.origin.y) < 0.01f,
            std::to_string(now.velocity.y) + " " + std::to_string(now.origin.y - to.origin.y));
  s.remote.hands.forward = 320;  // and his next ones move him on from there
  s.run(0.2);
  CHECK(m.served_player(s.remote, s.server.state, now) && now.origin.x > to.origin.x + 1);
  remote_disconnect(s.remote);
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
  CHECK(s.remote.file.level.size() < size_t{65536});
  remote_disconnect(s.remote);
  ge::test::clear_dir(dir);
}

// A server moving players on its own clock is warned of as `record` begins; a recording the
// single-player menu began draws no RECORDING line and takes no second `record`.
TEST(a_recording_warns_of_an_unsynchronized_server_and_a_single_player_one_stays_quiet) {
  const fs::path dir = fs::temp_directory_path() / "ge_q3_remote_record_sp";
  ge::test::clear_dir(dir);
  fs::create_directories(dir);
  for (const bool synchronous : {false, true}) {
    Session s;
    s.synchronous = synchronous;
    if (!s.open(game_folder("ge_q3_remote_rec_sp"), true)) return;
    s.run(2);
    const std::string warn = net_module("q3")->record_warning(s.remote);
    CHECK_MSG(warn.empty() == synchronous, warn);
    if (!synchronous) CHECK(warn.find("g_synchronousClients 1") != std::string::npos);
    ge::console::Console con{false};
    add_match_record_commands(con, s.remote);
    // The hosted single-player menu makes it, as the cgame registers it.
    con.cvars().set("ui_recordSPDemo", synchronous ? "1" : "0", ge::console::Source::local, true);
    std::string error;
    CHECK_MSG(s.remote.joined_record.open(dir / "sp.dm_68", error), error);
    CHECK(s.remote.joined_record.quiet() == synchronous);
    remote_record_close(s.remote, con, 0);
    CHECK(!s.remote.joined_record.quiet());
    remote_disconnect(s.remote);
  }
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

TEST(a_join_asked_while_the_games_files_are_copied_in_waits_for_them) {
  ge::console::Console con{false};
  Remote r;
  add_remote_commands(con, r);
  r.files_coming = true;
  con.execute("connect 127.0.0.1:27977");
  con.execute("connect 127.0.0.1");  // the last one asked for is joined
  remote_queue_frame(r, con);
  CHECK(!r.active && r.ask_again == "connect 127.0.0.1");
  remote_leave_game(r, false);  // the game opens, its files in place: the join is kept
  r.game = [] { return net_module("q3"); };
  r.files_coming = false;
  remote_queue_frame(r, con);
  CHECK(r.active && r.joined == net_module("q3") && r.ask_again.empty());
  CHECK_MSG(r.server_name == "127.0.0.1:27960", r.server_name);
  con.execute("disconnect");
  r.files_coming = true;
  con.execute("observe 127.0.0.1");
  con.execute("disconnect");  // thought better of while it waits
  r.files_coming = false;
  remote_queue_frame(r, con);
  CHECK(!r.active);
}

#if SE_BUILT_Q1  // joins Quake
TEST(a_join_asked_before_the_game_opened_is_asked_again_in_the_games_own) {
  ge::console::Console con{false};
  Remote r;
  add_remote_commands(con, r);
  const auto open_game = [&](const char* id) {
    remote_leave_game(r, r.game != nullptr);
    r.game = [id] { return net_module(id); };
    remote_queue_frame(r, con);
  };
  con.execute("connect 127.0.0.1");  // no game of its own yet: the first game's protocol and port
  CHECK(r.active && r.joined == net_module("q1") && r.server_name == "127.0.0.1:27500");
  remote_queue_frame(r, con);
  CHECK(r.active && r.joined == net_module("q1"));  // no game opened still: the join goes on
  open_game("q3");
  CHECK(r.active && r.joined == net_module("q3"));
  CHECK_MSG(r.server_name == "127.0.0.1:27960", r.server_name);
  open_game("q1");  // another game loaded over it: the server left with the game, not joined again
  CHECK(!r.active);

  // The game opened is the one it was asked in, whose server may have answered: joined all the
  // same.
  r.game = nullptr;
  con.execute("connect 127.0.0.1");
  open_game("q1");
  CHECK(r.active && r.joined == net_module("q1") && r.server_name == "127.0.0.1:27500");
  remote_disconnect(r);
  // Given up before the game opened: asked again all the same. Left by hand: not.
  r.game = nullptr;
  con.execute("connect 127.0.0.1");
  remote_disconnect(r);
  open_game("q3");
  CHECK(r.active && r.joined == net_module("q3"));
  con.execute("disconnect");
  r.game = nullptr;
  open_game("q1");
  CHECK(!r.active);
  // A broadcast asked for is watched again.
  r.game = nullptr;
  con.execute("watch 127.0.0.1:28000");
  CHECK(r.active && r.watch);
  open_game("q1");
  CHECK(r.active && r.watch && r.server_name == "127.0.0.1:28000");
}
#endif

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

TEST(a_map_played_out_of_its_pack_is_fetched_whole_and_kept_beside_it) {
  const fs::path there = game_folder("ge_q3_remote_map_pack_sv");
  const fs::path here = game_folder("ge_q3_remote_map_pack_cl");
  // The server reads the level out of its map pack: no pack it mounts holds the map.
  const std::vector<uint8_t> yard = yard_pack();
  fs::create_directories(there / "baseq3" / "maps");
  write_pack(there / "baseq3" / "maps" / "yard.pk3", yard);
  const auto join = [&](Session& s) {
    s.map = "yard";
    s.sends_files = true;
    s.window_base = here;
    s.window_game = "baseq3";  // as the window opens it: a pack written beside a map is found
    s.remote.keep_pack = [&s](const std::string& name, std::span<const uint8_t> bytes,
                              std::string& why) {
      return keep_fetched_pack(s.files, name, bytes, why);
    };
    return s.open(there, true);
  };
  const auto said = [](const Session& s, std::string_view part) {
    return std::any_of(s.said.begin(), s.said.end(), [part](const std::string& line) {
      return line.find(part) != std::string::npos;
    });
  };
  {
    Session s;
    if (!join(s)) return;
    s.run(8);
    CHECK_MSG(s.remote.active, s.remote.why);
    // Fetched under its alias, kept beside the map: not a pack of the game folder's top.
    CHECK(said(s, "Fetching baseq3/maps-yard.pk3") && said(s, "Fetched baseq3/maps-yard.pk3"));
    CHECK(q3_dedicated_serve(s.server.state).host.end.packs_sent == 1);
    CHECK(!fs::exists(here / "baseq3" / "maps-yard.pk3"));
    std::ifstream kept(here / "baseq3" / "maps" / "yard.pk3", std::ios::binary);
    const std::vector<uint8_t> on_disk((std::istreambuf_iterator<char>(kept)),
                                       std::istreambuf_iterator<char>());
    CHECK(on_disk == yard);
    CHECK(ge::vfs::find(s.files.vfs, "maps/yard.bsp") == nullptr);  // opened with its map alone
    std::vector<uint8_t> store;
    CHECK(gc::content::find_file(s.files, "maps/yard.bsp", store).size() == floor_bsp().size());
    CHECK_MSG(s.new_levels == 1, std::to_string(s.new_levels) + " levels");
    remote_disconnect(s.remote);
  }
  {
    // Joined again, the pack beside the map is the window's own: nothing is fetched.
    Session s;
    if (!join(s)) return;
    s.run(6);
    CHECK_MSG(s.remote.active, s.remote.why);
    CHECK(!said(s, "Fetching") && q3_dedicated_serve(s.server.state).host.end.packs_sent == 0);
    remote_disconnect(s.remote);
  }
  ge::test::clear_dir(there);
  ge::test::clear_dir(here);
}
