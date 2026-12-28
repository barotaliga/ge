// Cvar layers: one name, one meaning. A name a later layer meets is the same setting (`same`),
// the game's own (`own`) or a clash; a layer dropped gives back what it replaced.
//
// ge:summary Tests cvar layers: same and own overlaps, clashes recorded, a dropped layer restored
// ge:keywords test cvar-layer layer drop_layer overlap clash same own retired per-game-cvar
// ge:skill console testing
#include <array>
#include <filesystem>

#include "check.hpp"
#include "console/catalog.hpp"
#include "console/console.hpp"
#include "console/cvar.hpp"
#include "console/words.hpp"
#include "temp_dir.hpp"

using namespace ge::console;

// A check the rest of the test stands on: fail and stop.
#define REQUIRE(cond) \
  do {                \
    if (!(cond)) {    \
      CHECK(cond);    \
      return;         \
    }                 \
  } while (0)

TEST(a_name_met_without_a_declaration_is_a_clash_not_a_merge) {
  Cvars cv;
  double engine = 0, game = 7;
  {
    CvarLayer l(cv, "engine");
    cv.bind({.name = "r_shadows", .fallback = "1", .help = "Shadows of the lights."}, &engine);
  }
  CvarLayer l(cv, "game:first");
  Cvar& c =
      cv.bind({.name = "r_shadows", .fallback = "0", .help = "A blob under each model."}, &game);
  CHECK(c.layer == "engine" && c.value == "1" && c.help == "Shadows of the lights.");
  CHECK(game == 7);  // never written: nothing merged
  REQUIRE(cv.clashes().size() == 1);
  const CvarClash& k = cv.clashes()[0];
  CHECK(k.name == "r_shadows" && k.earlier_layer == "engine" && k.layer == "game:first");
  const std::string line = clash_text(k);
  CHECK(line.find("r_shadows") != std::string::npos);
  CHECK(line.find("next:") != std::string::npos);
}

TEST(the_same_layer_twice_is_the_first_as_before) {
  Cvars cv;
  double a = 0, b = 0;
  cv.bind({.name = "x", .fallback = "1"}, &a);
  Cvar& c = cv.bind({.name = "x", .fallback = "2"}, &b);
  CHECK(c.value == "1" && a == 1 && b == 0);
  CHECK(cv.clashes().empty());
}

TEST(same_takes_the_games_default_writes_both_fields_and_keeps_a_players_value) {
  Cvars cv;
  double engine = -1, game = -1;
  {
    CvarLayer l(cv, "engine");
    cv.bind({.name = "fov", .fallback = "100", .help = "Across.", .min = 10, .max = 170}, &engine);
  }
  {
    CvarLayer l(cv, "game:first");
    Cvar& c = cv.bind({.name = "fov",
                       .fallback = "90",
                       .help = "The view across, degrees.",
                       .min = 10,
                       .max = 140,
                       .overlap = Overlap::same},
                      &game);
    CHECK(c.layer == "game:first" && c.value == "90" && c.fallback == "90");
    CHECK(engine == 90 && game == 90);
    CHECK(c.help == "The view across, degrees.");
    cv.set("fov", "160", Source::local);
    CHECK(c.value == "140" && engine == 140 && game == 140);  // the game's range
  }
  CHECK(cv.clashes().empty());
  // A player's value set before the game's layer came stays when it does.
  Cvars cv2;
  double e2 = 0;
  {
    CvarLayer l(cv2, "engine");
    cv2.bind({.name = "fov", .fallback = "100"}, &e2);
  }
  cv2.set("fov", "110", Source::local);
  CvarLayer l(cv2, "game:first");
  cv2.add({.name = "fov", .fallback = "90", .overlap = Overlap::same});
  CHECK(cv2.find("fov")->value == "110" && e2 == 110);
}

