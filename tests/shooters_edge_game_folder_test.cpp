// The game folder a player loads (games/shooters_edge/client/content/game_folder.hpp) over installs
// written here: an install with its first pack in any case taken, its base folder picked taken as
// its parent, a folder with no base folder or no pack refused with what it lacks; the multiplayer
// folder played over the base when the install has one; the game opened from the install its
// setting names (fs_basegame, fs_basedir_<id>), asked for when unset or gone, the settings read,
// bound and asked for; the programs of a folder with no game (the baseline mod,
// no campaign, the fallback map) and of one whose packs hold the start map; the campaign's
// commands taken away with no campaign; `coopgame` asked for in a campaign already running starts
// a new one in coop, where `addbot` seats companions.
//
// ge:summary Tests the game folder a player loads: the install checked, kept, its programs
// ge:keywords test shooters-edge game-folder load-game check_game_folder game_of fs_basegame
// ge:keywords fs_basedir read_base_game bind_base_game base_game_asked
// ge:keywords fs_artifacts_basedir own_files own_game_folder
// ge:keywords choose_folder load_programs campaign_commands coopgame addbot new_game
// ge:skill shooter enhance testing
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/classic/content/profile.hpp"

#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;

namespace {

using Files = std::vector<std::pair<std::string, std::vector<uint8_t>>>;

void write(const fs::path& p, const std::vector<uint8_t>& b) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f.write(reinterpret_cast<const char*>(b.data()), static_cast<std::streamsize>(b.size()));
}

void write_pack(const fs::path& p, const Files& files) {
  std::vector<uint8_t> b;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &b, &error), error);
  write(p, b);
}

fs::path fresh(const std::string& name) {
  const fs::path root = fs::temp_directory_path() / ("ge_se_game_folder_" + name);
  ge::test::clear_dir(root);
  fs::create_directories(root);
  return root;
}

const std::string kBase(ge::classic::content::q1_profile().base_dir);
const std::string kMulti(ge::classic::content::q1_profile().multiplayer_dir);

}  // namespace

TEST(an_install_is_taken_by_its_first_pack_in_any_case) {
  const fs::path root = fresh("install");
  write_pack(root / kBase / "PAK0.PAK", {{"maps/start.bsp", {1}}});
  std::string basedir, error;
  CHECK_MSG(cl::check_game_folder(root.string(), &basedir, &error), error);
  CHECK(fs::equivalent(basedir, root));
  // The base folder picked: the install is its parent.
  CHECK_MSG(cl::check_game_folder((root / kBase).string(), &basedir, &error), error);
  CHECK(fs::equivalent(basedir, root));
  // A trailing separator is the same folder.
  CHECK_MSG(cl::check_game_folder(root.string() + "/", &basedir, &error), error);
  CHECK(fs::equivalent(basedir, root));
}

TEST(a_folder_that_is_no_install_is_refused_with_what_it_lacks) {
  const fs::path root = fresh("refused");
  std::string basedir, error;
  CHECK(!cl::check_game_folder(root.string(), &basedir, &error));
  CHECK_MSG(error.find("holds no " + kBase + " folder") != std::string::npos, error);
  CHECK(basedir.empty());
  fs::create_directories(root / kBase);
  write(root / kBase / "readme.txt", {1});
  CHECK(!cl::check_game_folder(root.string(), &basedir, &error));
  CHECK_MSG(error.find("holds no pak0.pak") != std::string::npos, error);
  CHECK(!cl::check_game_folder((root / "missing").string(), &basedir, &error));
  CHECK_MSG(error.find("is not a folder") != std::string::npos, error);
}

TEST(the_multiplayer_folder_is_played_over_the_base_when_the_install_has_one) {
  const fs::path root = fresh("multi");
  write_pack(root / kBase / "pak0.pak", {{"maps/start.bsp", {1}}});
  CHECK(cl::game_of(root.string()) == kBase);
  fs::create_directories(root / kMulti / "skins");
  CHECK(cl::game_of(root.string()) == kMulti);
}

