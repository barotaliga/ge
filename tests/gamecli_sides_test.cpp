// The game CLI's sides and games: a setting found where it is used (the player's game, a server,
// the hub, a program's own words) and in the game that has it; server.cfg, a port's own file and
// hub.cfg listed, shown, traced, tried, saved and changed by one line like a player's config.
//
// ge:summary Tests the game CLI's --side and --game: search, trace and change for servers and hub
// ge:keywords test gamecli side server hub tv game-filter port-cfg hub-cfg settings-search
// ge:skill agent-interface testing
#include <filesystem>
#include <fstream>
#include <sstream>

#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "console/catalog.hpp"
#include "hub/spec.hpp"
#include "server/sample.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
using namespace ge::console;
namespace gc = ge::gamecli;

namespace {

fs::path g_root;
std::string g_out;

void game_cvars(Console& c) {
  Cvars& v = c.cvars();
  v.add({.name = "fov", .fallback = "90", .flags = kArchive, .help = "How wide you see."});
  v.add({.name = "password", .fallback = "", .help = "The word a closed server asks for."});
  v.add({.name = "sv_rate_cap",
         .fallback = "0",
         .flags = kServer,
         .help = "The most one player is sent."});
}

bool locate(const gc::Ctx& ctx, gc::Places& out, std::string& error) {
  if (ctx.flag("play") == "gone") {
    error = "that game is not installed";
    return false;
  }
  out.install = (g_root / "install").string();
  out.keep = (g_root / "kept").string();
  out.settings = (g_root / ("settings" + ctx.flag("play") + ctx.flag("game"))).string();
  out.logs = (g_root / "logs").string();
  out.state = (g_root / "state").string();
  out.hub_cfg = (g_root / "hub/hub.cfg").string();
  return true;
}

bool g_mods = false;  // the game has a `--game` of its own: a mod's folder

int run(const std::vector<std::string>& args) {
  static const ge::server::ServerGame game = ge::server::sample_game();
  static const ge::hub::HubSpec hub;
  gc::Spec s;
  s.game = "toy";
  s.title = "Toy";
  s.cli = "toycli";
  s.locate = locate;
  s.add_cvars = game_cvars;
  s.server_game = &game;
  s.hub = &hub;
  s.flags = {{"play", "<game>", "the game"}};
  if (g_mods) s.flags.push_back({"game", "<folder>", "a mod's folder"});
  s.game_words = {{"first", "play", "1"}, {"second", "play", "2"}, {"lost", "play", "gone"}};
  s.programs = {{gc::Side::tv, {{"delay", "<s>", "how far behind the match viewers are"}}}};
  return gc::run(s, args, g_out, ".");
}
bool said(const std::string& part) { return g_out.find(part) != std::string::npos; }

void write(const fs::path& name, const std::string& text) {
  fs::create_directories((g_root / name).parent_path());
  std::ofstream(g_root / name, std::ios::binary) << text;
}
std::string slurp(const fs::path& name) {
  std::ifstream f(g_root / name, std::ios::binary);
  std::ostringstream s;
  s << f.rdbuf();
  return s.str();
}

void fresh() {
  g_root = fs::temp_directory_path() / "ge_gamecli_sides";
  ge::test::clear_dir(g_root);
}
const std::string kBase = ge::server::sample_game().base_dir;

}  // namespace