TEST(same_of_another_kind_is_a_clash) {
  Cvars cv;
  cv.add({.name = "crosshair", .fallback = "1", .kind = CvarKind::boolean});
  CvarLayer l(cv, "game:second");
  cv.add(
      {.name = "crosshair", .fallback = "ch1", .kind = CvarKind::text, .overlap = Overlap::same});
  REQUIRE(cv.clashes().size() == 1);
  CHECK(cv.clashes()[0].why.find("kind") != std::string::npos);
}

TEST(own_sets_the_earlier_aside_and_dropping_the_layer_brings_it_back) {
  Cvars cv;
  double engine = 0, game = 0;
  {
    CvarLayer l(cv, "engine");
    cv.bind({.name = "r_shadows", .fallback = "1", .help = "Shadows of the lights."}, &engine);
  }
  cv.set("r_shadows", "0.5", Source::local);
  CHECK(engine == 0.5);
  {
    CvarLayer l(cv, "game:first");
    Cvar& c = cv.bind({.name = "r_shadows",
                       .fallback = "0",
                       .help = "A blob under each model.",
                       .kind = CvarKind::boolean,
                       .overlap = Overlap::own},
                      &game);
    CHECK(c.layer == "game:first" && c.value == "0" && c.kind == CvarKind::boolean);
    cv.set("r_shadows", "1", Source::local);
    CHECK(game == 1 && engine == 0.5);  // the engine's field is not this setting
  }
  CHECK(cv.clashes().empty());
  CHECK(cv.drop_layer("game:first") == 1);
  const Cvar* back = cv.find("r_shadows");
  REQUIRE(back != nullptr);
  CHECK(back->layer == "engine" && back->value == "0.5" && back->help == "Shadows of the lights.");
  cv.set("r_shadows", "0.25", Source::local);
  CHECK(engine == 0.25 && game == 1);
}

TEST(a_dropped_layers_own_cvars_are_gone_until_registered_again) {
  Cvars cv;
  double quad = 0;
  {
    CvarLayer l(cv, "game:first");
    cv.bind({.name = "v_quadcshift", .fallback = "1"}, &quad);
  }
  const size_t live = cv.size();
  CHECK(cv.drop_layer("game:first") == 1);
  CHECK(cv.find("v_quadcshift") == nullptr);
  CHECK(cv.size() == live - 1);
  CHECK(cv.set("v_quadcshift", "0", Source::local) == SetResult::unknown);
  CHECK(catalog_text(cv).find("v_quadcshift") == std::string::npos);
  {
    CvarLayer l(cv, "game:first");
    Cvar& c = cv.bind({.name = "v_quadcshift", .fallback = "0.5"}, &quad);
    CHECK(c.value == "0.5" && quad == 0.5 && cv.find("v_quadcshift") == &c);
  }
}

TEST(a_layers_other_names_go_with_it) {
  Cvars cv;
  double gamma = 1;
  cv.bind({.name = "gamma", .fallback = "1"}, &gamma);
  {
    CvarLayer l(cv, "game:second");
    CHECK(cv.add_synonym("vid_gamma", "gamma"));
  }
  CHECK(cv.set("vid_gamma", "0.7", Source::local) == SetResult::changed);
  CHECK(gamma == 0.7);
  CHECK(cv.drop_layer("game:second") == 1);
  CHECK(cv.find("vid_gamma") == nullptr && cv.synonym("vid_gamma") == nullptr);
  CHECK(cv.set("vid_gamma", "0.5", Source::local) == SetResult::unknown);
}

