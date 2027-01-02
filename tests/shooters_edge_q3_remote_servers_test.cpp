// The window and Quake III Arena's servers: a server looked for from the console and a master's
// list counted; the moves' buttons; the server words; packet rate and time nudge; downloads off;
// a server that sends no files; packs the server keeps; forwarders; the server info's order; a
// fading game speed.
//
// ge:summary Tests: the window and Quake III Arena's servers: lookups, masters, downloads off,
// ge:summary forwarders
// ge:keywords test q3 remote server-list master buttons cl_maxpackets downloads forwarder
// ge:keywords serverinfo timescale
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
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/gen3_spellings.hpp"
#include "shooters_edge/games/q3/client/q3_cvars.hpp"
#include "shooters_edge/games/q3/client/q3_demo_dm68.hpp"
#include "shooters_edge/games/q3/client/q3_demo_play.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_remote.hpp"
#include "shooters_edge/games/q3/net/q3_remote_words.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_server_sheet.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/net/gen3_remote.hpp"
#include "shooters_edge/net/match_record.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/net/remote_sheet.hpp"
#include "shooters_edge/net/window_words.hpp"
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

void write_pack(const fs::path& at, const std::vector<uint8_t>& bytes) {
  std::ofstream(at, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

// A pack beside the game's own on the server, holding a level the window's install lacks.
std::vector<uint8_t> yard_pack() { return stored_zip({{"maps/yard.bsp", floor_bsp()}}); }

}  // namespace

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
  CHECK_MSG(ge::gen3::info_get(serve.game->user_info[0], "cl_anonymous") == "1",
            serve.game->user_info[0]);
  // Nothing held: no bits.
  CHECK_MSG(sent() == 0, std::to_string(sent()));
  // A numbered button pressed and let go between two moves still reaches the next one.
  ge::console::Console keys;
  for (const int n : {3, 7, 11})
    ge::classic::add_gen3_button(keys, "b" + std::to_string(n), n, "A button");
  keys.execute("+b7; -b7\n");
  s.run(0.05);
  CHECK(ge::classic::take_gen3_buttons() == 0);    // taken by a move
  CHECK_MSG(sent() == 0, std::to_string(sent()));  // and the moves after it have it no more
  keys.execute("+b3\n");                           // the gesture, held
  s.run(0.05);
  CHECK_MSG(sent() == (gc::kQ3ButtonGesture | gc::kQ3ButtonAny), std::to_string(sent()));
  keys.execute("-b3\n");
  // Walking: the walk's bit, a key at half the run, and no "any key" for the walk alone.
  s.remote.walking = true;
  s.run(0.05);
  CHECK_MSG(sent() == gc::kQ3ButtonWalking, std::to_string(sent()));
  s.remote.hands.forward = 320;
  s.run(0.05);
  CHECK(serve.game->last_cmd[0].forward_move == 64);
  // A key held for a part of the frame asks for that part, running and walking, whatever speeds
  // the other games' settings name.
  shooters_edge::client::ControlSettings keys_held;
  keys_held.whole_key = kQ3WholeKey;
  keys_held.forward_speed = 200;
  const auto asks = [&](float part, bool walks) {
    ge::shooter::Moves m;
    m.forward = true;
    m.part.forward = part;
    m.speed = walks;  // cl_run is on: the key walks
    remote_hands(s.remote, m, {}, keys_held, 0.01);
    s.run(0.05);
    return int(serve.game->last_cmd[0].forward_move);
  };
  CHECK(asks(1, false) == 127 && asks(0.5f, false) == 64 && asks(0.25f, false) == 32);
  CHECK(asks(1, true) == 64 && asks(0.5f, true) == 32);
  s.remote.hands.forward = 0;
  s.remote.walking = false;
  // The console up: the talk button, and no "any key" though a button is held.
  s.remote.keys_caught = true;
  keys.execute("+b11\n");
  s.run(0.05);
  CHECK_MSG(sent() == ((1 << 11) | gc::kQ3ButtonTalk), std::to_string(sent()));
  keys.execute("-b11\n");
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
  // A line as the console runs it, what it put in its place run before the next.
  const auto typed = [&](const std::string& line) {
    const bool taken = q3_own_server_line(r, line);
    con.run();
    return taken;
  };
  CHECK(!typed("addbot sarge 4"));  // another server's: a player's line
  r.own_server = true;
  CHECK(typed("addbot sarge 4 red"));
  CHECK(typed("botlist"));
  // The match's settings and its restart are the host's to type as well.
  CHECK(typed("timelimit 7"));
  CHECK(typed("g_gravity"));
  CHECK(typed("map_restart"));
  CHECK(!typed("say hello"));
  CHECK(!typed("addbotx"));
  CHECK(ran == std::vector<std::string>(
                   {"addbot sarge 4 red", "botlist", "timelimit 7", "g_gravity", "map_restart"}));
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

// The server's words to the handshake reach the player while the window goes on asking, each once.
TEST(a_server_that_lets_nobody_in_is_heard_while_it_is_asked) {
  Session s;
  if (!s.open(game_folder("ge_q3_remote_password"), true)) return;
  CHECK(q3_dedicated_game().console(s.server.state, "g_password sesame"));
  s.run(12);
  CHECK(s.remote.active && s.new_levels == 0);
  const auto told = std::count_if(s.said.begin(), s.said.end(), [](const std::string& line) {
    return line.find(" answers: ") != std::string::npos;
  });
  CHECK_MSG(told == 1, std::to_string(told));
  shooters_edge::client::JoinShown shown;
  CHECK(s.remote.join_shown && s.remote.join_shown(shown) && !shown.answer.empty());
  remote_disconnect(s.remote);

  // A server that says nothing: told once.
  Session quiet;
  quiet.hops = false;
  if (!quiet.open(game_folder("ge_q3_remote_silent"), true)) return;
  std::vector<std::string> said;
  remote_start(quiet.remote, quiet.mine, gn::sim_address(7, kPortQ3), JoinConfig{});
  for (int i = 0; i < 2500; i++) (void)remote_step(quiet.remote, 0.01, said);
  CHECK(std::count_if(said.begin(), said.end(), [](const std::string& line) {
          return line.find("has not answered yet") != std::string::npos;
        }) == 1);
  remote_disconnect(quiet.remote);
}

// The reason as a player reads it: a game module starts its own with a colon and colours it.
TEST(a_servers_reason_is_told_without_its_colon_and_colour_marks) {
  namespace d = shooters_edge::net::gen3_remote_detail;
  CHECK(d::reason_words(": ^3Missing OSP client cgame") == "Missing OSP client cgame");
  CHECK(d::reason_words("Server is full.\n") == "Server is full.");
  CHECK(d::reason_words("was kicked\nby ^1Red: bye") == "was kicked by Red: bye");
  CHECK(d::reason_words("^7 \n").empty());
}

// A server that checks packs hears the window's proof after what it lacks has come, not before:
// the client's game itself is in the pack being fetched, so a proof sent first puts the player out.
TEST(a_checking_servers_own_program_is_fetched_before_the_window_proves_its_packs) {
  const fs::path there = game_folder("ge_q3_remote_late_sv", true);
  const fs::path here = game_folder("ge_q3_remote_late_cl", true);
  std::vector<uint8_t> filler(size_t(64) * 1024);  // some seconds of blocks, not one
  for (size_t i = 0; i < filler.size(); i++) filler[i] = uint8_t(i * 31);
  write_pack(there / "baseq3" / "zz-game.pk3", stored_zip({{"vm/cgame.qvm", text("the newer game")},
                                                           {"vm/ui.qvm", text("the newer menus")},
                                                           {"filler.bin", filler}}));
  for (const bool fetches : {true, false}) {
    Session s;
    s.window_base = here;
    s.sends_files = true;
    s.remote.setting = [&](const std::string& name) {
      return name == "cl_allowdownload" ? std::string(fetches ? "1" : "0") : std::string();
    };
    s.remote.keep_pack = [&](const std::string& name, std::span<const uint8_t> bytes,
                             std::string& why) {
      return keep_fetched_pack(s.files, name, bytes, why);
    };
    fs::remove(here / "baseq3" / "zz-game.pk3");
    if (!s.open(there, true)) return;
    s.run(10);
    CHECK_MSG(s.remote.active == fetches, s.remote.why);
    CHECK(q3_dedicated_serve(s.server.state).host.end.unpure == (fetches ? 0 : 1));
    CHECK(fs::exists(here / "baseq3" / "zz-game.pk3") == fetches);
    if (!fetches)
      CHECK_MSG(s.remote.why.find("wants baseq3/zz-game.pk3") != std::string::npos &&
                    s.remote.why.find("Set cl_allowdownload to 1") != std::string::npos,
                s.remote.why);
    remote_disconnect(s.remote);
  }
  ge::test::clear_dir(there);
  ge::test::clear_dir(here);
}

// Put out for one of the game's own packs, which no server sends: named, with where it is from.
TEST(a_player_without_the_games_last_update_is_told_to_install_it) {
  const fs::path there = game_folder("ge_q3_remote_update_sv", true);
  const fs::path here = game_folder("ge_q3_remote_update_cl", true);
  write_pack(there / "baseq3" / "pak8.pk3", stored_zip({{"vm/cgame.qvm", text("the updated game")},
                                                        {"vm/ui.qvm", text("the updated menus")}}));
  Session s;
  s.window_base = here;
  if (!s.open(there, true)) return;
  s.run(5);
  CHECK(!s.remote.active);
  CHECK_MSG(s.remote.why.find("wants baseq3/pak8.pk3") != std::string::npos &&
                s.remote.why.find("last update (1.32)") != std::string::npos,
            s.remote.why);
  ge::test::clear_dir(there);
  ge::test::clear_dir(here);
}

// A mod's pack has no folder in a game started without the mod: not fetched, and the player told
// how to start it.
TEST(a_mods_pack_is_not_fetched_into_a_game_without_the_mod) {
  const fs::path here = game_folder("ge_q3_remote_mod_cl");
  gc::content::SearchPath files;
  std::string why;
  CHECK_MSG(
      gc::content::open_game_dir(here.string(), "", files, why, *gc::content::find_profile("q3")),
      why);
  Remote r;
  r.packs_from = &files.vfs;
  const std::string system =
      "\\sv_pure\\1\\sv_referencedPaks\\77\\sv_referencedPakNames\\arena9/zz-mod\\fs_game\\arena9";
  const std::string words =
      gen3_unproved_words(kQ3PackGame, r, system, "hall", "Unpure client detected.");
  CHECK_MSG(words.find("plays the mod arena9") != std::string::npos &&
                words.find("MODS") != std::string::npos,
            words);
  CHECK(gen3_unproved_words(kQ3PackGame, r, system, "hall", "Server is full.").empty());
  CHECK(gen3_remote_detail::folder_open(r, "baseq3/x.pk3") &&
        !gen3_remote_detail::folder_open(r, "arena9/zz-mod.pk3"));
  ge::test::clear_dir(here);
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

// A pack of the player's own beside the game's, with files over the game's: neither proved nor read
// while the server checks packs, read again once it is left.
TEST(a_spare_pack_of_the_players_own_puts_nobody_out) {
  const fs::path there = game_folder("ge_q3_remote_spare_sv", true);
  const fs::path here = game_folder("ge_q3_remote_spare_cl", true);
  write_pack(here / "baseq3" / "zz-mine.pk3",
             stored_zip({{"notes.txt", text("mine")}, {"vm/ui.qvm", text("my own menus")}}));
  Session s;
  s.window_base = here;
  s.remote.shut_packs = [&s](const std::vector<bool>& shut) {
    ge::vfs::shut_sources(&s.files.vfs, shut);
  };
  if (!s.open(there, true)) return;
  const auto reads = [&s](std::string_view name) {
    std::vector<uint8_t> store;
    const auto got = gc::content::find_file(s.files, name, store);
    return std::string(got.begin(), got.end());
  };
  CHECK(reads("notes.txt") == "mine");
  s.run(5);
  CHECK_MSG(s.remote.active, s.remote.why);
  CHECK(s.new_levels == 1 && s.frames > 20);
  CHECK(q3_dedicated_serve(s.server.state).host.end.unpure == 0);
  CHECK(reads("notes.txt").empty() && reads("vm/ui.qvm") == "the menus");
  remote_disconnect(s.remote);
  CHECK(reads("notes.txt") == "mine" && reads("vm/ui.qvm") == "my own menus");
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

// A game with two programs says which one a join is of: the window's packs are that one's before
// the server hears of them, so a server that checks packs lets it in, and they are asked for once.
TEST(the_joins_program_is_mounted_before_the_server_hears_of_the_packs) {
  const fs::path base = game_folder("ge_q3_remote_program");
  // What the window holds as it joins: the other program's packs, which this server refuses.
  const fs::path other = fs::temp_directory_path() / "ge_q3_remote_program_other";
  ge::test::clear_dir(other);
  fs::create_directories(other / "baseq3");
  write_pack(other / "baseq3" / "pak0.pk3",
             stored_zip({{"vm/cgame.qvm", text("the other program")}, {"vm/ui.qvm", text("m")}}));
  for (const bool says : {false, true}) {
    Session s;
    s.window_base = other;
    if (!s.open(base, true)) return;
    NetModule two = *net_module("q3");
    two.remote_multiplayer = [](const Remote&) { return true; };
    if (says) s.remote.joined = &two;
    int asked = 0, mounted = 0;
    s.remote.mount_program = [&](bool multiplayer) {
      asked++;
      if (!multiplayer || mounted > 0) return false;
      std::string why;
      mounted++;
      return gc::content::open_game_dir(base.string(), "", s.files, why,
                                        *gc::content::find_profile("q3"));
    };
    s.run(4);
    CHECK_MSG(s.remote.active == says, s.remote.why);
    CHECK(mounted == (says ? 1 : 0) && (asked > 0) == says);
    if (says && q3_remote(s.remote).join != nullptr)
      CHECK(q3_remote(s.remote).join->end.stage == Q3ClientStage::active);
    remote_disconnect(s.remote);
  }
  ge::test::clear_dir(other);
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

// Some servers send the game state twice before the first block. The pack is asked for once all the
// same: asked for twice, such a server waits for good for answers it had before it began anew.
TEST(a_game_state_told_again_leaves_the_pack_coming_down_alone) {
  const fs::path there = game_folder("ge_q3_remote_twice_sv", true);
  const fs::path here = game_folder("ge_q3_remote_twice_cl", true);
  std::vector<uint8_t> filler(size_t(64) * 1024);
  for (size_t i = 0; i < filler.size(); i++) filler[i] = uint8_t(i * 31);
  write_pack(there / "baseq3" / "zz-game.pk3", stored_zip({{"vm/cgame.qvm", text("the newer game")},
                                                           {"vm/ui.qvm", text("the newer menus")},
                                                           {"filler.bin", filler}}));
  Session s;
  s.window_base = here;
  s.sends_files = true;
  s.remote.setting = [](const std::string& name) {
    return std::string(name == "cl_allowdownload" ? "1" : "");
  };
  s.remote.keep_pack = [&](const std::string& name, std::span<const uint8_t> bytes,
                           std::string& why) {
    return keep_fetched_pack(s.files, name, bytes, why);
  };
  if (!s.open(there, true)) return;
  const auto asked = [&s] {
    return std::count_if(s.said.begin(), s.said.end(), [](const std::string& line) {
      return line.starts_with("Fetching baseq3/zz-game.pk3");
    });
  };
  for (int i = 0; i < 100 && asked() == 0; i++) s.run(0.05);
  CHECK(asked() == 1);
  // Told again before a block came, and once more with some of them in.
  const Q3Remote& q = q3_remote(s.remote);
  for (const size_t held : {size_t{0}, size_t{4096}}) {
    for (int i = 0; i < 100 && q.join != nullptr && q.join->end.fetch.bytes.size() < held; i++)
      s.run(0.05);
    CHECK(s.remote.active && q.join != nullptr && !q.fetching.empty());
    if (q.join == nullptr || q.fetching.empty()) return;
    q.join->end.events.push_back({ge::gen3::ClientEvent::Kind::game_state, {}, 0});
    const size_t before = q.join->end.fetch.bytes.size();
    s.run(0.01);
    CHECK(q.join->end.fetch.bytes.size() >= before);
  }
  s.run(10);
  CHECK_MSG(asked() == 1, std::to_string(asked()));
  CHECK_MSG(s.remote.active, s.remote.why);
  CHECK(fs::exists(here / "baseq3" / "zz-game.pk3") && s.new_levels == 1);
  remote_disconnect(s.remote);
  ge::test::clear_dir(there);
  ge::test::clear_dir(here);
}

// A server names its packs newest first, and each of them holds the game's program: whatever order
// they come in, the newest one's is run, as after the next start.
TEST(packs_fetched_newest_first_are_read_as_the_next_start_reads_them) {
  const fs::path here = game_folder("ge_q3_remote_order");
  fs::create_directories(here / "arena9");
  const auto pack = [](const std::string& word) {
    return stored_zip({{"vm/cgame.qvm", text(word)}, {word + ".cfg", text(word)}});
  };
  write_pack(here / "arena9" / "zz-b.pk3", pack("b"));
  const gc::content::Profile& q3 = *gc::content::find_profile("q3");
  gc::content::SearchPath files;
  std::string why;
  CHECK_MSG(gc::content::open_game_dir(here.string(), "arena9", files, why, q3), why);
  const auto program = [](const gc::content::SearchPath& from) {
    std::vector<uint8_t> out;
    CHECK(gc::content::mod_file(from, "vm/cgame.qvm", "baseq3", out));
    return std::string(out.begin(), out.end());
  };
  CHECK(program(files) == "b");
  for (const std::string word : {"d", "c", "a"}) {
    CHECK_MSG(keep_fetched_pack(files, "arena9/zz-" + word + ".pk3", pack(word), why), why);
    CHECK_MSG(program(files) == "d", word + " runs " + program(files));
  }
  // The base game's pack stays under the mod's, and every file is still found.
  CHECK_MSG(keep_fetched_pack(files, "baseq3/zz-z.pk3", pack("z"), why), why);
  CHECK_MSG(program(files) == "d", program(files));
  for (const std::string word : {"a", "b", "c", "d", "z"}) {
    std::vector<uint8_t> store;
    const auto found = gc::content::find_file(files, word + ".cfg", store);
    CHECK_MSG(std::string(found.begin(), found.end()) == word, word);
  }
  gc::content::SearchPath again;
  CHECK_MSG(gc::content::open_game_dir(here.string(), "arena9", again, why, q3), why);
  CHECK(again.vfs.sources.size() == files.vfs.sources.size());
  for (size_t i = 0; i < files.vfs.sources.size() && i < again.vfs.sources.size(); i++)
    CHECK_MSG(fs::path(files.vfs.sources[i].path).filename() ==
                  fs::path(again.vfs.sources[i].path).filename(),
              files.vfs.sources[i].path + " where the next start has " + again.vfs.sources[i].path);
  // What is kept apart from the install (an older pack fetched) is under its newer one too.
  fs::create_directories(here / "se" / "arena9");
  write_pack(here / "se" / "arena9" / "zz-aa.pk3", pack("aa"));
  gc::content::GameHomes homes;
  homes.homes.push_back({.install = here.string(), .keeps = (here / "se").string()});
  gc::content::set_game_homes(homes);
  CHECK_MSG(gc::content::open_game_dir(here.string(), "arena9", again, why, q3), why);
  CHECK(again.vfs.sources.size() > files.vfs.sources.size());
  CHECK_MSG(program(again) == "d", program(again));
  gc::content::set_game_homes({});
  ge::test::clear_dir(here);
}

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
