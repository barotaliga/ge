// Quake III Arena's bots on the dedicated server (games/q3/net/q3_serve_bots.hpp): `addbot` seats a
// roster bot in the served match beside a client of the network, who is told of it and sees it;
// the bot holds its slot, walks, stays through a map change, is listed by `status` and by a
// browser's status ask, and is dropped by `kick`; `bot_minplayers` fills the server around the
// client and lets the bots go again. The hall has none of the game's bot files, so its bots are
// played by a stand-in mind that walks in a wide circle.
//
// ge:summary Tests of Quake III Arena's bots on the dedicated server: addbot, kick, bot_minplayers
// ge:keywords q3 dedicated-bots addbot bot_minplayers kick status serve-bots test
// ge:skill bots net shooter
#include <filesystem>
#include <fstream>
#include <functional>

#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/games/q3/net/q3_browse.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated_internal.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_bots.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "temp_dir.hpp"

using namespace shooters_edge::net;

namespace {

namespace fs = std::filesystem;
namespace gc = ge::classic;
namespace gn = ge::net;
namespace gs = ge::server;
namespace sv = shooters_edge::server;

constexpr const char* kRoster = R"(
{ name Rook  funname "Rook"  aifile bots/rook_c.c }
{ name Gull  aifile bots/gull_c.c }
{ name Wren  aifile bots/wren_c.c }
)";

// A mind that runs on, turning slowly: the hall has no bot files for the game's own minds.
struct Circler : shooters_edge::bots::BotBrain {
  float yaw = 0;
  ge::shooter::MoveCmd think(const sv::RulesRunner&, int, int msec,
                             const ge::shooter::Vec3f*) override {
    yaw += 0.02f * float(msec);
    ge::shooter::MoveCmd c;
    c.msec = static_cast<uint8_t>(msec);
    c.angles = {0, yaw, 0};
    c.forward = 400;
    return c;
  }
};

// The recorded matches' hall as `root`'s map, beside a roster of our own.
void write_game(const fs::path& root) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(sv::q3_scenario_hall_file(bytes, &error), error);
  fs::create_directories(root / "baseq3" / "maps");
  fs::create_directories(root / "baseq3" / "scripts");
  std::ofstream(root / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  std::ofstream(root / "baseq3" / "scripts" / "bots.txt", std::ios::binary) << kRoster;
}

// A server on a simulated port with one client of the game's own protocol.
struct Table {
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port, mine;
  gs::Server server;
  std::unique_ptr<Q3Join> join = std::make_unique<Q3Join>();
  int32_t next_move = 0, snapshot_ms = 0;
  std::string printed;
  std::function<void()> each;  // after every server frame (unset: nothing)

  bool open(const gs::ServerConfig& c) {
    gn::open_sim_transport(port, net, gn::sim_address(0, kPortQ3));
    gn::open_sim_transport(mine, net, gn::sim_address(1, kPortQ3));
    std::string error;
    const bool ok = gs::server_open(server, q3_dedicated_game(), c, &port, nullptr, error);
    CHECK_MSG(ok, error);
    if (ok && server.state != nullptr)
      detail::q3_dedicated::of(server.state).bots.seats.stand_in = [](const sv::RulesRunner&, int) {
        return std::make_unique<Circler>();
      };
    return ok && server.state != nullptr;
  }
  void connect() {
    Q3ClientConfig cc;
    cc.info = "\\name\\Walker\\rate\\25000\\snaps\\20";
    cc.packs = serve().host.end.packs;
    q3_join_start(*join, mine, cc, gn::sim_address(0, kPortQ3), false, 7, server.now_us);
  }
  void run(double seconds) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      const int32_t now = int32_t(server.now_us / 1000);
      gn::sim_advance(net, server.now_us);
      q3_join_frame(*join, server.now_us);
      for (const Q3ClientEvent& e : join->end.events)
        if (e.kind == Q3ClientEvent::Kind::snapshot) snapshot_ms = now;
      join->end.events.clear();
      if (join->end.stage >= Q3ClientStage::primed && now >= next_move) {
        next_move = now + 10;
        q3_client_move(join->end, q3_scripted_move(join->end, 0, now, snapshot_ms, true), now);
      }
      q3_join_flush(*join, server.now_us);
      gs::server_frame(server);
      if (each) each();
      std::vector<std::string> lines;
      q3_dedicated_game().console_lines(server.state, lines);
      for (const std::string& l : lines) printed += l + "\n";
    }
  }
  bool type(const std::string& line) { return q3_dedicated_game().console(server.state, line); }
  Q3Serve& serve() { return q3_dedicated_serve(server.state); }
  // What the client was told of the player in `slot` (the rules' player string).
  std::string told_player(int slot) {
    return join->end.stream.game.strings[size_t(sv::kQ3CsPlayers) + size_t(slot)];
  }
  bool in_match(int slot) {
    return serve().game->clients[slot].pers.connected == sv::Q3Connected::yes;
  }
  ge::shooter::Vec3f at(int slot) { return gc::q3_vec(serve().game->clients[slot].ps.origin); }
};

}  // namespace

