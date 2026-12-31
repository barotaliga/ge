// A classic install's configs run in its own order
// (games/shooters_edge/client/content/install_configs.hpp) over an install written here, laid out
// as the bundle lays it out: default.cfg, then autoexec.cfg and the client folder's
// configs/config.cfg, autoexec.cfg again, the window's own saved config, the command line's +set
// pairs, then its other + commands; `exec configs/config.cfg` reaching the client folder; the
// settings this game lacks passed over and counted; and the engine's order (default, the window's
// config, autoexec) when the install has no main config. Quake II's: its config.cfg (q2config.cfg
// on Windows), autoexec.cfg of the base folder then the mod's, postexec.cfg, the window's config,
// the command line, then postinit.cfg.
//
// ge:summary Tests a classic install's configs run in its order, unknown settings counted
// ge:keywords test shooters-edge install-configs start_configs config_dirs autoexec config-order
// ge:skill shooter console testing
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/cfg.hpp"
#include "console/console.hpp"
#include "shooter/controls.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/install_configs.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;

namespace {

void write(const fs::path& p, const std::string& text) {
  fs::create_directories(p.parent_path());
  std::ofstream f(p, std::ios::binary);
  f << text;
}

const ge::classic::content::Profile& first() { return ge::classic::content::kProfiles[0]; }
const std::string kGame(first().multiplayer_dir);
const std::string kClient = std::string("ezqu") + "ake";

// A console whose `mark <word>` keeps the words in order.
struct Marks {
  ge::console::Console con;
  std::vector<std::string> seen;
  Marks() {
    con.add_command("mark", "", [this](ge::console::Console&, const ge::console::Args& a) {
      seen.push_back(a.size() > 1 ? a[1] : "");
    });
  }
};

std::string joined(const std::vector<std::string>& v) {
  std::string s;
  for (const std::string& w : v) s += (s.empty() ? "" : ",") + w;
  return s;
}

}  // namespace

TEST(an_install_s_configs_run_in_its_bundled_client_s_order) {
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs";
  ge::test::clear_dir(root);
  write(root / "id1" / "pak0.pak", "");
  write(root / kGame / "default.cfg", "mark default\n");
  write(root / kGame / "autoexec.cfg", "mark autoexec\n");
  write(root / kClient / "configs" / "config.cfg", "mark main\nhud_a_setting_we_lack 1\n");
  write(cl::settings_dir(root.string(), kGame) / "config.cfg", "mark own\n");
  Marks m;
  m.con.set_search_path(cl::config_dirs(root.string(), kGame, first()));
  const cl::ConfigsRun ran = cl::start_configs(m.con, root.string(), kGame, first(),
                                               {"+mark", "plus", "+set", "seen_set", "1"});
  CHECK_MSG(joined(m.seen) == "default,autoexec,main,autoexec,own,plus", joined(m.seen));
  CHECK(ran.passed_over == 1);
  CHECK(ran.files.size() == 5);
  // The install's own autoexec reaches the client folder's configs through `exec`.
  write(root / kGame / "autoexec.cfg", "exec configs/preset.cfg\n");
  write(root / kClient / "configs" / "preset.cfg", "mark preset\n");
  Marks again;
  again.con.set_search_path(cl::config_dirs(root.string(), kGame, first()));
  cl::start_configs(again.con, root.string(), kGame, first(), {});
  CHECK_MSG(joined(again.seen) == "default,preset,main,preset,own", joined(again.seen));
}

TEST(what_default_cfg_sets_is_the_game_s_default_and_the_player_s_choice_stands_over_it) {
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_defaults";
  ge::test::clear_dir(root);
  write(root / "id1" / "pak0.pak", "");
  write(root / kGame / "default.cfg", "always_run 0\nnick Shipped\n");
  const fs::path own = cl::settings_dir(root.string(), kGame) / "config.cfg";
  const auto make = [&root](Marks& m) {
    m.con.cvars().add({.name = "always_run", .fallback = "1", .flags = ge::console::kArchive});
    m.con.cvars().add({.name = "nick",
                       .fallback = "player",
                       .flags = ge::console::kArchive,
                       .kind = ge::console::CvarKind::text});
    m.con.set_search_path(cl::config_dirs(root.string(), kGame, first()));
  };
  const auto value = [](const Marks& m, const char* name) {
    return m.con.cvars().find(name)->value;
  };
  // The game's own values are in force, and none of them is saved as the player's.
  Marks fresh;
  make(fresh);
  cl::start_configs(fresh.con, root.string(), kGame, first(), {});
  CHECK(value(fresh, "always_run") == "0");
  CHECK(value(fresh, "nick") == "Shipped");
  const std::string untouched = fresh.con.save_text({.binds = false});
  CHECK_MSG(untouched.find("always_run") == std::string::npos, untouched);
  CHECK_MSG(untouched.find("nick") == std::string::npos, untouched);
  // The player's choice is kept, the setting's registered default among them.
  fresh.con.execute("always_run 1\n");
  write(own, fresh.con.save_text({.binds = false}));
  Marks again;
  make(again);
  cl::start_configs(again.con, root.string(), kGame, first(), {});
  CHECK(value(again, "always_run") == "1");
  CHECK(value(again, "nick") == "Shipped");
  // The game loaded in a running window: its default.cfg leaves the player's choice alone.
  fs::remove(own);
  Marks running;
  make(running);
  running.con.execute("always_run 1\n");
  cl::run_game_settings(running.con, root.string(), kGame, first(), {});
  CHECK(value(running, "always_run") == "1");
  CHECK(value(running, "nick") == "Shipped");
  // A choice that is also the game's default stays the player's in the next game.
  Marks same;
  make(same);
  same.con.execute("always_run 0\n");
  cl::run_game_settings(same.con, root.string(), kGame, first(), {});
  same.con.cvars().begin_defaults();
  same.con.cvars().keep_defaults();
  CHECK(value(same, "always_run") == "0");
  CHECK(value(same, "nick") == "player");
}