TEST(the_game_opens_from_the_install_its_setting_names) {
  const fs::path root = fresh("kept");
  write_pack(root / kBase / "pak0.pak", {{"maps/start.bsp", {1}}});
  fs::create_directories(root / kMulti);
  const std::string q1(ge::classic::content::q1_profile().id);
  // fs_basegame q1, its fs_basedir_q1 set: that install, the multiplayer folder over it.
  cl::BaseGame base;
  base.game = q1;
  base.dirs[q1] = root.string();
  cl::Args a;
  cl::choose_folder(a, base, "own");
  CHECK(!a.ask_install && fs::equivalent(a.basedir, root));
  CHECK(a.game == kMulti && a.profile == q1);
  // -game given: kept as it is.
  cl::Args named;
  named.game = "mod";
  named.game_set = true;
  cl::choose_folder(named, base, "own");
  CHECK(fs::equivalent(named.basedir, root) && named.game == "mod");
  // fs_basegame "": Shooter's Edge's own game, whatever installs are set.
  cl::BaseGame own = base;
  own.game.clear();
  cl::Args b;
  cl::choose_folder(b, own, "own");
  CHECK(!b.ask_install && b.basedir == "own");
  // Its own folder is the data folder's se/, beside the classic games' q1/ and q2/: its saves,
  // screenshots and recordings are never written in the folder the game was started in.
  CHECK(fs::path(cl::own_game_folder("data")) == fs::path("data") / "se");
  CHECK(cl::own_game_folder("") == ".");
}

TEST(a_game_whose_install_is_unset_gone_or_unknown_is_asked_for_or_passed_over) {
  const std::string q1(ge::classic::content::q1_profile().id);
  // Set to a folder that no longer holds the game: asked for.
  cl::BaseGame base;
  base.game = q1;
  base.dirs[q1] = (fresh("gone") / "nothing").string();
  cl::Args a;
  cl::choose_folder(a, base, "own");
  CHECK(a.ask_install && a.profile == q1);
  // Not set at all: asked for.
  base.dirs[q1].clear();
  cl::Args b;
  cl::choose_folder(b, base, "own");
  CHECK(b.ask_install);
  // A game this build does not know: Shooter's Edge's own game, nothing asked.
  base.game = "no-such-game";
  cl::Args c;
  cl::choose_folder(c, base, "own");
  CHECK(!c.ask_install && c.basedir == "own");
}

TEST(a_relative_install_starts_from_the_programs_folder) {
  CHECK(cl::resolve_basedir("", "/games/se").empty());
  CHECK(fs::path(cl::resolve_basedir("quake", "/games/se")) == fs::path("/games/se/quake"));
  CHECK(fs::path(cl::resolve_basedir("../quake", "/games/se")) == fs::path("/games/quake"));
  const std::string absolute = fs::absolute("/q").string();
  CHECK(cl::resolve_basedir(absolute, "/games/se") == absolute);
  cl::BaseGame base;
  base.from = "/games/se";
  base.dirs["q1"] = "id";
  CHECK(fs::path(base.dir("q1")) == fs::path("/games/se/id"));
}