TEST(addbot_seats_a_bot_in_the_served_match_beside_a_client) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_serve_bots";
  ge::test::clear_dir(root);
  write_game(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.maxclients = 4;
  c.rules["sv_protocol"] = "classic";
  Table t;
  if (!t.open(c)) return;
  t.connect();
  t.run(3);
  CHECK(t.join->end.stage == Q3ClientStage::active);

  // The level's start counted the bots' and arenas' lists on the console.
  CHECK_MSG(t.printed.find(" bots parsed\n") != std::string::npos &&
                t.printed.find(" arenas parsed\n") != std::string::npos,
            t.printed);
  // The roster, then a bot by its name: seated in the slot after the client's, held from clients.
  t.printed.clear();
  CHECK(t.type("botlist"));
  CHECK(t.type("addbot rook 5"));
  t.run(1);
  CHECK_MSG(t.printed.find("Gull") != std::string::npos, t.printed);
  CHECK(t.in_match(1));
  CHECK((t.serve().host.end.bots & 2u) != 0);
  CHECK_MSG(ge::gen3::packet_info_value(t.told_player(1), "n") == "Rook", t.told_player(1));
  CHECK_MSG(ge::gen3::packet_info_value(t.told_player(1), "skill") == "5.00", t.told_player(1));

  // Unknown names are refused in a player's words.
  t.printed.clear();
  CHECK(t.type("addbot nobody"));
  t.run(0.1);
  CHECK_MSG(t.printed.find("nobody") != std::string::npos, t.printed);

  // He walks the hall, and `status` lists him as a bot.
  const ge::shooter::Vec3f start = t.at(1);
  float moved = 0;
  for (int i = 0; i < 20; i++) {
    t.run(1);
    moved = std::max(moved, ge::shooter::length(t.at(1) - start));
  }
  CHECK_MSG(moved > 200.0f, std::to_string(moved));
  t.printed.clear();
  CHECK(t.type("status"));
  t.run(0.1);
  CHECK_MSG(t.printed.find("Rook") != std::string::npos, t.printed);
  CHECK_MSG(t.printed.find(" bot ") != std::string::npos, t.printed);
  // A browser's status ask lists him beside the client, at a ping of 0.
  const std::string answer =
      ge::gen3::status_answer(q3_server_browse_facts(t.serve().host.end), "");
  CHECK_MSG(answer.find(" 0 \"Rook\"\n") != std::string::npos, answer);
  CHECK_MSG(answer.find("\"Walker\"") != std::string::npos, answer);
  // His commands are handed to the recordings beside the client's.
  int bot_commands = 0, client_commands = 0;
  t.each = [&] {
    std::vector<ge::replay::PlayerCommand> ran;
    q3_dedicated_game().tv_commands(t.server.state, ran);
    for (const ge::replay::PlayerCommand& cmd : ran)
      (cmd.player == 1 ? bot_commands : client_commands)++;
  };
  t.run(1);
  t.each = nullptr;
  CHECK_MSG(bot_commands > 50, std::to_string(bot_commands));
  CHECK_MSG(client_commands > 50, std::to_string(client_commands));

  // Through a map change he is let in again, beside the client.
  CHECK(t.type("map hall"));
  t.run(3);
  CHECK(t.join->end.stage == Q3ClientStage::active);
  CHECK(t.in_match(1));
  CHECK(ge::gen3::packet_info_value(t.told_player(1), "n") == "Rook");

  // A kick by name lets him go, and the slot is free again.
  CHECK(t.type("kick rook"));
  t.run(1);
  CHECK(!t.in_match(1));
  CHECK(t.serve().host.end.bots == 0);
  CHECK(t.told_player(1).empty());
  gs::server_close(t.server);  // its files closed before the folder goes
  ge::test::clear_dir(root);
}

TEST(bot_minplayers_fills_the_served_match_around_its_client) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_serve_minplayers";
  ge::test::clear_dir(root);
  write_game(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.maxclients = 6;
  c.rules["sv_protocol"] = "classic";
  Table t;
  if (!t.open(c)) return;
  t.connect();
  t.run(3);
  CHECK(t.type("bot_minplayers 3"));
  t.run(25);
  const auto bots = [&t] {
    int n = 0;
    for (int slot = 1; slot < 6; slot++) n += t.in_match(slot) ? 1 : 0;
    return n;
  };
  CHECK_MSG(bots() == 2, t.printed);  // the client and two bots make three
  CHECK(t.in_match(0));
  CHECK(t.type("bot_minplayers 1"));
  t.run(25);
  CHECK_MSG(bots() == 0, t.printed);
  gs::server_close(t.server);
  ge::test::clear_dir(root);
}

// What is said on a served match reaches the seated bots' minds before it goes to the clients: a
// player's line for everyone waits on the mind's console.
TEST(a_seated_bot_hears_what_is_said_on_a_served_match) {
  const fs::path root = fs::temp_directory_path() / "ge_q3_serve_bots_hear";
  ge::test::clear_dir(root);
  write_game(root);
  gs::ServerConfig c;
  c.root = root.string();
  c.map = "hall";
  c.maxclients = 4;
  c.rules["sv_protocol"] = "classic";
  Table t;
  if (!t.open(c)) return;
  t.connect();
  t.run(2);
  CHECK(t.type("addbot rook 5"));
  t.run(1);
  CHECK(t.in_match(1));
  // The hall has no bot files, so his mind is laid beside the stand-in that walks him.
  auto brains = std::make_shared<sv::Q3Brains>();
  brains->game = t.serve().game.get();
  brains->lib.aas = std::make_unique<sv::Q3Aas>();
  brains->lib.lib =
      std::make_unique<sv::Q3BotLib>(ge::gen3::bot_lib(*brains->lib.aas, brains->lib.settings));
  brains->minds[1] = std::make_unique<sv::Q3Mind>();
  sv::Q3Mind& mind = *brains->minds[1];
  mind.client = 1;
  mind.chat.chat = std::make_shared<ge::gen3::BotChat>();
  sv::q3_of(detail::q3_dedicated::of(t.server.state).bots.rules)->brains = brains;
  // Said by a player: chat waits a second or more before a mind reads it.
  q3_client_command(t.join->end, "say hold the bridge");
  t.run(0.2);
  bool heard = false;
  for (const auto& line : mind.chat.console)
    heard = heard || line.text.find("hold the bridge") != std::string::npos;
  CHECK(heard);
}