TEST(q2_s_install_runs_its_client_s_order) {
  const ge::classic::content::Profile& two = ge::classic::content::kProfiles[1];
  const std::string base(two.base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_two";
  ge::test::clear_dir(root);
  write(root / base / "pak0.pak", "");
#ifdef _WIN32
  write(root / base / "q2config.cfg", "mark main\n");
  write(root / base / "config.cfg", "mark other\n");
#else
  write(root / base / "config.cfg", "mark main\n");
  write(root / base / "q2config.cfg", "mark other\n");
#endif
  write(root / base / "autoexec.cfg", "mark autoexec\n");
  write(root / base / "postexec.cfg", "mark postexec\n");
  write(root / base / "postinit.cfg", "mark postinit\n");
  write(root / "ctf" / "autoexec.cfg", "mark mod\n");
  write(cl::settings_dir(root.string(), base) / "config.cfg", "mark own\n");
  Marks m;
  m.con.set_search_path(cl::config_dirs(root.string(), base, two));
  cl::start_configs(m.con, root.string(), base, two, {"+mark", "plus"});
  CHECK_MSG(joined(m.seen) == "main,autoexec,postexec,own,plus,postinit", joined(m.seen));
  // A mod: its main config before the base folder's, the base folder's autoexec.cfg then its own.
  write(root / "ctf" / "config.cfg", "mark modmain\n");
  Marks mod;
  mod.con.set_search_path(cl::config_dirs(root.string(), "ctf", two));
  cl::start_configs(mod.con, root.string(), "ctf", two, {});
  CHECK_MSG(joined(mod.seen) == "modmain,autoexec,mod,postexec,postinit", joined(mod.seen));
}

TEST(q3_starts_safe_without_its_saved_settings_when_the_command_line_says_safe) {
  const ge::classic::content::Profile* three = ge::classic::content::find_profile("q3");
  CHECK(three != nullptr);
  if (three == nullptr) return;
  const std::string base(three->base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_three";
  ge::test::clear_dir(root);
  write(root / base / "pak0.pk3", "");
  write(root / base / "q3config.cfg", "mark main\n");
  write(root / base / "autoexec.cfg", "mark autoexec\n");
  write(cl::settings_dir(root.string(), base) / "config.cfg", "mark own\n");
  Marks plain;
  plain.con.set_search_path(cl::config_dirs(root.string(), base, *three));
  CHECK(!cl::start_configs(plain.con, root.string(), base, *three, {"+mark", "plus"}).safe);
  CHECK_MSG(joined(plain.seen) == "main,autoexec,own,plus", joined(plain.seen));
  // `+safe`: no saved settings, the line itself not run; `cvar_restart` the same, once.
  Marks safe;
  safe.con.set_search_path(cl::config_dirs(root.string(), base, *three));
  CHECK(cl::start_configs(safe.con, root.string(), base, *three, {"+SAFE", "+mark", "plus"}).safe);
  CHECK_MSG(joined(safe.seen) == "autoexec,plus", joined(safe.seen));
  std::vector<std::string> words = {"+cvar_restart", "now", "+map", "q3dm17", "+safe"};
  CHECK(cl::take_safe_line(words));
  CHECK(joined(words) == "+map,q3dm17,+safe");
  std::vector<std::string> none = {"+map", "safe"};
  CHECK(!cl::take_safe_line(none) && none.size() == 2);
}

TEST(a_games_second_program_fills_the_keys_its_first_leaves_free) {
  const ge::classic::content::Profile* game = ge::classic::content::find_profile("rtcw");
  CHECK(game != nullptr);
  if (game == nullptr) return;
  const std::string base(game->base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_second";
  ge::test::clear_dir(root);
  const auto pack = [&](const char* name, const std::string& config) {
    const std::vector<uint8_t> zip = ge::vfs::write_stored_zip(
        {{"default.cfg", std::vector<uint8_t>(config.begin(), config.end())}});
    write(root / base / name, std::string(zip.begin(), zip.end()));
  };
  pack("pak0.pk3", "unbindall\nbind n notebook\nbind x \"+kick\"\n");
  pack("mp_pak0.pk3",
       "unbindall\nseta mp_only 1\nbind n nothing\nbind l OpenLimboMenu\n"
       "bind v \"mp_QuickMessage\"\n");
  Marks m;
  m.con.set_search_path(cl::config_dirs(root.string(), base, *game));
  cl::start_configs(m.con, root.string(), base, *game, {});
  const auto bound = [&](const char* key) {
    return m.con.binds().get(ge::console::BindMode::game, key);
  };
  CHECK(bound("n") == "notebook" && bound("x") == "+kick");  // the first program's own stand
  CHECK_MSG(bound("l") == "OpenLimboMenu", bound("l"));
  CHECK(bound("v") == "mp_QuickMessage");
  CHECK(m.con.cvars().find("mp_only") == nullptr);  // its keys alone
  // The game's defaults, not the player's choice: nothing of them is saved.
  CHECK(m.con.binds().changes().empty());
  ge::test::clear_dir(root);
}

TEST(q3_starts_on_its_logo_film_and_the_intro_once_when_no_command_is_given) {
  const ge::classic::content::Profile* three = ge::classic::content::find_profile("q3");
  if (three == nullptr) return;
  const std::string base(three->base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_films";
  ge::test::clear_dir(root);
  write(root / base / "pak0.pk3", "");
  Marks m;
  m.con.cvars().add(
      {.name = "com_introplayed", .fallback = "0", .kind = ge::console::CvarKind::boolean});
  std::vector<std::string> ran;
  m.con.add_command("cinematic", "", [&ran](ge::console::Console&, const ge::console::Args& a) {
    ran.push_back(a.size() > 1 ? a[1] : "");
  });
  // The first start: the logo, then the intro, and the intro marked as shown.
  CHECK(cl::start_configs(m.con, root.string(), base, *three, {"+set", "r_mode", "4"}).films ==
        "idlogo.RoQ+intro.RoQ");
  CHECK(m.con.cvars().find("com_introplayed")->value == "1");
  m.con.run();
  CHECK(ran.size() == 1 && ran[0] == "idlogo.RoQ+intro.RoQ");
  // The next: the logo alone; a command given (a map, a join): no film at all.
  CHECK(cl::start_configs(m.con, root.string(), base, *three, {}).films == "idlogo.RoQ");
  CHECK(cl::start_configs(m.con, root.string(), base, *three, {"+map", "q3dm17"}).films.empty());
  CHECK(cl::commands_given({"+seta", "name", "x", "+connect", "host"}));
  CHECK(!cl::commands_given({"+SETA", "name", "x", "+set", "a", "1"}));
  // Another game's order plays none.
  CHECK(cl::start_configs(m.con, root.string(), kGame, first(), {}).films.empty());
  const std::vector<std::string_view> films = cl::split_films("idlogo.RoQ++intro.RoQ+");
  CHECK(films.size() == 2 && films[0] == "idlogo.RoQ" && films[1] == "intro.RoQ");
}

TEST(rtcw_opens_on_its_intro_once_and_has_no_logo) {
  const ge::classic::content::Profile* game = ge::classic::content::find_profile("rtcw");
  if (game == nullptr) return;
  const auto& single = ge::classic::content::load_order_of(*game, false);
  const auto& multi = ge::classic::content::load_order_of(*game, true);
  Marks m;
  m.con.cvars().add(
      {.name = "com_introplayed", .fallback = "0", .kind = ge::console::CvarKind::boolean});
  CHECK(cl::start_films(m.con, multi).empty());  // the matches' program: none, and none marked
  CHECK(m.con.cvars().find("com_introplayed")->value == "0");
  CHECK(cl::start_films(m.con, single) == "wolfintro.RoQ");
  CHECK(cl::start_films(m.con, single).empty());
}

TEST(a_game_change_runs_quake_ii_s_autoexecs_after_its_settings_when_fs_autoexec_is_on) {
  const ge::classic::content::Profile& two = ge::classic::content::kProfiles[1];
  const std::string base(two.base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_change";
  ge::test::clear_dir(root);
  write(root / base / "pak0.pak", "");
  write(root / base / "default.cfg", "mark default\n");
  write(root / base / "autoexec.cfg", "mark autoexec\n");
  write(root / base / "postexec.cfg", "mark postexec\n");
  write(root / "ctf" / "autoexec.cfg", "mark mod\n");
  write(cl::settings_dir(root.string(), "ctf") / "config.cfg", "mark own\n");
  // A game without `fs_autoexec` (Quake's): its default.cfg and its own settings.
  Marks q1;
  q1.con.set_search_path(cl::config_dirs(root.string(), "ctf", two));
  CHECK(cl::run_game_settings(q1.con, root.string(), "ctf", two));
  CHECK_MSG(joined(q1.seen) == "default,own", joined(q1.seen));
  // Quake II's, on: its settings, the base folder's autoexec then the mod's, postexec.
  Marks on;
  on.con.cvars().add({.name = "fs_autoexec", .fallback = "1"});
  on.con.set_search_path(cl::config_dirs(root.string(), "ctf", two));
  cl::run_game_settings(on.con, root.string(), "ctf", two);
  CHECK_MSG(joined(on.seen) == "default,own,autoexec,mod,postexec", joined(on.seen));
  // Off: its settings alone again.
  Marks off;
  off.con.cvars().add({.name = "fs_autoexec", .fallback = "0"});
  off.con.set_search_path(cl::config_dirs(root.string(), "ctf", two));
  cl::run_game_settings(off.con, root.string(), "ctf", two);
  CHECK_MSG(joined(off.seen) == "default,own", joined(off.seen));
  // fs_default 0: no default.cfg, on a game change and at start-up.
  Marks bare;
  bare.con.cvars().add({.name = "fs_default", .fallback = "0"});
  bare.con.set_search_path(cl::config_dirs(root.string(), "ctf", two));
  cl::run_game_settings(bare.con, root.string(), "ctf", two);
  CHECK_MSG(joined(bare.seen) == "own", joined(bare.seen));
}

TEST(fs_default_on_the_command_line_keeps_default_cfg_from_the_start) {
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_nodefault";
  ge::test::clear_dir(root);
  write(root / "id1" / "pak0.pak", "");
  write(root / kGame / "default.cfg", "mark default\n");
  write(root / kGame / "autoexec.cfg", "mark autoexec\n");
  write(root / kClient / "configs" / "config.cfg", "mark main\n");
  Marks m;
  m.con.cvars().add({.name = "fs_default", .fallback = "1"});
  m.con.set_search_path(cl::config_dirs(root.string(), kGame, first()));
  cl::start_configs(m.con, root.string(), kGame, first(), {"+set", "fs_default", "0"});
  CHECK_MSG(joined(m.seen) == "autoexec,main,autoexec", joined(m.seen));
}

TEST(q2_s_default_cfg_comes_from_its_pack_keeping_the_console_keys) {
  const ge::classic::content::Profile& two = ge::classic::content::kProfiles[1];
  const std::string base(two.base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_pack";
  ge::test::clear_dir(root);
  std::vector<uint8_t> pack;
  std::string error;
  const std::string defaults = "unbindall\nmark packdefault\n";
  CHECK_MSG(
      ge::vfs::write_pak({{"default.cfg", {defaults.begin(), defaults.end()}}}, &pack, &error),
      error);
  fs::create_directories(root / base);
  std::ofstream(root / base / "pak0.pak", std::ios::binary)
      .write(reinterpret_cast<const char*>(pack.data()), std::streamsize(pack.size()));
  Marks m;
  m.con.binds().set(ge::console::BindMode::game, "nonus", "toggleconsole");
  m.con.binds().set(ge::console::BindMode::game, "x", "mark x");
  m.con.set_search_path(cl::config_dirs(root.string(), base, two));
  const cl::ConfigsRun ran = cl::start_configs(m.con, root.string(), base, two, {});
  CHECK_MSG(joined(m.seen) == "packdefault", joined(m.seen));
  CHECK(!ran.files.empty() && ran.files[0].find("pak0.pak") != std::string::npos);
  CHECK(m.con.binds().get(ge::console::BindMode::game, "nonus") == "toggleconsole");  // kept
  CHECK(m.con.binds().get(ge::console::BindMode::game, "x").empty());  // the pack's unbindall
}

// An install's own config that starts with `unbindall` (every classic game writes one) leaves
// the console's key closing the console again, at start-up and on a game change; its own binds
// stand.
TEST(a_config_s_unbindall_keeps_the_console_key_in_the_console) {
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_unbindall";
  ge::test::clear_dir(root);
  write(root / "id1" / "pak0.pak", "");
  write(root / kGame / "default.cfg", "unbindall\nbind ` toggleconsole\nmark default\n");
  write(root / kClient / "configs" / "config.cfg", "unbindall\nbind x \"mark x\"\nmark main\n");
  using ge::console::BindMode;
  for (const bool change : {false, true}) {
    Marks m;  // the console view's own keys, in both modes
    for (const BindMode mode : {BindMode::game, BindMode::console})
      for (const char* key : {"`", "nonus"}) m.con.binds().set(mode, key, "toggleconsole");
    m.con.set_search_path(cl::config_dirs(root.string(), kGame, first()));
    if (change)
      cl::run_game_settings(m.con, root.string(), kGame, first());
    else
      cl::start_configs(m.con, root.string(), kGame, first(), {});
    CHECK_MSG(!m.seen.empty(), joined(m.seen));
    CHECK(m.con.binds().get(BindMode::console, "`") == "toggleconsole");
    CHECK(m.con.binds().get(BindMode::console, "nonus") == "toggleconsole");
    CHECK_MSG(m.con.binds().get(BindMode::game, "`") == "toggleconsole",
              std::string(change ? "change: " : "start: ") + joined(m.seen));
  }
}

// A pack's default.cfg that moves on the arrows (A looks up, the right button sidesteps) leaves
// the window's move keys, its number keys, its lookspring and always run as they were, and F12
// takes a screenshot; its other keys and its mouse speed stand.
TEST(q2_s_pack_defaults_keep_the_window_s_move_keys) {
  const ge::classic::content::Profile& two = ge::classic::content::kProfiles[1];
  const std::string base(two.base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_moves";
  ge::test::clear_dir(root);
  std::vector<uint8_t> pack;
  std::string error;
  const std::string defaults =
      "unbindall\nbind a +lookup\nbind mouse2 +strafe\nbind up +forward\nbind 7 \"use Rocket "
      "Launcher\"\nset sensitivity 3\n"
      "set lookspring 1\nset cl_run\t\t\t0\n";
  CHECK_MSG(
      ge::vfs::write_pak({{"default.cfg", {defaults.begin(), defaults.end()}}}, &pack, &error),
      error);
  fs::create_directories(root / base);
  std::ofstream(root / base / "pak0.pak", std::ios::binary)
      .write(reinterpret_cast<const char*>(pack.data()), std::streamsize(pack.size()));
  ge::console::Console con;
  ge::shooter::Controls c;
  ge::shooter::add_control_cvars(con, c);
  con.binds().set(ge::console::BindMode::game, "a", "+moveleft");
  con.binds().set(ge::console::BindMode::game, "mouse2", "+jump");
  con.binds().set(ge::console::BindMode::game, "7", "weapon 7");
  con.set_search_path(cl::config_dirs(root.string(), base, two));
  (void)cl::start_configs(con, root.string(), base, two, {});
  CHECK(con.binds().get(ge::console::BindMode::game, "a") == "+moveleft");
  CHECK(con.binds().get(ge::console::BindMode::game, "mouse2") == "+jump");
  CHECK(con.binds().get(ge::console::BindMode::game, "up") == "+forward");
  CHECK(con.binds().get(ge::console::BindMode::game, "7") ==
        "weapon 7");  // the window's number key
  // F12 takes a screenshot in every game, over the pack's unbindall.
  CHECK(con.binds().get(ge::console::BindMode::game, "f12") == "screenshot");
  CHECK(!c.lookspring);  // the window's own default kept over the pack's lookspring 1
  CHECK(c.run);          // and always run over its cl_run 0
  const std::string saved = con.save_text({.binds = false});
  CHECK_MSG(saved.find("lookspring") == std::string::npos, saved);  // and not the player's choice
  CHECK_MSG(saved.find("cl_run") == std::string::npos, saved);
  // A player who chose to walk walks again at the next start.
  con.execute("cl_run 0\n");
  write(cl::settings_dir(root.string(), base) / "config.cfg", con.save_text({.binds = false}));
  ge::console::Console again;
  ge::shooter::Controls walks;
  ge::shooter::add_control_cvars(again, walks);
  again.set_search_path(cl::config_dirs(root.string(), base, two));
  (void)cl::start_configs(again, root.string(), base, two, {});
  CHECK(!walks.run);
  // Its mouse speed is a classic config's number: 3 times 0.022 degrees a count.
  CHECK(std::fabs(ge::shooter::yaw_per_count(c) - 0.066) < 1e-9);
  ge::input::InputState in;
  in.mouse.dx = 10;
  ge::shooter::Vec3f view{};
  const ge::shooter::Moves m = ge::shooter::button_moves(c);
  ge::shooter::turn_view(in, m, c, 0.01, view);
  CHECK(!m.strafe && std::fabs(view.y - (360 - 0.66)) < 1e-3);
  CHECK(ge::shooter::read_controls(m, in, c).side == 0);
}

TEST(with_no_main_config_the_engine_s_order_runs) {
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_bare";
  ge::test::clear_dir(root);
  write(root / "id1" / "pak0.pak", "");
  write(root / "id1" / "autoexec.cfg", "mark autoexec\n");
  write(cl::settings_dir(root.string(), "id1") / "config.cfg", "mark own\nno_such_setting 2\n");
  Marks m;
  m.con.set_search_path(cl::config_dirs(root.string(), "id1", first()));
  const cl::ConfigsRun ran = cl::start_configs(m.con, root.string(), "id1", first(), {});
  CHECK_MSG(joined(m.seen) == "own,autoexec", joined(m.seen));
  CHECK(ran.passed_over == 1);
}

TEST(the_host_s_own_words_come_back_after_the_configs_run) {
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_host";
  ge::test::clear_dir(root);
  write(root / "id1" / "pak0.pak", "");
  write(root / kGame / "autoexec.cfg", "a_word_nobody_knows\n");
  Marks m;
  int host = 0;
  m.con.set_unknown([&host](const ge::console::Args&) { return ++host > 0; });
  m.con.set_search_path(cl::config_dirs(root.string(), kGame, first()));
  const cl::ConfigsRun ran = cl::start_configs(m.con, root.string(), kGame, first(), {});
  CHECK(ran.passed_over == 1 && host == 0);  // counted while the files ran
  m.con.execute("another_word");
  CHECK(host == 1);  // the host's handler is back
}

namespace {

void write_pack(const fs::path& file,
                const std::vector<std::pair<std::string, std::string>>& files) {
  std::vector<std::pair<std::string, std::vector<uint8_t>>> in;
  in.reserve(files.size());
  for (const auto& [name, text] : files)
    in.emplace_back(name, std::vector<uint8_t>(text.begin(), text.end()));
  std::vector<uint8_t> pack;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(in, &pack, &error), error);
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary)
      .write(reinterpret_cast<const char*>(pack.data()), std::streamsize(pack.size()));
}

}  // namespace

// A Quake mission pack's own default.cfg, inside its pack, runs as what it adds to the base game's
// (its keys for the new weapons, its aliases); the lines both share do not run again, and the
// window's own layout stands.
TEST(a_quake_mod_s_pack_default_cfg_runs_what_it_adds_to_the_base_s) {
  const std::string base(first().base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_mod";
  ge::test::clear_dir(root);
  write_pack(root / base / "pak0.pak",
             {{"default.cfg", "unbindall\nmark base\nbind 0 \"impulse 0\"\n"}});
  write_pack(root / "hipnotic" / "pak0.pak",
             {{"default.cfg",
               "unbindall\nmark  base\nbind 9 \"impulse 225\"\nbind 0 \"impulse "
               "226\"\nalias zoom \"fov 10\"\n"}});
  Marks m;
  m.con.binds().set(ge::console::BindMode::game, "w", "+forward");
  m.con.set_search_path(cl::config_dirs(root.string(), "hipnotic", first()));
  cl::start_configs(m.con, root.string(), "hipnotic", first(), {});
  CHECK_MSG(m.seen.empty(), joined(m.seen));  // the shared lines did not run
  CHECK(m.con.binds().get(ge::console::BindMode::game, "9") == "impulse 225");
  CHECK(m.con.binds().get(ge::console::BindMode::game, "0") == "impulse 226");
  CHECK(m.con.binds().get(ge::console::BindMode::game, "w") == "+forward");  // no unbindall
  // The base folder played: nothing of the mod's.
  Marks b;
  b.con.set_search_path(cl::config_dirs(root.string(), base, first()));
  cl::start_configs(b.con, root.string(), base, first(), {});
  CHECK(b.con.binds().get(ge::console::BindMode::game, "9").empty());
  ge::test::clear_dir(root);
}

// A mission pack's own quake.rc names the recordings its title plays; the base folder's list is
// the game's own.
TEST(a_mod_s_quake_rc_names_the_title_s_demos) {
  const std::string base(first().base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_demos";
  ge::test::clear_dir(root);
  write_pack(root / base / "pak0.pak", {{"quake.rc", "startdemos demo1 demo2 demo3\n"}});
  write_pack(root / "hipnotic" / "pak0.pak",
             {{"quake.rc",
               "// Included\nteamplay 0?Hipnotic\nexec default.cfg\n"
               "startdemos hipdemo1 hipdemo2 hipdemo3 hipdemo4\n"}});
  fs::create_directories(root / "plain");
  CHECK_MSG(cl::mod_startdemos(root.string(), "hipnotic", first()) ==
                "hipdemo1 hipdemo2 hipdemo3 hipdemo4",
            cl::mod_startdemos(root.string(), "hipnotic", first()));
  CHECK(cl::mod_startdemos(root.string(), base, first()).empty());
  CHECK(cl::mod_startdemos(root.string(), "plain", first()).empty());
  write(root / "plain" / "quake.rc", "startdemos own1\n");
  CHECK(cl::mod_startdemos(root.string(), "plain", first()) == "own1");
  ge::test::clear_dir(root);
}

// Quake II's pack names its first map in an `alias newgame` line, which the window reads itself:
// with the game's own `newgame` command already there (another game loaded first), the line is
// passed over, never refused with an error, and the command stays the one that runs.
TEST(q2_s_pack_newgame_alias_is_left_to_the_window_s_own_command) {
  const ge::classic::content::Profile& two = ge::classic::content::kProfiles[1];
  const std::string base(two.base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_newgame";
  ge::test::clear_dir(root);
  write_pack(root / base / "pak0.pak",
             {{"default.cfg",
               "mark before\nalias   newgame \" killserver ; map *ntro.cin+base1\"\n"
               "alias d1 \"mark d1\"\nmark after\n"}});
  Marks m;
  m.con.add_command("newgame", "", [&m](ge::console::Console&, const ge::console::Args&) {
    m.seen.emplace_back("own");
  });
  m.con.set_search_path(cl::config_dirs(root.string(), base, two));
  cl::start_configs(m.con, root.string(), base, two, {});
  CHECK_MSG(m.con.problems().empty(), m.con.problems().front().what);
  CHECK(m.con.aliases().count("newgame") == 0);
  CHECK(m.con.aliases().count("d1") == 1);  // the pack's other aliases stand
  m.con.append("newgame\n");
  m.con.run();
  CHECK_MSG(joined(m.seen) == "before,after,own", joined(m.seen));
}

// A Quake II mission pack names its title's recordings in its own default.cfg's demo aliases,
// the cinematics between them skipped.
TEST(a_quake_ii_pack_s_default_cfg_names_the_title_s_demos) {
  const ge::classic::content::Profile& q2 = *ge::classic::content::find_profile("q2");
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_q2_demos";
  ge::test::clear_dir(root);
  write_pack(root / std::string(q2.base_dir) / "pak0.pak", {{"default.cfg", "bind w +forward\n"}});
  write_pack(root / "xatrix" / "pak0.pak",
             {{"default.cfg",
               "//\tDEMO STUFF\r\nalias   d1      \"demomap idlog.cin ; set nextserver d2\"\r\n"
               "alias   d2      \"demomap xdemo1.dm2 ; set nextserver d3\"\r\n"
               "alias\td4\t\"demomap xdemo2.dm2 ; set nextserver d1\"\r\n"}});
  CHECK_MSG(cl::mod_startdemos(root.string(), "xatrix", q2, "q2demo1") == "xdemo1 xdemo2",
            cl::mod_startdemos(root.string(), "xatrix", q2, "q2demo1"));
  fs::create_directories(root / "plain");
  CHECK(cl::mod_startdemos(root.string(), "plain", q2, "q2demo1") == "q2demo1");
  ge::test::clear_dir(root);
}

// The series' one config keeps only the keys the player changed: Quake II's own defaults (its
// weapons on 1, SPACE on +moveup) never reach Quake, whose own defaults stand under the player's
// one change, at the start and when the game changes to Quake II again.
TEST(the_series_config_keeps_the_player_s_binds_never_a_game_s_defaults) {
  const ge::classic::content::Profile& two = ge::classic::content::kProfiles[1];
  const std::string base(two.base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_binds";
  ge::test::clear_dir(root);
  write(root / base / "pak0.pak", "");
  write(root / base / "default.cfg", "unbindall\nbind 1 \"use Blaster\"\nbind space +moveup\n");
  write(root / "id1" / "pak0.pak", "");
  write(root / "id1" / "default.cfg",
        "unbindall\nbind 1 \"impulse 1\"\nbind space +jump\nbind tab +showscores\n");
  const fs::path series = root / "series" / "config.cfg";
  const cl::SeriesConfig run_series{{series}, {}, {}};
  const auto bound = [](const ge::console::Console& c, const char* key) {
    return c.binds().get(ge::console::BindMode::game, key);
  };
  {  // Quake II played: the player binds F to fire and unbinds SPACE; the settings saved.
    Marks q2;
    q2.con.set_search_path(cl::config_dirs(root.string(), base, two));
    (void)cl::start_configs(q2.con, root.string(), base, two, {}, run_series);
    CHECK(bound(q2.con, "1") == "use Blaster");
    q2.con.execute("bind f +attack");
    q2.con.execute("bind 1 \"use Shotgun\"");
    q2.con.execute("unbind space");
    CHECK(cl::save_settings(q2.con, series));
  }
  std::string text;
  {
    std::ifstream in(series, std::ios::binary);
    text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  }
  CHECK_MSG(text.find("unbindall") == std::string::npos, text);
  CHECK_MSG(text.find("+moveup") == std::string::npos, text);  // its default, never written
  CHECK_MSG(text.find("bind f \"+attack\"") != std::string::npos, text);
  CHECK_MSG(text.find("unbind space") != std::string::npos, text);
  // Quake then: its own keys, with the player's changes over them.
  Marks q1;
  q1.con.set_search_path(cl::config_dirs(root.string(), "id1", first()));
  (void)cl::start_configs(q1.con, root.string(), "id1", first(), {}, run_series);
  CHECK(bound(q1.con, "tab") == "+showscores");
  CHECK(bound(q1.con, "f") == "+attack");
  CHECK(bound(q1.con, "space").empty());       // the player unbound it
  CHECK(bound(q1.con, "1") == "use Shotgun");  // the player's own, whatever the game
  // Back to Quake II in the same session: its defaults, the player's changes still over them.
  q1.con.execute("bind g +jump");
  q1.con.set_search_path(cl::config_dirs(root.string(), base, two));
  (void)cl::run_game_settings(q1.con, root.string(), base, two);
  CHECK(bound(q1.con, "tab").empty());  // Quake's default left behind
  CHECK(bound(q1.con, "g") == "+jump");
  CHECK(bound(q1.con, "f") == "+attack");
  CHECK(bound(q1.con, "1") == "use Shotgun");
  CHECK(bound(q1.con, "space").empty());
  // RESET TO DEFAULTS: the loaded game's own keys again, none of the player's (this console has
  // none of the window's own, so the pack's number keys stand).
  cl::reset_binds(q1.con);
  CHECK(bound(q1.con, "space") == "+moveup");
  CHECK(bound(q1.con, "1") == "use Blaster");
  CHECK(bound(q1.con, "f").empty());
  CHECK(q1.con.binds().changes().empty());
}

// SETTINGS EACH GAME KEEPS FOR ITSELF (docs/console.md): a config saved while the games shared them
// gives the demo folders to Quake and the player's looks to every game; after one save of each
// game the shared file has none of them, and what one game sets another never sees.
TEST(each_game_keeps_its_own_demo_folders_and_looks_out_of_the_shared_config) {
  namespace con = ge::console;
  const ge::classic::content::Profile& two = ge::classic::content::kProfiles[1];
  const std::string base(two.base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_own";
  ge::test::clear_dir(root);
  write(root / base / "pak0.pak", "");
  write(root / "id1" / "pak0.pak", "");
  const fs::path series = root / "series" / "config.cfg";
  write(series, "demo_folders \"/x\"\nskin \"ranger\"\nvolume_x 3\n");
  const cl::SeriesConfig run_series{{series}, {}, {}};
  const auto open = [&](Marks& m, const std::string& scope,
                        const ge::classic::content::Profile& content) {
    con::Cvars& v = m.con.cvars();
    const auto text = [&v](const char* name, uint32_t flags) {
      v.add({.name = name,
             .fallback = "",
             .flags = con::kArchive | flags,
             .kind = con::CvarKind::text});
    };
    text("demo_folders", con::kPerGame);
    text("skin", con::kPerGame | con::kOldToAll);
    text("volume_x", 0);
    v.set_scope(scope);
    m.con.set_search_path(cl::config_dirs(root.string(), scope, content));
    (void)cl::start_configs(m.con, root.string(), scope, content, {}, run_series);
  };
  const auto value = [](const Marks& m, const char* name) {
    return m.con.cvars().find(name)->value;
  };
  const auto shared = [&series] {
    std::ifstream in(series, std::ios::binary);
    return std::string{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
  };
  {
    Marks q2;
    open(q2, base, two);
    CHECK(value(q2, "demo_folders").empty());
    CHECK(value(q2, "skin") == "ranger");
    CHECK(value(q2, "volume_x") == "3");
    // Typed, or in a config the player runs himself: this game's.
    write(root / "mine.cfg", "skin sarge\n");
    q2.con.exec_file((root / "mine.cfg").string());
    for (int n = 0; n < con::kMaxFrames && q2.con.pending(); ++n) q2.con.run();
    CHECK_MSG(value(q2, "skin") == "sarge", value(q2, "skin"));
    CHECK(cl::save_settings(q2.con, series));
    CHECK_MSG(shared().find("sarge") == std::string::npos, shared());
    q2.con.execute("skin grunt");
    CHECK(cl::save_settings(q2.con, series));
  }
  CHECK_MSG(shared().find("id1:demo_folders \"/x\"") != std::string::npos, shared());
  CHECK_MSG(shared().find("\ndemo_folders") == std::string::npos, shared());
  CHECK_MSG(shared().find("grunt") == std::string::npos, shared());
  {
    Marks q1;
    open(q1, "id1", first());
    CHECK(value(q1, "demo_folders") == "/x");
    CHECK(value(q1, "skin") == "ranger");
    CHECK(cl::save_settings(q1.con, series));
  }
  CHECK_MSG(shared().find("demo_folders") == std::string::npos, shared());
  CHECK_MSG(shared().find("volume_x") != std::string::npos, shared());
  {
    Marks q2, q1;
    open(q2, base, two);
    CHECK(value(q2, "skin") == "grunt" && value(q2, "demo_folders").empty());
    open(q1, "id1", first());
    CHECK(value(q1, "skin") == "ranger" && value(q1, "demo_folders") == "/x");
  }
}

// Older builds saved Quake II's own `cl_run 0` in the series' config, so every game walked. Such a
// file's is passed over; one the player chooses since is saved, and stands at the next start.
TEST(quake_ii_s_walk_in_an_older_save_is_not_the_player_s_choice) {
  const std::string base(ge::classic::content::kProfiles[2].base_dir);
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_run";
  ge::test::clear_dir(root);
  write(root / base / "default.cfg", "unbindall\n");
  const fs::path series = root / "series" / "config.cfg";
  write(series, std::string(ge::console::kSavedHeader) +
                    "\ncl_run       \"0\"  // Whether you always run.\nsensitivity \"5\"\n");
  const cl::SeriesConfig run_series{{series}, {}, {}};
  const auto runs = [&](const std::string& typed) {
    const ge::classic::content::Profile& three = ge::classic::content::kProfiles[2];
    Marks q3;
    ge::shooter::Controls hands;
    ge::shooter::add_control_cvars(q3.con, hands);
    q3.con.set_search_path(cl::config_dirs(root.string(), base, three));
    (void)cl::start_configs(q3.con, root.string(), base, three, {}, run_series);
    CHECK(hands.sensitivity == 5);
    const bool ran = hands.run;
    q3.con.execute(typed);
    CHECK(cl::save_settings(q3.con, series));
    return ran;
  };
  CHECK(runs(""));
  CHECK(runs("cl_run 0"));  // saved as his
  CHECK(!runs(""));
  CHECK(!runs("cl_run 1"));
  CHECK(runs(""));
}

// A key the player bound to a game's own spelling of a held button (Quake II's and Quake III's
// `+moveup`, their jump) is saved in our words (`+jump`), so Quake, whose `+moveup` only swims
// up, still jumps on it; a key bound to a word of our own is saved as it is.
TEST(a_bind_of_a_game_s_spelling_is_saved_as_the_command_it_runs) {
  const fs::path root = fs::temp_directory_path() / "ge_se_install_configs_spelling";
  ge::test::clear_dir(root);
  const fs::path series = root / "series" / "config.cfg";
  fs::create_directories(series.parent_path());
  Marks q3;
  q3.con.set_search_path({root});
  q3.con.add_command("+jump", "", [](ge::console::Console&, const ge::console::Args&) {});
  q3.con.add_command("-jump", "", [](ge::console::Console&, const ge::console::Args&) {});
  q3.con.add_command("+moveup", "", [](ge::console::Console&, const ge::console::Args&) {});
  q3.con.add_command("-moveup", "", [](ge::console::Console&, const ge::console::Args&) {});
  q3.con.binds().keep_defaults();
  {
    ge::console::CvarLayer game(q3.con.cvars(), "q3");
    q3.con.add_command_own("+moveup", "+jump");
    q3.con.add_command_own("-moveup", "-jump");
    q3.con.execute("bind space +moveup");
    q3.con.execute("bind ctrl +moveup");
    q3.con.execute("bind x \"mark x\"");
    CHECK(cl::save_settings(q3.con, series));
  }
  std::string text;
  {
    std::ifstream in(series, std::ios::binary);
    text.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  }
  CHECK_MSG(text.find("+moveup") == std::string::npos, text);
  CHECK_MSG(text.find("bind space \"+jump\"") != std::string::npos, text);
  CHECK_MSG(text.find("bind ctrl \"+jump\"") != std::string::npos, text);
  CHECK_MSG(text.find("bind x \"mark x\"") != std::string::npos, text);
  ge::test::clear_dir(root);
}