TEST(the_players_files_go_in_the_data_folder_or_with_fs_artifacts_basedir_in_the_install) {
  cl::BaseGame base;
  base.from = "/games/se";
  base.dirs["q1"] = "quake";
  // 0, the default: under the game folder played (the copy in the data folder).
  CHECK(!base.artifacts);
  CHECK(fs::path(base.own_files("q1", "/data/q1", "id1")) == fs::path("/data/q1/id1"));
  // 1: under the same game folder in the install, a relative one from the program's folder.
  base = cl::read_base_game(std::string_view("seta fs_artifacts_basedir \"1\"\n"),
                            {"+set", "fs_basedir_q1", "quake"});
  base.from = "/games/se";
  CHECK(base.artifacts);
  CHECK(fs::path(base.own_files("q1", "/data/q1", "id1")) == fs::path("/games/se/quake/id1"));
  // A game with no install set, and Shooter's Edge's own game: the data folder still.
  CHECK(fs::path(base.own_files("q2", "/data/q2", "baseq2")) == fs::path("/data/q2/baseq2"));
  CHECK(fs::path(base.own_files("", "/data/se", "id1")) == fs::path("/data/se/id1"));
  // The command line turns it off again; the saves follow the folder they are given.
  base = cl::read_base_game(std::string_view("fs_artifacts_basedir 1\n"),
                            {"+set", "fs_artifacts_basedir", "0"});
  CHECK(!base.artifacts);
  cl::SearchPath files;
  files.folder = fresh("own-game").string();
  files.own = fresh("own-files").string();
  const std::string text = "5\nthe hall\n";
  std::string error;
  CHECK_MSG(cl::write_save(files, "s1",
                           {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, error),
            error);
  CHECK(fs::is_regular_file(fs::path(files.own) / "saves" / "s1.save"));
  CHECK(!fs::exists(fs::path(files.folder) / "saves"));
  std::vector<uint8_t> back;
  CHECK_MSG(cl::read_save(files, "s1", back, error), error);
  CHECK(std::string(back.begin(), back.end()) == text);
}

TEST(the_settings_are_read_from_the_config_then_the_command_line) {
  const std::string config =
      "seta fs_basegame \"q1\"\nfs_basedir_q1 \"/games/Quake\"\n"
      "set fs_basedir_q2 \"/games/Quake II\"\r\nvid_mode \"3\"\n";
  cl::BaseGame base = cl::read_base_game(std::string_view(config), {});
  CHECK(base.game == "q1" && base.dir("q1") == "/games/Quake");
  CHECK(base.dir("q2") == "/games/Quake II");  // a folder with a space kept whole
  // The command line's +set words after the config, either spelling.
  base = cl::read_base_game(std::string_view(config),
                            {"+set", "fs_basegame", "q2", "+fs_basedir_q1", "/q1"});
  CHECK(base.game == "q2" && base.dir("q1") == "/q1");
  CHECK(base.dir("q3").empty());
  // No config file: the command line alone.
  base = cl::read_base_game(std::vector<fs::path>{fresh("no-config") / "config.cfg"},
                            {"+set", "fs_basegame", "q1"});
  CHECK(base.game == "q1" && base.dir("q1").empty());
}

TEST(the_settings_are_bound_kept_and_their_change_asks_for_the_game) {
  ge::console::Console con;
  cl::BaseGame held;
  held.game = "q1";
  held.dirs["q1"] = "/games/Quake";
  cl::BaseGame bound = held;
  const cl::BaseGame chosen = cl::bind_base_game(con.cvars(), &bound);
  CHECK(chosen.game == "q1" && bound.game == "q1" && bound.dir("q1") == "/games/Quake");
  CHECK(con.cvars().find("fs_basegame") != nullptr && con.cvars().find("fs_basedir_q2") != nullptr);
  std::string seen = cl::set_base_game(con.cvars(), chosen);
  std::string why;
  CHECK(cl::base_game_asked(bound, &seen, &why).empty() && why.empty());  // nothing changed
  // The window opens Quake II from a folder: both settings kept, nothing asked after.
  cl::keep_base_game(con.cvars(), bound, "q2", "/games/Quake II", &seen);
  CHECK(bound.game == "q2" && bound.dir("q2") == "/games/Quake II");
  CHECK(cl::base_game_asked(bound, &seen, &why).empty() && why.empty());
  // Set in the console: the game named asked for from its install.
  con.cvars().set("fs_basegame", "q1", ge::console::Source::code);
  CHECK(cl::base_game_asked(bound, &seen, &why) == "/games/Quake");
  CHECK(cl::base_game_asked(bound, &seen, &why).empty() && why.empty());  // asked once
  // A game with no install, and Shooter's Edge's own: nothing opens, the reason said.
  con.cvars().set("fs_basedir_q1", "", ge::console::Source::code);
  CHECK(cl::base_game_asked(bound, &seen, &why).empty());
  CHECK_MSG(why.find("fs_basedir_q1") != std::string::npos, why);
  con.cvars().set("fs_basegame", "", ge::console::Source::code);
  CHECK(cl::base_game_asked(bound, &seen, &why).empty());
  CHECK_MSG(why.find("next start") != std::string::npos, why);
}

TEST(a_folder_with_no_game_loads_the_baseline_mod_and_no_map) {
  const cl::GameAdapter& adapter = cl::adapter_of(shooters_edge::profiles::q1_game());
  cl::SearchPath files;
  cl::GameContent c;
  std::string error;
  CHECK_MSG(cl::load_programs(adapter, files, "", c, error), error);
  CHECK(c.campaign == nullptr);
  CHECK(!c.registered);
  CHECK(c.first_map.empty());  // nothing loads: the title and its menu
  CHECK(c.start_map == ge::classic::content::q1_profile().start_map);
  // Packs holding the start map start on it.
  std::vector<uint8_t> pack;
  CHECK(ge::vfs::write_pak({{"maps/start.bsp", {1, 2}}}, &pack, &error));
  CHECK(cl::add_archive(files, "pak0.pak", std::move(pack), error));
  CHECK_MSG(cl::load_programs(adapter, files, "", c, error), error);
  CHECK(c.first_map == c.start_map);
}

TEST(the_campaign_commands_go_with_the_campaign) {
  ge::console::Console con;
  cl::Listen listen;
  cl::SearchPath files;
  cl::GameContent c;
  std::string next_map, load_ask;
  c.campaign = &c.progs;
  c.start_map = "start";
  cl::campaign_commands(con, listen, files, c, next_map, load_ask);
  for (const char* name : {"newgame", "save", "load"}) CHECK_MSG(con.has_command(name), name);
  con.execute("newgame");
  CHECK(next_map == "start");
  con.execute("load s0");
  CHECK(load_ask == "s0");
  c.campaign = nullptr;
  cl::campaign_commands(con, listen, files, c, next_map, load_ask);
  for (const char* name : {"newgame", "save", "load"}) CHECK_MSG(!con.has_command(name), name);
}

// A game whose own rules keep the campaign (Quake II's runner) and no single-player program:
// NEW GAME and COOPERATIVE start its game with deathmatch 0, coop off or on, from its first map;
// `save` and `load` (Quake II's own saves), and `coopgame` asks for its companions (1 by default).
TEST(a_game_whose_rules_keep_the_campaign_has_new_game_and_coopgame) {
  ge::console::Console con;
  cl::Listen listen;
  cl::SearchPath files;
  cl::GameContent c;
  std::string next_map, load_ask;
  c.rules_campaign = true;
  c.first_map = "demo1";
  cl::campaign_commands(con, listen, files, c, next_map, load_ask);
  for (const char* name : {"newgame", "coopgame", "save", "load", "savegame", "loadgame"})
    CHECK_MSG(con.has_command(name), name);
  con.execute("newgame");
  CHECK(next_map == "demo1" && listen.opt.new_game);
  CHECK(cl::wants_campaign(listen.opt) && listen.opt.console.back() == "coop 0");
  next_map.clear();
  listen.opt.new_game = false;
  con.execute("coopgame 2 expert demo2");
  CHECK(next_map == "demo2" && listen.opt.new_game && listen.opt.companions == 2);
  CHECK(listen.opt.companion_skill == ge::shooterbots::AimSkill::expert);
  CHECK(listen.opt.console.back() == "coop 1");
  next_map.clear();
  con.execute("coopgame");  // one companion by default, from the first map
  CHECK(next_map == "demo1" && listen.opt.companions == 1);
}

namespace {

std::unique_ptr<cl::LoadedMap> stub_map(const std::string& name) {
  auto m = std::make_unique<cl::LoadedMap>();
  m->name = name;
  m->spec.name = name;
  m->spec.models = shooters_edge::server::arena_models();
  m->spec.entities = shooters_edge::server::kStubEntities;
  return m;
}

}  // namespace

// `coopgame` in a running campaign starts a new game in coop, not a change of map, and asks the
// window for the companions it names (sebot clients joining through the coop door,
// `Listen::bots_due`); `addbot` typed to the campaign itself is refused, since companions are
// sebot's alone, and `newgame` is single player with none asked for.
TEST(coopgame_in_a_running_campaign_starts_a_coop_game_and_asks_for_its_companions) {
  ge::console::Console con;
  cl::Listen listen;
  cl::SearchPath files;
  cl::GameContent c;
  std::string next_map, load_ask, error;
  CHECK_MSG(shooters_edge::server::build_campaign_stub(c.progs, error), error);
  c.campaign = &c.progs;
  c.start_map = "start";
  cl::campaign_commands(con, listen, files, c, next_map, load_ask);
  listen.opt.console = {"deathmatch 0"};
  CHECK_MSG(cl::start_map(listen, c, stub_map("first"), error), error);
  CHECK(listen.campaign_host != nullptr && listen.bots_due == 0);
  CHECK(cl::listen_lobby(listen, "addbot"));  // refused: no in-process companion
  CHECK(!listen.server->cvars.find("coop")->on() && !listen.server->clients[1].active);

  con.execute("coopgame 2 expert first");
  CHECK(next_map == "first" && listen.opt.new_game);
  CHECK_MSG(cl::start_map(listen, c, stub_map("first"), error), error);
  CHECK(!listen.opt.new_game);
  CHECK(listen.server->cvars.find("coop")->on());
  CHECK(listen.bots_due == 2 && listen.bots_due_skill == "expert");

  con.execute("newgame");
  CHECK_MSG(cl::start_map(listen, c, stub_map("start"), error), error);
  CHECK(!listen.server->cvars.find("coop")->on() && listen.bots_due == 0);
}

TEST(each_game_keeps_its_own_install_and_reads_as_its_edition) {
  const fs::path shareware = fresh("shareware");
  const fs::path full = fresh("full");
  const ge::classic::content::Profile& classic = ge::classic::content::q1_profile();
  write_pack(shareware / kBase / "pak0.pak", {{"maps/start.bsp", {1}}});
  write_pack(full / kBase / "pak0.pak", {{"maps/start.bsp", {1}}});
  write_pack(full / kBase / "pak1.pak", {{std::string(classic.full_game), {1}}});
  CHECK(cl::edition_of(shareware.string(), classic) == cl::Edition::shareware);
  CHECK(cl::edition_of(full.string(), classic) == cl::Edition::full);
  CHECK(cl::edition_of((shareware / "gone").string(), classic) == cl::Edition::unknown);
  CHECK(cl::edition_words(cl::Edition::shareware, classic) == "Shareware");
  CHECK(cl::edition_words(cl::Edition::full, classic) == "Full game");
}

TEST(the_file_words_link_over_the_game_s_files) {
  ge::console::Console con;
  cl::SearchPath files;
  std::vector<uint8_t> pack;
  std::string error;
  CHECK(ge::vfs::write_pak({{"maps/a.bsp", {1, 2}}}, &pack, &error));
  CHECK(cl::add_archive(files, "pak0.pak", std::move(pack), error));
  cl::add_path_command(con, files);
  con.execute("link maps/b.bsp maps/a.bsp");
  con.run();
  con.execute("link");
  con.run();
  bool listed = false;
  for (const std::string& line : con.output())
    listed = listed || (line.find("maps/b.bsp") != std::string::npos &&
                        line.find("maps/a.bsp") != std::string::npos);
  CHECK(listed);
  con.execute("unlink -a");
  con.run();
  con.execute("fs_restart");
  con.run();
  bool banner = false;
  for (const std::string& line : con.output()) banner = banner || line == "----- FS_Restart -----";
  CHECK(banner);
}

TEST(select_game_lists_each_mission_pack_under_its_game) {
  const fs::path install = fresh("packs-install");
  write_pack(install / kBase / "pak0.pak", {{"maps/start.bsp", {1}}});
  write_pack(install / "rogue" / "pak0.pak", {{"maps/r1m1.bsp", {1}}});
  write_pack(install / "hipnotic" / "pak0.pak", {{"maps/hip1m1.bsp", {1}}});
  fs::create_directories(install / "xatrix");  // another game's pack's name, empty
  cl::BaseGame base;
  base.dirs["q1"] = install.string();
  const auto& q1 = ge::classic::content::q1_profile();
  CHECK(cl::packs_of(install.string(), q1).size() == 2);
  // Playing the game itself: its row in colour, a row a pack under it.
  auto rows = cl::game_rows(base, "q1", install.string(), {}, kMulti);
  CHECK_MSG(rows.size() == 3, std::to_string(rows.size()));
  if (rows.size() != 3) return;
  CHECK(rows[0].pack.empty() && rows[0].playing);
  CHECK(rows[1].pack == "hipnotic" && rows[1].pack_name == "Scourge of Armagon" &&
        !rows[1].playing && rows[1].install == install.string());
  CHECK(rows[2].pack == "rogue" && rows[2].pack_name == "Dissolution of Eternity");
  // Playing a pack: its row in colour, the game's not.
  rows = cl::game_rows(base, "q1", install.string(), {}, "rogue");
  CHECK(!rows[0].playing && !rows[1].playing && rows[2].playing);
}

// SELECT GAME lists a game's mission packs and none of its mods (Niclas, 2026-12-10: "only show
// expansions in the select game menu, don't show mods"); the console's `gamedir` finds and plays a
// mod over the install (`mods_of`, `folder_over`).
TEST(select_game_lists_packs_not_mods_and_a_mod_still_plays_over_the_install) {
  const fs::path install = fresh("mods-install");
  write_pack(install / kBase / "pak0.pak", {{"maps/start.bsp", {1}}});
  write_pack(install / "rogue" / "pak0.pak", {{"maps/r1m1.bsp", {1}}});
  write_pack(install / "arena" / "pak0.pak", {{"maps/a1.bsp", {1}}});
  fs::create_directories(install / "empty");  // nothing of its own: no mod
  cl::BaseGame base;
  base.dirs["q1"] = install.string();
  const auto& q1 = ge::classic::content::q1_profile();
  const std::vector<std::string> mods = cl::mods_of(install.string(), q1);
  CHECK_MSG(mods == std::vector<std::string>{"arena"}, std::to_string(mods.size()));
  auto rows = cl::game_rows(base, "q1", install.string(), {}, "arena");
  CHECK_MSG(rows.size() == 2, std::to_string(rows.size()));
  if (rows.size() != 2) return;
  CHECK(rows[0].pack.empty() && rows[1].pack == "rogue");
  CHECK(rows[0].playing && !rows[1].playing);  // the game plays, its mod over it
  std::string ask = "arena";
  CHECK(cl::folder_over(install.string(), q1, &ask) == "arena" && ask.empty());
  ask = "empty";
  CHECK(cl::folder_over(install.string(), q1, &ask) == cl::game_of(install.string(), q1));
}

// NEW GAME as each Quake II game's default.cfg names it: the pack's own first map, its movies
// first; a cfg with no `newgame` alias, or one that starts no map, names none.
TEST(new_game_takes_the_map_and_movies_the_default_cfg_names) {
  std::string map, shows;
  CHECK(cl::new_game_level("bind ESCAPE togglemenu\nalias newgame \"map *ntro.cin+base1\"\n", map,
                           shows));
  CHECK(map == "base1" && shows == "ntro.cin");
  CHECK(cl::new_game_level("  ALIAS NewGame \"map *logo.cin+xin.cin+xswamp\"\r\n", map, shows));
  CHECK(map == "xswamp" && shows == "logo.cin+xin.cin");
  CHECK(cl::new_game_level(
      "// newgame command\nalias\tnewgame \" killserver ; maxclients 1 ; deathmatch 0 ; map "
      "*rintro.cin+rmine1\"\n",
      map, shows));
  CHECK(map == "rmine1" && shows == "rintro.cin");
  CHECK(!cl::new_game_level("alias newgamex \"map e1m1\"\nbind x y\n", map, shows));
  CHECK(cl::new_game_level("alias newgamex \"map e1m1\"\nalias newgame \"map e1m2\"", map, shows));
  CHECK(map == "e1m2" && shows.empty());
  CHECK(!cl::new_game_level("alias newgame \"echo hi\"", map, shows));
  CHECK(!cl::new_game_level("alias newgame \"map end.cin+victory.pcx\"", map, shows));
}

// `map <name>` in a window that set no rules plays the game's single player, as the classic games'
// `deathmatch 0` at start does; the rules a line set last are read back (`deathmatch` alone).
TEST(map_with_no_rules_set_plays_the_single_player) {
  cl::GameContent c;
  cl::SearchPath files;
  std::string error;
  CHECK_MSG(
      cl::load_programs(cl::adapter_of(shooters_edge::profiles::q1_game()), files, "", c, error),
      error);  // the deathmatch program
  ge::quakec::Progs campaign;
  CHECK_MSG(shooters_edge::server::build_campaign_stub(campaign, error), error);
  c.campaign = &campaign;
  c.own_campaign = {};  // the pack's program, which needs no server game of its own here
  c.start_map = "start";
  cl::Listen alone;
  CHECK_MSG(cl::start_map(alone, c, stub_map("first"), error), error);
  CHECK(alone.campaign_host != nullptr);
  CHECK(!cl::listen_rules_set(alone.opt) || alone.opt.console.back() == "deathmatch 0");
  cl::Listen match;
  match.opt.console.emplace_back("deathmatch 1");  // the player's own, after the default
  CHECK(cl::listen_rules_set(match.opt));
  // The match's way: this test builds no server game for it, so it says so and starts none.
  CHECK(!cl::start_map(match, c, stub_map("first"), error));
  CHECK_MSG(error.find("server game") != std::string::npos, error);
  CHECK(match.campaign_host == nullptr);
  // nQuake's settings: a map named with no rules set is a deathmatch; the player's own rules, a
  // coop game and a pack turned off again still give the single player's.
  cl::ListenOptions pack;
  CHECK(cl::unasked_rules(pack) == "deathmatch 0");
  pack.match_unasked = true;
  cl::unasked_rules_line(pack);
  CHECK(!cl::listen_rules_set(pack) && !cl::wants_campaign(pack));
  pack.match_unasked = false;
  cl::unasked_rules_line(pack);
  CHECK(!cl::listen_rules_set(pack) && cl::wants_campaign(pack));
  pack.match_unasked = true;
  pack.console.emplace_back("coop 1");
  cl::unasked_rules_line(pack);
  CHECK(cl::wants_campaign(pack));
  pack.console.emplace_back("coop 0");
  cl::unasked_rules_line(pack);
  CHECK(!cl::wants_campaign(pack));
  pack.console.emplace_back("deathmatch 0");  // the player's, or `newgame`'s
  CHECK(cl::listen_rules_set(pack) && cl::wants_campaign(pack));
  match.opt.console = {"deathmatch 2", "deathmatch 1"};
  CHECK(cl::listen_setting(match.opt, "deathmatch", "0") == "1");
  CHECK(cl::listen_setting(match.opt, "coop", "0") == "0");
}

#if SE_BUILT_Q2  // Quake II's install
// Quake III Arena's install is known for what it is. Until its game rows are here it is listed and
// never opened; once they are (`plays`), it opens like the others and this test's second half
// says nothing.
TEST(a_game_found_before_its_rules_are_here_is_listed_and_not_opened) {
  namespace cc = ge::classic::content;
  const cc::Profile* q3 = cc::find_profile("q3");
  CHECK(q3 != nullptr);
  if (q3 == nullptr) return;
  const fs::path root = fresh("q3");
  write(root / "baseq3" / "pak0.pk3", ge::vfs::write_stored_zip({{"maps/q3dm1.bsp", {1}}}));
  std::string basedir, error;
  CHECK_MSG(cl::install_of(root.string(), &basedir, &error) == q3, error);
  CHECK(fs::equivalent(basedir, root));
  CHECK(cl::install_of((root / "baseq3").string(), &basedir, &error) == q3);  // its base folder
  CHECK(cl::game_of(root.string(), *q3) == "baseq3");
  CHECK(cl::edition_of(root.string(), *q3) == cl::Edition::full);  // it has no part release here
  CHECK(cl::edition_words(cl::Edition::full, *q3) == "Full game");
  CHECK(cl::basedir_setting(q3->id) == "fs_basedir_q3");
  // Played: the rows with a game half of their own.
  CHECK(cl::plays(cc::q1_profile()) && cl::plays(*cc::find_profile("q2")));
  CHECK(cl::plays(*q3) == (shooters_edge::profiles::find_game("q3") != nullptr));
  CHECK(cl::not_played_words(*q3).starts_with("Quake III Arena is found"));
  if (cl::plays(*q3)) return;
  // Named by the setting: Shooter's Edge's own game opens, nothing is asked, and it says why.
  cl::BaseGame base;
  base.game = "q3";
  base.dirs["q3"] = root.string();
  cl::Args a;
  cl::choose_folder(a, base, "own");
  CHECK(!a.ask_install && a.basedir == "own" && a.profile != "q3");
  std::string seen, why;
  CHECK(cl::base_game_asked(base, &seen, &why).empty());
  CHECK_MSG(why == cl::not_played_words(*q3), why);
  // Opened by its folder: refused with the same words.
  CHECK(cl::played_install_of(root.string(), &basedir, &why) == nullptr);
  CHECK_MSG(why == cl::not_played_words(*q3), why);
  // SELECT GAME has no row for it.
  CHECK(cl::game_rows(base, "", "", {}, "").empty());
}
#endif

// The first start with no game's files: the note names every game this build plays, or the one.
TEST(the_first_start_note_names_the_games_this_build_plays) {
  const std::string note = cl::first_run_note();
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
    if (cl::plays(p)) CHECK_MSG(note.find(p.what) != std::string::npos, note);
  CHECK_MSG(note.find("ADD GAME") != std::string::npos, note);
}
