// games/shooters_edge/games/q1/net/qw_game: the dedicated server's players and maps. The server's
// place in its info; spectator slots and the pings; the name and chat guards; a map read from a
// pack and played with its entity file; a mod folder's own program and a mission pack's maps on the
// baseline mod; the mod's changelevel takes the players along.
//
// ge:summary Test: the dedicated server's players and maps: spectators, guards, packs, mods
// ge:keywords test classic-game dedicated-server spectator ping name-guard pack-map entity-file
// ge:keywords mod-folder mission-pack changelevel
// ge:skill net shooter testing

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/cfg_tidy.hpp"
#include "console/console.hpp"
#include "console/words.hpp"
#include "net/directory.hpp"
#include "net/rendezvous.hpp"
#include "net/sim_network.hpp"
#include "quakec/assembler.hpp"
#include "quakec/layout.hpp"
#include "server/config.hpp"
#include "server/main.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q1/net/qw_browse.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_endpoint_cfg.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/server/chat_rules.hpp"
#include "shooters_edge/server/rjump_rules.hpp"
#include "shooters_edge/server/rules_runner.hpp"
#include "shooters_edge/server/shot_help.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace {

using namespace ge::server;

namespace gn = ge::net;

namespace se = shooters_edge::net;

constexpr uint16_t kPort = 27500, kClientPort = 27001;

ServerConfig arena(uint32_t seed = 1) {
  ServerConfig c;
  c.hostname = "Arena Night";
  c.map = "arena";
  c.maxclients = 8;
  c.seed = seed;
  return c;
}

struct Session {
  gn::SimNetwork net;
  gn::Transport server_port, client_port;
  Server s;
  se::QwClientEnd client;
  std::string error;
  bool opened = false;
  uint64_t digest = 1469598103934665603ull;
  int look_at = -1;    // a frame whose status is kept
  std::string looked;  // its status
  // A player who takes a slot first (`held`): the visitor joins after him.
  bool held = false;
  gn::Transport holder_port;
  se::QwClientEnd holder;
};

constexpr int kHolderLead = 150;  // frames the holder has to sit down before the visitor comes

// The core's server on the simulated network, one classic client joining at once, `frames`
// frames; the digest folds every frame's hash and the client's end.
// The client says `ready` at frame `ready_at` (-1: never), and each of `lines` at its frame.
void run_session(Session& r, const ServerConfig& c, int frames, const std::string& password = "",
                 int ready_at = -1, const std::vector<std::pair<int, std::string>>& lines = {}) {
  gn::LinkConditions lan;
  r.net = gn::make_sim_network(c.seed, lan);
  gn::open_sim_transport(r.server_port, r.net, gn::sim_address(0, kPort));
  gn::open_sim_transport(r.client_port, r.net, gn::sim_address(1, kClientPort));
  r.opened = server_open(r.s, se::qw_game(), c, &r.server_port, nullptr, r.error);
  if (!r.opened) return;
  se::ClientConfig cc;
  cc.name = "visitor";
  cc.files = {"skins/base.pcx"};
  cc.password = password;
  if (r.held) {
    gn::open_sim_transport(r.holder_port, r.net, gn::sim_address(2, kClientPort));
    se::ClientConfig hc;
    hc.name = "holder";
    hc.files = cc.files;
    se::client_start(r.holder, r.holder_port, gn::sim_address(0, kPort), hc, 0);
  } else {
    se::client_start(r.client, r.client_port, gn::sim_address(0, kPort), cc, 0);
  }
  for (int f = 0; f < frames; f++) {
    const int64_t now = r.s.now_us;
    gn::sim_advance(r.net, now);
    if (r.held) {
      se::client_tick(r.holder, now);
      if (f == kHolderLead)
        se::client_start(r.client, r.client_port, gn::sim_address(0, kPort), cc,
                         static_cast<double>(now) / 1e6);
      if (f < kHolderLead) {
        server_frame(r.s);
        continue;
      }
    }
    if (f == ready_at) se::client_command(r.client, "ready");
    for (const auto& [at, line] : lines)
      if (f == at) se::client_command(r.client, line);
    se::client_tick(r.client, now);
    server_frame(r.s);
    if (f == r.look_at) r.looked = server_status(r.s);
    r.digest = (r.digest ^ server_digest(r.s)) * 1099511628211ull;
  }
  r.digest = (r.digest ^ static_cast<uint64_t>(r.client.stage)) * 1099511628211ull;
}

}  // namespace