TEST(a_layer_stack_unwinds_in_order) {
  Cvars cv;
  double e = 0, p = 0, g = 0;
  {
    CvarLayer l(cv, "engine");
    cv.bind({.name = "v_bob", .fallback = "0.01"}, &e);
  }
  {
    CvarLayer l(cv, "shooter");
    cv.bind({.name = "v_bob", .fallback = "0.02", .overlap = Overlap::same}, &p);
  }
  {
    CvarLayer l(cv, "game:second");
    cv.bind({.name = "v_bob", .fallback = "0", .overlap = Overlap::own}, &g);
  }
  CHECK(cv.find("v_bob")->value == "0" && e == 0.02 && p == 0.02);
  cv.drop_layer("game:second");
  CHECK(cv.find("v_bob")->value == "0.02" && cv.find("v_bob")->layer == "shooter");
  cv.drop_layer("shooter");
  CHECK(cv.find("v_bob")->value == "0.01" && cv.find("v_bob")->layer == "engine");
  cv.set("v_bob", "0.03", Source::local);
  CHECK(e == 0.03 && p == 0.02);
  CHECK(cv.clashes().empty());
}

TEST(dropping_a_same_layer_keeps_the_players_value_and_restores_an_unset_one) {
  Cvars cv;
  cv.add({.name = "fov", .fallback = "100"});
  cv.add({.name = "scale", .fallback = "2"});
  {
    CvarLayer l(cv, "game:first");
    cv.add({.name = "fov", .fallback = "90", .overlap = Overlap::same});
    cv.add({.name = "scale", .fallback = "2.5", .overlap = Overlap::same});
  }
  cv.set("fov", "120", Source::local);  // one setting: the player's value goes on
  cv.drop_layer("game:first");
  CHECK(cv.find("fov")->value == "120" && cv.find("fov")->fallback == "100");
  CHECK(cv.find("scale")->value == "2");  // never set: the earlier default again
}

// A game's own spelling of one of our commands runs ours while the game's layer lasts.
TEST(a_games_command_synonym_goes_with_its_layer) {
  Console c(false);
  int ran = 0;
  c.add_command("screenshot", "A picture of the screen.", [&ran](Console&, const Args&) { ++ran; });
  c.cvars().set_layer("game:second");
  c.add_command_synonym("snap", "screenshot");
  c.cvars().set_layer("engine");
  c.execute("snap");
  CHECK(ran == 1 && c.has_command("snap"));
  CHECK(c.drop_layer("game:second") == 1);
  CHECK(!c.has_command("snap"));
  c.execute("snap");  // unknown now
  CHECK(ran == 1);
}

// SCOPES: a game's own value over a common setting. In a config the game's spelling wins in any
// order; typed, our name sets the common value and clears the loaded game's.
TEST(a_games_own_value_stands_over_the_common_one_in_a_config_in_any_order) {
  Console c(false);
  c.cvars().add({.name = "gamma", .fallback = "1", .flags = kArchive});
  c.cvars().add({.name = "sensitivity", .fallback = "3", .flags = kArchive});
  c.cvars().set_scope("second");
  c.cvars().set_layer("game:second");
  c.cvars().add_synonym("vid_gamma", "gamma");
  c.cvars().set_layer("engine");
  const Origin cfg{"config.cfg", 1};
  c.append("vid_gamma 0.9\ngamma 0.5\nfirst:sensitivity 7\n", Source::local, cfg);
  c.run();
  CHECK(c.cvars().find("gamma")->value == "0.9");  // the game's, though our name came after
  CHECK(c.cvars().find("gamma")->common == "0.5");
  CHECK(c.cvars().find("sensitivity")->value == "3");  // another game's: kept for it
  const std::string text = c.save_text();
  CHECK_MSG(text.find("\ngamma \"0.5\"") != std::string::npos, text);
  CHECK(text.find("set second:gamma \"0.9\"") != std::string::npos);
  CHECK(text.find("set first:sensitivity \"7\"") != std::string::npos);
  CHECK(c.save_text({.scopes = [](std::string_view s) {
           return s == "first";
         }}).find("second:gamma") == std::string::npos);
  // Another game loaded: the common value, and that game's own.
  c.drop_layer("game:second");
  c.cvars().set_scope("first");
  CHECK(c.cvars().find("gamma")->value == "0.5");
  CHECK(c.cvars().find("sensitivity")->value == "7");
  c.cvars().set_scope("second");
  CHECK(c.cvars().find("gamma")->value == "0.9" && c.cvars().find("sensitivity")->value == "3");
  // Typed: game:gamma is this game's; plain gamma the common one, this game's given up for it.
  c.execute("game:gamma 0.8");
  CHECK(c.cvars().find("gamma")->value == "0.8" && c.cvars().find("gamma")->common == "0.5");
  c.execute("gamma 1.2");
  CHECK(c.cvars().find("gamma")->value == "1.2" && c.cvars().find("gamma")->scoped.empty());
  c.execute("game:gamma 0.7");
  c.execute("unset game:gamma");
  CHECK(c.cvars().find("gamma")->value == "1.2");
  // A saved config read back gives the same.
  c.execute("game:gamma 0.6");
  const std::string saved = c.save_text();
  Console d(false);
  d.cvars().add({.name = "gamma", .fallback = "1", .flags = kArchive});
  d.cvars().add({.name = "sensitivity", .fallback = "3", .flags = kArchive});
  d.cvars().set_scope("second");
  d.append(saved, Source::local, cfg);
  d.run();
  CHECK(d.cvars().find("gamma")->value == "0.6" && d.cvars().find("gamma")->common == "1.2");
  CHECK(d.cvars().find("sensitivity")->scoped.at("first") == "7");
}