TEST(a_setting_is_found_on_the_side_that_has_it) {
  fresh();
  CHECK(run({"settings", "search", "hostname"}) == 0);
  CHECK_MSG(!said("sv_hostname") && said("--side=all"), g_out);
  CHECK(run({"settings", "search", "hostname", "--side=server"}) == 0);
  CHECK_MSG(said("sv_hostname"), g_out);
  CHECK(run({"settings", "search", "fov", "--side=server"}) == 0);
  CHECK_MSG(!said("How wide"), g_out);
  CHECK(run({"settings", "search", "password", "--side=server", "--json"}) == 0);
  CHECK(run({"settings", "search", "archive", "--side=hub"}) == 0);
  CHECK_MSG(said("hub_archive"), g_out);
  CHECK(run({"settings", "search", "behind", "--side=tv"}) == 0);
  CHECK_MSG(said("--delay"), g_out);
  CHECK(run({"settings", "list", "--side=tv"}) == 0);
  CHECK_MSG(said("--delay") && !said("fov"), g_out);
  CHECK(run({"settings", "trace", "delay", "--side=tv"}) == 1);
  CHECK(run({"settings", "search", "fov", "--side=moon"}) == 2);
  CHECK(run({"settings", "set", "fov", "90", "--side=all"}) == 2);
  // The server's log file is set by a feature of its process, not by the game.
  CHECK(run({"settings", "search", "sv_log_file", "--side=server"}) == 0);
  CHECK_MSG(said("sv_log_file"), g_out);
}

TEST(a_setting_is_found_in_the_game_that_has_it) {
  fresh();
  Cvars only;
  only.add({.name = "cl_second", .fallback = "1", .flags = kArchive, .help = "Only the second."});
  write("settings2/cvars.txt", catalog_text(only));
  CHECK(run({"settings", "search", "cl_second", "--game=second"}) == 0);
  CHECK_MSG(said("cl_second") && said("settings trace cl_second --game=second"), g_out);
  CHECK(run({"settings", "search", "cl_second", "--game=first"}) == 0);
  CHECK_MSG(!said("Only the second"), g_out);
  CHECK(run({"settings", "search", "fov", "--game=all"}) == 0);
  CHECK_MSG(said("first, second") && said("lost left out"), g_out);
  CHECK(run({"settings", "search", "fov", "--game=nosuch"}) == 2);
  CHECK_MSG(said("first, second"), g_out);
}

TEST(a_servers_configs_are_read_traced_and_changed) {
  fresh();
  const fs::path own = fs::path("kept") / kBase;
  write(fs::path("install") / kBase / "server.cfg", "sv_hostname \"Old\"\n");
  write(own / "server.cfg", "// mine\nsv_hostname \"Mine\"\n");
  write(own / "servers/27501.cfg", "sv_hostname \"Second\"\n");
  CHECK(run({"settings", "trace", "sv_hostname", "--side=server"}) == 0);
  CHECK_MSG(said("Old") && said("Mine") && !said("Second"), g_out);
  CHECK(run({"settings", "trace", "sv_hostname", "--side=server", "--port=27501"}) == 0);
  CHECK_MSG(said("Second"), g_out);
  CHECK(run({"config", "list", "--side=server"}) == 0);
  CHECK_MSG(said("server.cfg") && said("27501"), g_out);
  CHECK(run({"config", "show", "--side=server"}) == 0);
  CHECK_MSG(said("sv_hostname \"Mine\""), g_out);
  CHECK(run({"settings", "set", "sv_hostname", "New", "--side=server"}) == 0);
  CHECK_MSG(said("host send"), g_out);
  CHECK(slurp(own / "server.cfg") == "// mine\nsv_hostname \"New\"\n");
  CHECK(run({"settings", "set", "sv_maxclients", "6", "--side=server", "--port=27501"}) == 0);
  CHECK_MSG(slurp(own / "servers/27501.cfg").find("sv_maxclients \"6\"") != std::string::npos,
            slurp(own / "servers/27501.cfg"));
  CHECK(run({"config", "backups"}) == 0);
  CHECK_MSG(said("server.cfg"), g_out);
  CHECK(run({"config", "save", "night", "--side=server"}) == 0);
  CHECK_MSG(slurp(own / "night.cfg") == "sv_hostname \"New\"\n", slurp(own / "night.cfg"));
  write(own / "duel.cfg", "sv_maxclients 2\n");
  CHECK(run({"config", "try", "duel", "--side=server"}) == 0);
  CHECK_MSG(said("sv_maxclients \"") && said("-> \"2\""), g_out);
  CHECK(run({"config", "use", "duel", "--side=server"}) == 1);
  CHECK_MSG(said("--cfg="), g_out);
  CHECK(run({"settings", "set", "fov", "90", "--side=server"}) == 1);
  CHECK(run({"config", "bind", "f5", "say hi", "--side=server"}) == 2);
  CHECK(run({"settings", "get", "fov", "--port=27501"}) == 2);
}