// The slots and the pings: a player joining a full server watches from a spectator slot; the
// minimum ping holds a player's packets until its ping reaches it, and players may change it
// with `minping` (in range); a player over the most ping watches instead; each by its classic
// name too.
TEST(classic_game_spectator_slots_and_the_pings) {
  {
    ServerConfig c = arena();
    c.maxclients = 1;
    c.max_spectators = 1;
    c.rules["sv_fullspectate"] = "1";
    Session r;
    r.held = true;  // the one player slot taken
    run_session(r, c, 500 + kHolderLead);
    CHECK(r.client.stage == se::ClientStage::active);
    bool told = false;
    for (const std::string& p : r.client.oob_prints)
      told |= p.find("connecting as spectator") != std::string::npos;
    for (const std::string& p : r.client.prints)
      told |= p.find("connecting as spectator") != std::string::npos;
    CHECK(told);
    c.rules["sv_fullspectate"] = "0";
    Session refused;
    refused.held = true;
    run_session(refused, c, 300 + kHolderLead);
    CHECK(refused.client.stage != se::ClientStage::active);
  }
  {  // A VIP slot (sv_maxvipspectators): a VIP word seats the visitor beside the full server.
    ServerConfig c = arena();
    c.maxclients = 1;
    c.rules["sv_maxvipspectators"] = "1";
    c.rules["sv_vippassword"] = "gold";
    c.rules["sv_fullspectate"] = "1";
    Session vip;
    vip.held = true;
    run_session(vip, c, 500 + kHolderLead, "gold");
    CHECK(vip.client.stage == se::ClientStage::active);
    Session plain;
    plain.held = true;
    run_session(plain, c, 300 + kHolderLead);
    CHECK(plain.client.stage != se::ClientStage::active);
  }
  {
    ge::console::Console con{true};
    ServerConfig c;
    ServerCfg cfg;
    std::string error;
    CHECK_MSG(server_configure(con,
                               {"--map=arena", "+set", "sv_minping", "80", "+set",
                                "sv_enable_cmd_minping", "1", "+set", "sv_reconnectlimit", "5"},
                               c, cfg, se::qw_game(), error),
              error);
    CHECK(c.rules["sv_minpingcmd"] == "1" && c.rules["sv_reconnectwait"] == "5");
    Session r;
    run_session(r, c, 1500, "", -1, {{1300, "minping 500"}, {1310, "minping 120"}});
    const ge::net::Status st = server_public_status(r.s);
    int ping = -1;
    for (const ge::net::StatusPlayer& p : st.players)
      if (p.name == "visitor") ping = p.ping_ms;
    CHECK_MSG(ping >= 70, std::to_string(ping));  // held toward 80 ms on a fast network
    bool range = false, set = false;
    for (const std::string& p : r.client.prints) {
      range |= p.find("must be 0 to 300") != std::string::npos;
      set |= p.find("Minimum ping set to 120 ms") != std::string::npos;
    }
    CHECK(range && set);
  }
  {
    ServerConfig c = arena();
    c.rules["sv_maxping"] = "1";
    Session r;
    run_session(r, c, 600);
    bool watching = false;
    for (const std::string& p : r.client.prints)
      watching |= p.find("join as a spectator") != std::string::npos;
    CHECK(watching);  // even a fast network's ping is over 1 ms
  }
}