// A typed line shows at once over the value a config gave the loaded game, by whichever way it is
// typed: the drop-down console (its lines carry an origin), the command line, an alias or a
// function a config wrote. A file run from the console is a config still.
TEST(a_typed_value_replaces_the_loaded_games_own_however_it_is_typed) {
  const auto make = [](Console& c) {
    c.cvars().add({.name = "flash", .fallback = "1", .flags = kArchive});
    c.cvars().add({.name = "size", .fallback = "1", .flags = kArchive | kLatch});
    c.cvars().set_scope("second");
    c.cvars().set_layer("game:second");
    c.cvars().add_synonym("cl_flash", "flash");
    c.cvars().set_layer("engine");
    c.append("alias on \"flash 1\"\nfunc f_on() {\n  flash 1\n}\ncl_flash 0\n", Source::local,
             {"config.cfg", 1});
    c.run();
    CHECK(c.cvars().find("flash")->value == "0" && c.cvars().find("flash")->scoped.size() == 1);
  };
  const auto is_on = [](Console& c, const char* how) {
    c.run();
    CHECK_MSG(c.cvars().find("flash")->value == "1", how);
    CHECK_MSG(c.cvars().find("flash")->scoped.empty(), how);
  };
  for (const char* line :
       {"flash 1", "cl_flash 1", "set flash 1", "on", "if 1 then flash 1", "f_on"}) {
    Console c(false);
    make(c);
    c.append(line, Source::local, {"console", 0});
    is_on(c, line);
  }
  Console line(false);
  make(line);
  line.append_command_line({"+flash", "1"});
  is_on(line, "command line");

  // The same alias run by a config sets the common value under the game's own.
  Console c(false);
  make(c);
  c.append("on\n", Source::local, {"more.cfg", 1});
  c.run();
  CHECK(c.cvars().find("flash")->value == "0" && c.cvars().find("flash")->common == "1");

  // A setting read at the next restart keeps the typed value through it.
  c.execute("game:size 2");
  c.cvars().apply_latched();
  c.append("size 3", Source::local, {"console", 0});
  c.run();
  c.cvars().apply_latched();
  CHECK(c.cvars().find("size")->value == "3" && c.cvars().find("size")->scoped.empty());
}