TEST(a_hubs_config_is_read_traced_and_changed) {
  fresh();
  write("hub/hub.cfg", "// my hub\nhub_http 28080\n");
  CHECK(run({"settings", "trace", "hub_http", "--side=hub"}) == 0);
  CHECK_MSG(said("hub.cfg line 2") && said("28080"), g_out);
  CHECK(run({"settings", "trace", "hub_http", "--side=hub", "--args=--http=29090"}) == 0);
  CHECK_MSG(said("29090"), g_out);
  CHECK(run({"settings", "set", "hub_http", "28081", "--side=hub"}) == 0);
  CHECK_MSG(slurp("hub/hub.cfg") == "// my hub\nhub_http \"28081\"\n", slurp("hub/hub.cfg"));
  CHECK(run({"config", "show", "--side=hub"}) == 0);
  CHECK_MSG(said("hub_http \"28081\"") && said("hub.cfg"), g_out);
}

TEST(a_password_is_never_printed_and_its_file_is_its_owners_alone) {
  fresh();
  const fs::path file = fs::path("kept") / kBase / "server.cfg";
  CHECK(run({"server", "set", "rcon_password", "hunter2"}) == 0);
  CHECK_MSG(!said("hunter2") && said("(set)"), g_out);
  CHECK(slurp(file).find("hunter2") != std::string::npos);
#ifndef _WIN32
  CHECK((fs::status(g_root / file).permissions() & fs::perms(077)) == fs::perms::none);
#endif
  for (const std::vector<std::string>& ask : std::vector<std::vector<std::string>>{
           {"server", "settings"},
           {"settings", "get", "rcon_password", "--side=server"},
           {"settings", "trace", "rcon_password", "--side=server"},
           {"settings", "trace", "rcon_password", "--side=server", "--json"},
           {"config", "show", "--side=server", "--json"},
           {"config", "show", "server", "--side=server"},
           {"config", "show", "server", "--side=server", "--json"}}) {
    CHECK(run(ask) == 0);
    CHECK_MSG(!said("hunter2") && said("rcon_password"), g_out);
  }
}

TEST(several_settings_are_set_in_one_call_or_none) {
  fresh();
  const fs::path file = fs::path("kept") / kBase / "server.cfg";
  CHECK(run({"server", "set", "sv_hostname", "Friday", "sv_log_file", "a.log"}) == 0);
  CHECK_MSG(said("Friday") && said("a.log"), g_out);
  CHECK(slurp(file).find("a.log") != std::string::npos);
  CHECK(run({"server", "set", "sv_hostname", "Big", "Bad", "Ben"}) == 1);
  CHECK(slurp(file).find("Friday") != std::string::npos);
  CHECK(run({"server", "set", "sv_hostname", "Big", "Ben"}) == 2);
}

TEST(a_games_word_is_never_taken_for_a_mods_folder) {
  fresh();
  g_mods = true;
  CHECK(run({"settings", "set", "fov", "100", "--game=second"}) == 0);
  CHECK_MSG(said("settings2") && !said("settings2second"), g_out);
  CHECK(run({"settings", "set", "fov", "100", "--game=ctf"}) == 0);
  CHECK_MSG(said("settingsctf") && said("--game=ctf"), g_out);
  g_mods = false;
  CHECK(run({"settings", "set", "fov", "100", "--game=ctf"}) == 2);
}