TEST(classic_game_the_name_and_chat_guards) {
  auto kicked = [](const Session& r, const std::string& why) {
    for (const std::string& p : r.client.prints)
      if (p.find("You were kicked from the game for " + why) != std::string::npos) return true;
    return false;
  };
  {
    Session r;
    run_session(r, arena(), 700, "", -1, {{500, "say \"one\rtwo\""}});
    bool unfaked = false;
    for (const std::string& p : r.client.prints) unfaked |= p.find("one#two") != std::string::npos;
    CHECK(unfaked);
  }
  {
    std::vector<std::pair<int, std::string>> lines;
    lines.reserve(8);
    for (int i = 0; i < 8; i++)
      lines.push_back({500 + i * 4, "setinfo topcolor " + std::to_string(i + 1)});
    Session r;
    run_session(r, arena(), 700, "", -1, lines);
    CHECK(kicked(r, "topcolor spam"));
    ServerConfig off = arena();
    off.rules["sv_colorkick"] = "0";
    Session spared;
    run_session(spared, off, 700, "", -1, lines);
    CHECK(!kicked(spared, "topcolor spam"));
  }
  {
    ge::console::Console con{true};
    ServerConfig c;
    ServerCfg cfg;
    std::string error;
    CHECK_MSG(
        server_configure(con,
                         {"--map=arena", "+set", "sv_kickuserinfospamcount", "3", "+set",
                          "sv_kickuserinfospamtime", "10", "+set", "sv_default_name", "guest"},
                         c, cfg, se::qw_game(), error),
        error);
    CHECK_MSG(c.rules["sv_infoflood"] == "3 10", c.rules["sv_infoflood"]);
    CHECK(c.rules["sv_defaultname"] == "guest");
    std::vector<std::pair<int, std::string>> lines;
    lines.reserve(5);
    for (int i = 0; i < 5; i++)
      lines.push_back({500 + i * 4, "setinfo skin s" + std::to_string(i)});
    Session r;
    run_session(r, c, 700, "", -1, lines);
    CHECK(kicked(r, "userinfo spam"));
  }
  for (const auto& [name, value] : {std::pair<std::string, std::string>{"sv_infoflood", "lots"},
                                    {"sv_defaultname", "a$b"},
                                    {"sv_unfake", "2"}}) {
    ServerConfig bad = arena();
    bad.rules[name] = value;
    Server refused;
    std::string error;
    CHECK(!server_open(refused, se::qw_game(), bad, nullptr, nullptr, error));
    CHECK_MSG(error.find(name) != std::string::npos, error);
  }
}

TEST(classic_game_a_map_from_the_game_folder_s_pack) {
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "ge_se_classic_game_pack";
  ge::test::clear_dir(root);
  fs::create_directories(root / se::kGameFolder);
  std::string error;
  std::vector<uint8_t> bsp, pak;
  CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bsp, &error),
            error);
  CHECK_MSG(ge::vfs::write_pak({{"maps/halls.bsp", bsp}}, &pak, &error), error);
  {
    std::ofstream out(root / se::kGameFolder / "pak0.pak", std::ios::binary);
    out.write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
  }
  ServerConfig c = arena();
  c.map = "halls";
  c.root = root.string();
  c.maprotation = "halls arena";
  c.rules["timelimit"] = "0.05";  // 3 s, then the mod's 5 s intermission, then its changelevel
  // Quake's own rules name the level's next map (here one nobody has): the rotation's turn too.
  const fs::path lines = root / "lines.txt";
  std::ofstream(lines) << "localinfo rules q1\nlocalinfo halls elsewhere\n";
  for (const bool named : {false, true}) {
    if (named) c.commands = lines.string();
    Server s;
    CHECK_MSG(server_open(s, se::qw_game(), c, nullptr, nullptr, error), error);
    CHECK(server_status(s).find("map=halls") != std::string::npos);
    for (int f = 0; f < 800; f++) server_frame(s);  // 10.4 s
    CHECK_MSG(server_status(s).find("map=arena") != std::string::npos, server_status(s));
  }
  ge::test::clear_dir(root);
}

// An entity file in the game's files replaces a map's own entities (`sv_loadentfiles`, on by
// default): maps/<sv_loadentfiles_dir>/<map>.ent first, then maps/<map>.ent; 0 plays the map's own.
TEST(classic_game_a_map_plays_the_entities_of_its_entity_file) {
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "ge_se_classic_game_ent";
  ge::test::clear_dir(root);
  fs::create_directories(root / se::kGameFolder);
  std::string error;
  std::vector<uint8_t> bsp, pak;
  CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bsp, &error),
            error);
  ge::bsp::Map own;
  CHECK_MSG(ge::bsp::read_bsp(bsp, &own, &error), error);
  const std::string text = own.entity_text;
  const std::vector<uint8_t> ent(text.begin(), text.end());
  CHECK_MSG(ge::vfs::write_pak(
                {{"maps/halls.bsp", bsp}, {"maps/halls.ent", ent}, {"maps/cup/halls.ent", ent}},
                &pak, &error),
            error);
  {
    std::ofstream out(root / se::kGameFolder / "pak0.pak", std::ios::binary);
    out.write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
  }
  auto printed = [&](const char* on, const char* dir) {
    ServerConfig c = arena();
    c.map = "halls";
    c.root = root.string();
    c.rules["sv_loadentfiles"] = on;
    c.rules["sv_loadentfiles_dir"] = dir;
    Server s;
    std::string why;
    CHECK_MSG(server_open(s, se::qw_game(), c, nullptr, nullptr, why), why);
    std::string all;
    if (s.state == nullptr) return all;
    server_frame(s);
    std::vector<std::string> lines;
    se::qw_game().console_lines(s.state, lines);
    for (const std::string& l : lines) all += l + "\n";
    server_close(s);
    return all;
  };
  const std::string plain = printed("1", "");
  CHECK_MSG(plain.find("Loaded entity string from maps/halls.ent") != std::string::npos, plain);
  const std::string cup = printed("1", "cup");
  CHECK_MSG(cup.find("Loaded entity string from maps/cup/halls.ent") != std::string::npos, cup);
  const std::string off = printed("0", "cup");
  CHECK_MSG(off.find("entity string") == std::string::npos, off);
  ge::test::clear_dir(root);
}