// A settings pack is a layer of defaults: the player's own stands over it by any name and through
// a restart, and what an older save wrote of the pack's as the player's is dropped.
TEST(a_settings_pack_is_a_layer_of_defaults_under_the_player) {
  const auto start = [](Console& c, const std::string& saved, bool pack) {
    c.cvars().add({.name = "flash",
                   .fallback = "1",
                   .flags = kArchive,
                   .help = "The flash.",
                   .values = "0: off; 1: on; 2: soft"});
    c.cvars().set_scope("second");
    c.cvars().set_layer("game:second");
    c.cvars().add_synonym("cl_flash", "flash");
    c.cvars().set_layer("engine");
    c.cvars().begin_defaults();
    if (pack) {
      c.cvars().defaults_from("Pack");
      c.append("cl_flash 0\n", Source::local, {"pack.cfg", 1});
      c.run();
    }
    c.cvars().keep_defaults();
    c.append(saved, Source::local, {"config.cfg", 1});
    c.run();
  };
  const auto flash = [](Console& c) -> const Cvar& { return *c.cvars().find("flash"); };
  Console c(false);
  start(c, "", true);
  CHECK(flash(c).value == "0" && flash(c).own_default() == "1" && flash(c).scoped.empty());
  const auto first = [&flash](Console& on) { return cvar_answer(flash(on))[0]; };
  CHECK_MSG(first(c) == "\"flash\" is \"0\" (Pack default, default \"1\")", first(c));
  const std::vector<std::string> all = cvar_answer(flash(c));
  CHECK(all[4] == "> 0: off (Pack default)" && all[5] == "  1: on (default)");
  CHECK(all[6] == "  2: soft");
  // Typed by either name, saved and read back, with the pack and without it.
  for (const char* line : {"flash 1", "cl_flash 1", "game:flash 1"}) {
    Console now(false);
    start(now, "", true);
    now.append(line, Source::local, {"console", 0});
    now.run();
    CHECK_MSG(first(now) == "\"flash\" is \"1\" (default, Pack default \"0\")", first(now));
    for (const bool pack : {true, false}) {
      Console later(false);
      start(later, now.save_text({.setting_changes = true}), pack);
      CHECK_MSG(flash(later).value == "1", line);
    }
  }
  // The pack's own value typed for this game alone is a choice, kept over the common one.
  c.execute("flash 2");
  CHECK_MSG(first(c) == "\"flash\" is \"2\" (default \"1\", Pack default \"0\")", first(c));
  c.execute("game:flash 0");
  Console kept(false);
  start(kept, c.save_text(), true);
  CHECK(flash(kept).value == "0" && flash(kept).common == "2");

  // An older save's line of the pack's value: no choice, with the pack on; with it off the program
  // says what the pack would give.
  const std::string old = "set flash \"1\"\nseta second:flash \"0\"\n";
  Console on(false);
  start(on, old, true);
  CHECK(flash(on).value == "1" && flash(on).scoped.empty());
  Console off(false);
  start(off, old, false);
  CHECK(flash(off).value == "0");
  CHECK(!off.cvars().drop_leftover("second", "flash", "2"));
  CHECK(off.cvars().drop_leftover("second", "cl_flash", "0"));
  CHECK(flash(off).value == "1");
}

TEST(a_named_save_under_a_game_is_a_pair_and_exec_reads_both) {
  const std::filesystem::path dir =
      std::filesystem::temp_directory_path() / "ge_console_cvar_layers_pair_test";
  ge::test::clear_dir(dir);
  const auto make = [&dir](Console& c) {
    c.set_search_path({dir});
    c.cvars().add({.name = "gamma", .fallback = "1", .flags = kArchive});
    c.cvars().set_scope("baseq2");
  };
  CHECK(game_file("empezar.cfg", "baseq2") == "empezar.baseq2.cfg");
  CHECK(game_file("empezar.baseq2.cfg", "baseq2").empty() && game_file("a.cfg", "").empty());
  Console c(false);
  make(c);
  c.execute("gamma 1.1");
  c.execute("game:gamma 0.9");
  c.execute("first:gamma 0.7");
  c.execute("cfg_save empezar");
  std::string common;
  std::string own;
  CHECK(c.read_file("empezar.cfg", common) && c.read_file("empezar.baseq2.cfg", own));
  CHECK_MSG(common.find("\ngamma ") != std::string::npos &&
                common.find("\"1.1\"") != std::string::npos &&
                common.find("first:gamma") != std::string::npos &&
                common.find("baseq2:gamma") == std::string::npos,
            common);
  CHECK_MSG(own.find("set baseq2:gamma \"0.9\"") != std::string::npos &&
                own.find("seta gamma") == std::string::npos,
            own);
  Console d(false);
  make(d);
  d.execute("exec empezar");
  CHECK(d.cvars().find("gamma")->value == "0.9" && d.cvars().find("gamma")->common == "1.1");
  ge::test::clear_dir(dir);
}

// PER GAME: a setting that is one game's, never the common one.
namespace {
constexpr const char* kFolders = "demo_dirs";
void add_folders(Cvars& v) {
  v.add({.name = kFolders, .fallback = "", .flags = kArchive | kPerGame, .kind = CvarKind::text});
}
}  // namespace

TEST(a_per_game_setting_is_the_loaded_games_own) {
  Cvars v;
  add_folders(v);
  v.set(kFolders, "/start", Source::local);  // before any game: the next one's
  v.set_scope("q1");
  CHECK(v.find(kFolders)->value == "/start");
  v.set(kFolders, "/one", Source::local);
  v.set_scope("q3");
  CHECK(v.find(kFolders)->value.empty());
  v.set(kFolders, "/three", Source::local);
  v.set_scope("q1");
  CHECK(v.find(kFolders)->value == "/one");
  v.reset(kFolders, Source::local);
  CHECK(v.find(kFolders)->value.empty() && v.find(kFolders)->scoped.count("q1") == 0);
  v.set_scope("q3");
  CHECK(v.find(kFolders)->value == "/three");
  v.set(kFolders, "", Source::local);  // emptied: no value of its own to keep
  CHECK(v.find(kFolders)->scoped.empty());
}

TEST(a_shared_per_game_value_is_given_to_one_game_once) {
  for (const bool loaded : {false, true}) {
    Cvars v;
    add_folders(v);
    if (loaded) v.set_scope("q3");
    v.set_reading_config(true);
    v.set(kFolders, "/mine", Source::local);  // an older shared config, whatever game is loaded
    v.set_reading_config(false);
    CHECK(v.find(kFolders)->value == "/mine");
    CHECK(v.give_shared_to("q1") == 1 && v.give_shared_to("q1") == 0);
    v.set_scope("q3");
    CHECK(v.find(kFolders)->value.empty());
    v.set_scope("q1");
    CHECK(v.find(kFolders)->value == "/mine");
  }
  {  // one that cannot be told apart goes to every game
    Cvars v;
    v.add({.name = kFolders,
           .fallback = "",
           .flags = kArchive | kPerGame | kOldToAll,
           .kind = CvarKind::text});
    v.set_reading_config(true);
    v.set(kFolders, "a:1 b:2", Source::local);
    v.set("q2:demo_dirs", "c:3", Source::local);
    v.set_reading_config(false);
    constexpr std::array<std::string_view, 3> kGames{"q1", "q2", "q3"};
    CHECK(v.give_shared_to("q1", kGames) == 1);
    v.set_scope("q3");
    CHECK(v.find(kFolders)->value == "a:1 b:2");
    v.set_scope("q2");
    CHECK(v.find(kFolders)->value == "c:3");
  }
  Cvars v;  // a value the game has already stands
  add_folders(v);
  v.set_reading_config(true);
  v.set(kFolders, "/old", Source::local);
  v.set("q1:demo_dirs", "/new", Source::local);
  CHECK(v.give_shared_to("q1") == 1);
  v.set_scope("q1");
  CHECK(v.find(kFolders)->value == "/new");
  v.set_reading_own_config(true);  // the plain name in the game's own file
  v.set(kFolders, "/own", Source::local);
  v.set_scope("q2");
  CHECK(v.find(kFolders)->value.empty());
}