TEST(classic_game_a_mod_folder_runs_its_own_program) {
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "ge_se_classic_game_mod";
  ge::test::clear_dir(root);
  fs::create_directories(root / se::kGameFolder);
  fs::create_directories(root / "mymod");
  std::string error;
  std::vector<uint8_t> bsp, pak, misc;
  CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bsp, &error),
            error);
  CHECK_MSG(ge::vfs::write_pak({{"maps/halls.bsp", bsp}}, &pak, &error), error);
  std::vector<int32_t> lines;
  CHECK_MSG(ge::vfs::write_pak({{"qwprogs.dat", shooters_edge::server::test_mod_bytes(lines)}},
                               &misc, &error),
            error);
  auto put = [](const fs::path& at, const std::vector<uint8_t>& bytes) {
    std::ofstream out(at, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
  };
  put(root / se::kGameFolder / "pak0.pak", pak);
  ServerConfig c = arena();
  c.map = "halls";
  c.root = root.string();
  c.mod = "mymod";
  {
    Server s;  // no program in the mod's folder: refused, naming it
    CHECK(!server_open(s, se::qw_game(), c, nullptr, nullptr, error));
    CHECK_MSG(error.find("the mod folder mymod holds no multiplayer program") == 0, error);
  }
  put(root / "mymod" / "misc.pak", misc);  // a mod's program in its unnumbered pack
  Session r;
  run_session(r, c, 300);
  CHECK_MSG(r.opened, r.error);
  CHECK(r.client.stage == se::ClientStage::active);
  CHECK(r.client.gamedir == "mymod");
  CHECK_MSG(r.client.serverinfo.find("\\*gamedir\\mymod") != std::string::npos,
            r.client.serverinfo);
  ge::test::clear_dir(root);
}

// A mission pack's folder holds its campaign's single-player program and its maps: the server
// plays the pack's maps for deathmatch on the baseline mod rather than refusing the folder.
TEST(classic_game_a_mission_pack_s_folder_runs_its_maps_on_the_baseline_mod) {
  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "ge_se_classic_game_pack";
  ge::test::clear_dir(root);
  fs::create_directories(root / se::kGameFolder);
  fs::create_directories(root / "pack");
  std::string error;
  std::vector<uint8_t> bsp, pak;
  CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bsp, &error),
            error);
  const std::vector<uint8_t> campaign =
      ge::quakec::Assembler(ge::quakec::kSinglePlayerLayout).bytes();
  CHECK_MSG(ge::vfs::write_pak({{"maps/packdm.bsp", bsp}, {"progs.dat", campaign}}, &pak, &error),
            error);
  {
    std::ofstream out(root / "pack" / "pak0.pak", std::ios::binary);
    out.write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
  }
  ServerConfig c = arena();
  c.map = "packdm";
  c.root = root.string();
  c.mod = "pack";
  Session r;
  run_session(r, c, 300);
  CHECK_MSG(r.opened, r.error);
  CHECK(r.client.stage == se::ClientStage::active);
  CHECK(r.client.gamedir == "pack");
  ge::test::clear_dir(root);
}

TEST(classic_game_the_mod_s_changelevel_takes_the_players_along) {
  ServerConfig c = arena();
  c.rules["timelimit"] = "0.05";
  Session r;
  run_session(r, c, 900);  // 11.7 s: the match ends at 3 s, the map changes at about 8 s
  CHECK(r.opened);
  CHECK(r.client.stage == se::ClientStage::active);
  CHECK_MSG(r.client.spawncount == 2, "spawncount " + std::to_string(r.client.spawncount));
  CHECK_MSG(server_status(r.s).find("seated=1") != std::string::npos, server_status(r.s));
  Session again;
  run_session(again, c, 900);
  CHECK(r.digest == again.digest);
}
