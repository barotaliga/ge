// Cfg files: the startup order, the server's, the dump of every player setting, no cheat saved,
// the binds saved as the player's changes alone.
//
// ge:summary Tests cfg files: default, config, autoexec, then +commands; server.cfg; the dump
// ge:keywords test cfg start start_server autoexec config dump_text describe
// ge:skill console testing
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "console/cfg.hpp"
#include "console/cfg_tidy.hpp"

using namespace ge::console;

namespace {

void use_files(Console& c, const std::map<std::string, std::string>& files) {
  c.set_files(
      [files](std::string_view name, std::string& text) {
        const auto it = files.find(std::string(name));
        if (it == files.end()) return false;
        text = it->second;
        return true;
      },
      [](std::string_view, std::string_view) { return true; });
}

}  // namespace

TEST(startup_order) {
  Console c;
  c.cvars().add({.name = "fov", .fallback = "90", .flags = kArchive});
  use_files(c, {{"default.cfg", "fov 80\necho default"},
                {"config.cfg", "fov 100\necho config"},
                {"autoexec.cfg", "echo autoexec $fov\nalias t \"wait; echo late\"; t"}});
  start(c, client_order(c), {"+echo", "cmdline", "+fov", "110"});
  CHECK(c.output().size() >= 4);
  CHECK(c.output()[0] == "default" && c.output()[1] == "config");
  CHECK(c.output()[2] == "autoexec 100");
  CHECK(c.cvars().find("fov")->number == 110);
  CHECK(c.problems().empty());
}

// A preset's own pack (`with_files`): its configs exec each other by name and find only the pack's
// copies, never the player's files of the same names; the player's come back after.
TEST(a_pack_s_configs_find_only_the_pack_s_files) {
  Console c;
  c.cvars().add({.name = "fov", .fallback = "90", .flags = kArchive});
  use_files(c, {{"configs/config.cfg", "fov 120"}, {"autoexec.cfg", "echo player"}});
  const std::map<std::string, std::string> pack = {
      {"autoexec.cfg", "exec configs/config.cfg\necho pack $fov"},
      {"configs/config.cfg", "fov 100"}};
  c.with_files(
      [&pack](std::string_view name, std::string& text) {
        const auto it = pack.find(std::string(name));
        if (it == pack.end()) return false;
        text = it->second;
        return true;
      },
      [&c] {
        c.exec_file("autoexec.cfg");
        while (c.pending()) c.run();
      });
  CHECK(c.cvars().find("fov")->number == 100);
  CHECK(!c.output().empty() && c.output().back() == "pack 100");
  c.exec_file("autoexec.cfg");  // the player's own again
  while (c.pending()) c.run();
  CHECK(c.output().back() == "player");
  CHECK(c.problems().empty());
}

// A session's own config (a game's `-config <file>`): read in place of the player's config.cfg,
// autoexec.cfg skipped, and every save of config.cfg written to it; the player's files untouched.
TEST(a_session_config_is_read_and_saved_in_place_of_the_players) {
  Console c;
  c.cvars().add({.name = "fov", .fallback = "90", .flags = kArchive});
  bool player_written = false;
  c.set_files(
      [](std::string_view name, std::string& text) {
        if (name == "config.cfg")
          text = "fov 100\necho player config";
        else if (name == "autoexec.cfg")
          text = "echo player autoexec";
        else
          return false;
        return true;
      },
      [&player_written](std::string_view, std::string_view) {
        player_written = true;
        return true;
      });
  const std::filesystem::path file =
      std::filesystem::temp_directory_path() / "ge_console_session_test" / "session.cfg";
  std::error_code ec;
  std::filesystem::remove_all(file.parent_path(), ec);
  c.set_config_file(file);
  start(c, client_order(c), {});  // no session file yet: the defaults, nothing of the player's
  CHECK(c.output().empty());
  CHECK(c.cvars().find("fov")->number == 90);
  c.execute("fov 105; cfg_save");
  CHECK(!player_written);
  CHECK(std::filesystem::exists(file));
  Console again;
  again.cvars().add({.name = "fov", .fallback = "90", .flags = kArchive});
  again.set_config_file(file);
  start(again, client_order(again), {});
  CHECK(again.cvars().find("fov")->number == 105);
  std::filesystem::remove_all(file.parent_path(), ec);
}

TEST(missing_files_are_skipped_quietly) {
  Console c;
  use_files(c, {});
  start(c, client_order(c), {});
  CHECK(c.output().empty() && c.problems().empty());
}

TEST(server_reads_server_cfg) {
  Console c(true);
  c.cvars().add({.name = "sv_fps", .fallback = "77", .flags = kServer | kServerInfo});
  use_files(c, {{"server.cfg", "sv_fps 60\nserverinfo hostname \"a test\""}});
  start(c, server_order(), {});
  CHECK(c.cvars().find("sv_fps")->number == 60);
  CHECK(c.cvars().info_string(kServerInfo) == "\\hostname\\a test\\sv_cheats\\0\\sv_fps\\60");
}

TEST(dump_lists_only_what_a_player_may_set) {
  Console c;
  c.cvars().add({.name = "fov",
                 .fallback = "90",
                 .flags = kArchive,
                 .help = "field of view",
                 .min = 10,
                 .max = 140});
  c.cvars().add({.name = "sv_fps", .fallback = "77", .flags = kServer});
  c.cvars().add({.name = "net_fakelag", .fallback = "0", .flags = kCheat});
  const std::string d = dump_text(c);
  CHECK(d.find("// field of view [a number 10 to 140]\nseta fov \"90\"") != std::string::npos);
  CHECK(d.find("sv_fps") == std::string::npos && d.find("net_fakelag") == std::string::npos);
}

// SAVING ONE PART: the series' part (every layer but the game's) and the game's own part.
TEST(saving_one_part_writes_each_setting_with_its_value_there) {
  Console c;
  Cvars& v = c.cvars();
  {
    CvarLayer l(v, "engine");
    v.add({.name = "crosshair", .fallback = "1", .flags = kArchive});
    v.add({.name = "gamma", .fallback = "1", .flags = kArchive});
    v.add({.name = "centertime", .fallback = "2", .flags = kArchive});
  }
  v.set("crosshair", "5", Source::local);
  c.execute("bind x +jump");
  {
    CvarLayer l(v, "game:second");
    v.add({.name = "crosshair", .fallback = "1", .flags = kArchive, .overlap = Overlap::own});
    v.add({.name = "centertime", .fallback = "2.5", .flags = kArchive, .overlap = Overlap::same});
    v.add({.name = "railtrail", .fallback = "1", .flags = kArchive});
  }
  v.set("crosshair", "3", Source::local);
  v.set("gamma", "0.8", Source::local);
  const auto game = [](std::string_view l) { return l.starts_with("game:"); };
  const std::string series =
      c.save_text({.binds = true, .setting_changes = false, .layers = [&](std::string_view l) {
                     return !game(l);
                   }});
  const std::string own = c.save_text({.binds = false, .setting_changes = false, .layers = game});
  CHECK_MSG(series.find("\ncrosshair \"5\"") != std::string::npos, series);  // set aside
  CHECK(series.find("\ngamma \"0.8\"") != std::string::npos);
  CHECK(series.find("\ncentertime \"2\"") != std::string::npos);  // unset: the engine's
  CHECK(series.find("railtrail") == std::string::npos);
  CHECK(series.find("\nbind x") != std::string::npos);
  CHECK_MSG(own.find("\ncrosshair \"3\"") != std::string::npos, own);
  CHECK(own.find("\nrailtrail") != std::string::npos);
  CHECK(own.find("centertime") == std::string::npos && own.find("\nbind ") == std::string::npos);
  v.set("centertime", "4", Source::local);  // one setting: the player's value is the series'
  CHECK(c.save_text({.layers = [&](std::string_view l) {
           return !game(l);
         }}).find("\ncentertime \"4\"") != std::string::npos);
  CHECK(c.save_text() == c.save_text({}));
}

// A CHEAT IS NEVER SAVED: the config is read before a server allows cheats, so it would only be
// refused there, a warning at every start.
TEST(an_archived_cheat_is_left_out_of_the_saved_config) {
  Console c;
  c.cvars().add({.name = "cl_kick", .fallback = "1", .flags = kArchive | kCheat});
  c.cvars().add({.name = "fov", .fallback = "90", .flags = kArchive});
  const std::string saved = c.save_text({.setting_changes = false});
  CHECK_MSG(saved.find("cl_kick") == std::string::npos, saved);
  CHECK(saved.find("\nfov \"90\"") != std::string::npos);
}

// Only the player's changes to the binds: no `unbindall`, the defaults left out, a key bound
// anew, rebound or unbound; read back over other defaults, they lay the same changes on those.
TEST(saving_only_the_bind_changes_keeps_each_game_s_defaults) {
  Console c;
  c.execute("bind space +jump");
  c.execute("bind tab +showscores");
  c.execute("bind -menu escape togglemenu");
  c.binds().keep_defaults();
  c.execute("bind f +attack");
  c.execute("bind space +moveup");
  c.execute("unbind tab");
  const std::string text = c.save_text({.binds = true, .bind_changes = true});
  CHECK_MSG(text.find("unbindall") == std::string::npos, text);
  CHECK_MSG(text.find("escape") == std::string::npos, text);  // a default as it was
  CHECK_MSG(text.find("bind f \"+attack\"") != std::string::npos, text);
  CHECK_MSG(text.find("bind space \"+moveup\"") != std::string::npos, text);
  CHECK_MSG(text.find("unbind tab") != std::string::npos, text);
  Console other;
  other.execute("bind tab inven");
  other.execute("bind 1 \"use Blaster\"");
  other.binds().keep_defaults();
  other.execute(text);
  CHECK(other.binds().get(BindMode::game, "1") == "use Blaster");
  CHECK(other.binds().get(BindMode::game, "tab").empty());
  CHECK(other.binds().get(BindMode::game, "f") == "+attack");
  const std::vector<BindChange> changes = other.binds().changes();
  CHECK_MSG(changes.size() == 3, std::to_string(changes.size()));
}

// The game's own aliases (its default.cfg's demo loop) stay out of a save of the player's changes:
// one made or changed is written, and the game's go when another game's defaults come.
TEST(saving_only_the_changes_leaves_the_game_s_aliases_out) {
  Console c;
  c.execute("alias d1 \"demomap xdemo1.dm2 ; set nextserver d2\"");
  c.execute("alias newgame \"map base1\"");
  c.keep_alias_defaults();
  c.execute("alias zoom \"fov 30\"");
  c.execute("alias newgame \"map base2\"");
  const std::string text = c.save_text({.binds = true, .bind_changes = true});
  CHECK_MSG(text.find("alias d1") == std::string::npos, text);
  CHECK_MSG(text.find("alias zoom \"fov 30\"") != std::string::npos, text);
  CHECK_MSG(text.find("alias newgame \"map base2\"") != std::string::npos, text);
  CHECK(c.save_text({.bind_changes = false}).find("alias d1") != std::string::npos);  // whole
  CHECK(c.drop_default_aliases() == 1);
  CHECK(c.aliases().count("d1") == 0 && c.aliases().count("zoom") == 1 &&
        c.aliases().count("newgame") == 1);
}

// A NAME NO GAME HAS ANY MORE LEAVES THE SAVED CONFIG: a setting the code archives is saved by its
// name alone, so once it is renamed or taken away its line is left out quietly when read (one
// line in the scrollback, no error), a game's own value of it too, and the next save is without it.
// A player's own variable (made by `seta`) and a setting only a `seta` archived keep `seta`, which
// makes them again.
TEST(a_setting_no_game_has_drops_out_of_the_next_save) {
  Console c;
  c.cvars().add({.name = "r_bloom", .fallback = "1", .flags = kArchive});
  c.cvars().add({.name = "cl_bob", .fallback = "0"});
  c.execute("r_bloom 0.5");
  c.execute("seta cl_bob 1");      // archived by seta: the code did not archive it
  c.execute("seta my_counter 3");  // a player's own variable
  c.cvars().set_scope("id1");
  c.execute("seta id1:r_bloom 0.25");  // Quake's own value of it
  c.cvars().set_scope("");
  const std::string saved = c.save_text();
  CHECK_MSG(saved.starts_with(kSavedHeader), saved);
  CHECK_MSG(saved.find("\nset id1:r_bloom \"0.25\"\n") != std::string::npos, saved);
  CHECK_MSG(saved.find("\nr_bloom \"0.5\"\n") != std::string::npos, saved);
  CHECK_MSG(saved.find("\nseta cl_bob \"1\"\n") != std::string::npos, saved);
  CHECK_MSG(saved.find("\nseta my_counter \"3\"\n") != std::string::npos, saved);

  // The next version of the game renamed r_bloom to r_glow: the old line is unknown and gone.
  Console next;
  next.cvars().add({.name = "r_glow", .fallback = "1", .flags = kArchive});
  next.cvars().add({.name = "cl_bob", .fallback = "0"});
  use_files(next, {{"config.cfg", saved}});
  start(next, client_order(next), {});
  CHECK(next.cvars().find("r_bloom") == nullptr);
  CHECK(next.problems().empty());
  CHECK_MSG(next.output().size() == 1 &&
                next.output()[0] ==
                    "config.cfg: 2 settings the game has not registered were held until it does "
                    "(or dropped at the next save): r_bloom, id1:r_bloom.",
            next.output().empty() ? std::string() : next.output()[0]);
  CHECK(next.cvars().find("cl_bob")->number == 1);
  CHECK(next.cvars().find("my_counter")->value == "3");
  const std::string again = next.save_text();
  CHECK_MSG(again.find("r_bloom") == std::string::npos, again);
  CHECK_MSG(again.find("\nseta cl_bob \"1\"\n") != std::string::npos, again);
  CHECK_MSG(again.find("\nseta my_counter \"3\"\n") != std::string::npos, again);
}

// A config saved before settings were written by name (every one with `seta`): its `seta` lines
// of names no game has are left out as it is read, said in one line, and not made again.
TEST(an_older_saved_config_leaves_out_the_settings_no_game_has) {
  Console c;
  c.cvars().add({.name = "r_glow", .fallback = "1", .flags = kArchive});
  const std::string old = std::string(kOldSavedHeader) +
                          "\nunbindall\nseta r_bloom \"0.5\"\nseta r_glow \"0.25\"\n"
                          "seta cl_oldthing \"2\"\n";
  use_files(c, {{"config.cfg", old}});
  start(c, client_order(c), {});
  CHECK(c.cvars().find("r_bloom") == nullptr && c.cvars().find("cl_oldthing") == nullptr);
  CHECK(c.cvars().find("r_glow")->number == 0.25);
  CHECK_MSG(c.output().size() == 1 &&
                c.output()[0] ==
                    "config.cfg: 2 settings the game has not registered were held until it does "
                    "(or dropped at the next save): r_bloom, cl_oldthing.",
            c.output().empty() ? std::string() : c.output()[0]);
  CHECK(c.problems().empty());
  CHECK(c.save_text().find("r_bloom") == std::string::npos);
}

// A setting the game registers after its saved config ran keeps its saved value: the value is
// held as the config is read and given to the setting when the game registers it.
TEST(a_setting_registered_after_the_saved_config_keeps_its_value) {
  Console c;
  c.cvars().add({.name = "r_glow", .fallback = "1", .flags = kArchive});
  const std::string saved =
      std::string(kSavedHeader) + "\nunbindall\nr_glow \"0.25\"\nloc_draw \"1\"\ncl_late \"7\"\n";
  use_files(c, {{"config.cfg", saved}});
  start(c, client_order(c), {});
  CHECK(c.cvars().find("loc_draw") == nullptr && c.cvars().holds_saved("loc_draw"));
  // Registered late, as a game's module may: the saved value, as the player's own.
  const Cvar& late = c.cvars().add({.name = "loc_draw", .fallback = "0", .flags = kArchive});
  CHECK(late.number == 1 && late.explicit_set && !c.cvars().holds_saved("loc_draw"));
  CHECK(c.cvars().find("r_glow")->number == 0.25);
  // Saved again: the late one kept, the one never registered dropped.
  const std::string again = c.save_text();
  CHECK_MSG(again.find("\nloc_draw \"1\"\n") != std::string::npos, again);
  CHECK_MSG(again.find("cl_late") == std::string::npos, again);
}

TEST(related_names_come_from_the_stored_list_the_words_and_the_family) {
  Console c{false};
  for (const char* n : {"demo_map", "demo_map_scale", "demo_map_names", "hud_ammo_x", "hud_ammo_y",
                        "cl_bob", "cl_roll", "adr0", "adr1", "fov"})
    c.cvars().add({.name = n, .fallback = "0", .help = "A setting."});
  // The stored list first, then the names the words name, then the sub-settings.
  CHECK(related_names(c, "demo_map", "fov", "Draws the map; demo_map_scale sizes it.", "") ==
        "fov demo_map_scale demo_map_names");
  CHECK(related_names(c, "demo_map_scale", "", "", "") == "demo_map demo_map_names");
  CHECK(related_names(c, "hud_ammo_x", "", "", "") == "hud_ammo_y");
  CHECK(related_names(c, "adr0", "", "", "") == "adr1");
  CHECK(related_names(c, "cl_bob", "", "", "").empty());  // "cl" is a category, not a family
  CHECK(related_names(c, "cl_bob", "", "Like cl_roll, not fov.", "") == "cl_roll");
  // A game's camelCase spelling is one name, read in lower case, never cut at its capitals.
  CHECK(related_names(c, "fov", "cg_tracerLength cg_tracerWidth", "Like Cl_Roll.", "") ==
        "cg_tracerlength cg_tracerwidth cl_roll");
}

namespace {

void keep_files(Console& c, std::map<std::string, std::string>& files) {
  c.set_files(
      [&files](std::string_view name, std::string& text) {
        const auto it = files.find(std::string(name));
        if (it == files.end()) return false;
        text = it->second;
        return true;
      },
      [&files](std::string_view name, std::string_view text) {
        files[std::string(name)] = std::string(text);
        return true;
      });
}

}  // namespace

// ONE NAME RULE: ".cfg" may be left off every cfg command's name; a name leading out is refused.
TEST(a_config_name_is_the_same_file_with_or_without_cfg) {
  CHECK(cfg_file_name("mine") == "mine.cfg");
  CHECK(cfg_file_name("mine.cfg") == "mine.cfg");
  Console c;
  std::map<std::string, std::string> files;
  keep_files(c, files);
  c.cvars().add({.name = "fov", .fallback = "90", .flags = kArchive});
  c.execute("fov 110; cfg_save empezar");
  CHECK(files.count("empezar.cfg") == 1);
  c.execute("fov 90; cfg_load empezar.cfg");
  CHECK(c.cvars().find("fov")->value == "110");
  c.execute("fov 90; exec empezar");
  CHECK(c.cvars().find("fov")->value == "110");
  CHECK(!save_named(c, "q2", "../../escape"));
  CHECK(files.count("../escape.cfg") == 0);
}

// A game's own configs in its folder: written and read by name, a missing one quietly false.
TEST(named_configs_save_and_load_in_a_folder_the_game_picks) {
  Console c;
  std::map<std::string, std::string> files;
  keep_files(c, files);
  c.cvars().add({.name = "fov", .fallback = "90", .flags = kArchive});
  c.execute("fov 105");
  CHECK(save_named(c, "baseq2", "duel"));
  CHECK_MSG(files.count("baseq2/duel.cfg") == 1, c.output().back());
  CHECK(files["baseq2/duel.cfg"].find("fov") != std::string::npos);
  c.execute("fov 90");
  CHECK(load_named(c, "baseq2", "duel.cfg"));
  c.run();
  CHECK(c.cvars().find("fov")->value == "105");
  const size_t said = c.problems().size();
  CHECK(!load_named(c, "baseq2", "nothing"));
  CHECK(c.problems().size() == said);
}

// A SAVE HOLDS ONLY THE CHANGES: a setting at its default is left out, so a new default reaches
// it; a seta'd variable of the player's own is always kept.
TEST(a_save_writes_only_what_the_player_changed) {
  Console c;
  c.cvars().add({.name = "fov", .fallback = "90", .flags = kArchive});
  c.cvars().add({.name = "gamma", .fallback = "1", .flags = kArchive});
  c.execute("bind space +jump");
  c.binds().keep_defaults();
  c.execute("gamma 0.8; seta my_note 1; bind f +attack");
  const std::string text = c.save_text();
  CHECK_MSG(text.find("fov") == std::string::npos, text);
  CHECK(text.find("gamma \"0.8\"") != std::string::npos);
  CHECK(text.find("seta my_note \"1\"") != std::string::npos);
  CHECK(text.find("bind f \"+attack\"") != std::string::npos);
  CHECK(text.find("space") == std::string::npos && text.find("unbindall") == std::string::npos);
  const std::string whole = c.save_text({.bind_changes = false, .setting_changes = false});
  CHECK(whole.find("fov \"90\"") != std::string::npos &&
        whole.find("unbindall") != std::string::npos);
}

// THE HOOKS: f_start runs last in the startup order when the player made it, f_exit when the
// program quits; neither says anything when not defined.
TEST(f_start_runs_after_every_config_and_f_exit_on_quit) {
  Console c;
  std::map<std::string, std::string> files{
      {"config.cfg", "alias f_start \"cfg_load empezar\"\nalias f_exit \"cfg_save leaving\"\n"},
      {"empezar.cfg", "fov 120\n"}};
  keep_files(c, files);
  c.cvars().add({.name = "fov", .fallback = "90", .flags = kArchive});
  start(c, client_order(c), {"+fov", "100"});
  CHECK_MSG(c.cvars().find("fov")->value == "120", c.cvars().find("fov")->value);
  CHECK(run_exit_hook(c));
  CHECK(files.count("leaving.cfg") == 1);
  Console quiet;
  start(quiet, client_order(quiet), {});
  CHECK(!run_exit_hook(quiet));
  CHECK(quiet.problems().empty());
}

// THE SYNONYMS' LEVEL: 1 saves the name a setting was set by, 2 works but saves ours and hides
// them from completion, 0 refuses them.
TEST(con_synonyms_picks_which_names_work_and_which_a_save_writes) {
  Console c;
  c.cvars().add({.name = "r_viewmodel_size", .fallback = "1", .flags = kArchive});
  CHECK(c.cvars().add_synonym("r_viewmodelsize", "r_viewmodel_size"));
  c.execute("r_viewmodelsize 0.5");
  CHECK(c.cvars().find("r_viewmodel_size")->value == "0.5");
  CHECK_MSG(c.save_text().find("\nr_viewmodelsize \"0.5\"") != std::string::npos, c.save_text());
  c.execute("con_synonyms 2; r_viewmodelsize 0.6");
  CHECK(c.cvars().find("r_viewmodel_size")->value == "0.6");
  CHECK(c.save_text().find("\nr_viewmodel_size \"0.6\"") != std::string::npos);
  c.execute("con_synonyms 0");
  c.execute("r_viewmodelsize 0.7");
  CHECK(c.cvars().find("r_viewmodel_size")->value == "0.6");
  CHECK(!c.problems().empty());
}

// A SHARED SETTING PUT AT THE SHARED DEFAULT where the game has its own: said in the shared file,
// or the game's default would come back; and still said by a game that has none of its own.
TEST(the_shared_default_chosen_over_a_games_own_is_saved_and_stays) {
  const auto shared_layers = [](std::string_view l) { return !l.starts_with("game:"); };
  const SaveScope shared{.binds = false, .layers = shared_layers};
  const auto add_shared = [](Cvars& v) {
    const CvarLayer l(v, "engine");
    v.add({.name = "r_picmip", .fallback = "0", .flags = kArchive});
    v.add({.name = "r_plain", .fallback = "0", .flags = kArchive});
  };
  const auto add_game = [](Cvars& v) {
    const CvarLayer l(v, "game:second");
    v.add({.name = "r_picmip", .fallback = "1", .flags = kArchive, .overlap = Overlap::same});
  };
  // The game with its own default: unset it says nothing, set to the shared one it does.
  Console a;
  add_shared(a.cvars());
  add_game(a.cvars());
  CHECK(a.save_text(shared).find("r_picmip") == std::string::npos);
  a.execute("r_picmip 0; r_plain 0");
  const std::string saved = a.save_text(shared);
  CHECK_MSG(saved.find("\nset r_picmip \"0\"") != std::string::npos, saved);
  CHECK_MSG(saved.find("r_plain") == std::string::npos, saved);  // its default either way
  // The next start of the same game, through the file as it is laid out on disk.
  const std::string file = saved_pretty(a, saved);
  Console b;
  add_shared(b.cvars());
  b.append(file, Source::local, Origin{"shared.cfg", 1});
  b.run();
  add_game(b.cvars());
  CHECK(b.cvars().find("r_picmip")->value == "0");
  CHECK_MSG(b.save_text(shared) == saved, b.save_text(shared));
  // A game with no default of its own: the line stays, for the game that has one.
  Console c;
  add_shared(c.cvars());
  c.append(file, Source::local, Origin{"shared.cfg", 1});
  c.run();
  CHECK_MSG(c.save_text(shared) == saved, c.save_text(shared));
  // The game left without a restart: the same.
  a.cvars().drop_layer("game:second");
  CHECK_MSG(a.save_text(shared) == saved, a.save_text(shared));
  // Another value is written as any other.
  a.execute("r_picmip 2");
  CHECK(a.save_text(shared).find("\nr_picmip \"2\"") != std::string::npos);
}

namespace {

// A program whose games share `cl_run`, `name` and `snd_vol`, and load as a window loads them: the
// game's layer, its own files, then the series' config.
struct Series {
  Console c;
  std::string file;    // the shared config
  std::string loaded;  // the game's layer now
  Series() {
    const CvarLayer l(c.cvars(), "engine");
    c.cvars().add({.name = "cl_run", .fallback = "1", .flags = kArchive});
    c.cvars().add({.name = "name",
                   .fallback = "player",
                   .flags = kArchive | kUserInfo,
                   .kind = CvarKind::text});
    c.cvars().add({.name = "snd_vol", .fallback = "0.7", .flags = kArchive});
  }
  void load(const std::string& game, std::string_view defaults) {
    if (!loaded.empty()) {
      file = c.save_text();
      c.cvars().drop_layer(loaded);
    }
    loaded = "game:" + game;
    {
      const CvarLayer l(c.cvars(), loaded);
      if (game == "third")
        c.cvars().add(
            {.name = "snd_vol", .fallback = "0.5", .flags = kArchive, .overlap = Overlap::same});
    }
    c.cvars().begin_defaults();
    c.append(defaults, Source::local, Origin{"default.cfg", 1});
    c.run();
    c.cvars().keep_defaults();
    c.append(file, Source::local, Origin{"shared.cfg", 1});
    c.run();
  }
  std::string value(std::string_view name) { return c.cvars().find(name)->value; }
  bool saves(std::string_view line) {
    return c.save_text().find("\n" + std::string(line) + "\n") != std::string::npos;
  }
};

constexpr std::string_view kSecond = "cl_run 0\nname Player\nseta second_only 1\n";

}  // namespace

// THE GAME'S OWN DEFAULTS (cvar.hpp): what a game's own files set is never saved as the player's,
// and never reaches the next game.
TEST(a_games_own_files_leave_nothing_in_the_shared_config) {
  Series s;
  s.load("second", kSecond);
  CHECK(s.value("cl_run") == "0" && s.value("name") == "Player");
  const std::string text = s.c.save_text();
  CHECK_MSG(text.find("cl_run") == std::string::npos, text);
  CHECK_MSG(text.find("name") == std::string::npos, text);
  CHECK_MSG(text.find("second_only") == std::string::npos, text);
  s.load("first", "");
  CHECK(s.value("cl_run") == "1" && s.value("name") == "player");
  CHECK(s.c.cvars().find("second_only") == nullptr);
  // A game that registers its own default takes it, not what the last game's files set.
  s.load("second", "snd_vol 0.2\n");
  s.load("third", "");
  CHECK_MSG(s.value("snd_vol") == "0.5", s.value("snd_vol"));
  s.load("third", "snd_vol 0.7\n");
  s.load("first", "");
  CHECK_MSG(!s.saves("set snd_vol \"0.7\""), s.c.save_text());
}

// A game's files that say it by the game's own spelling leave no more behind than by our name; the
// player's own config by that spelling is still that game's value, and saved.
TEST(a_games_own_files_leave_nothing_by_its_own_spelling_either) {
  Series s;
  s.c.cvars().set_scope("second");
  s.c.cvars().add_synonym("s_volume", "snd_vol");
  s.load("second", "s_volume 0.2\n");
  CHECK_MSG(s.value("snd_vol") == "0.2", s.value("snd_vol"));
  CHECK_MSG(s.c.save_text().find("snd_vol") == std::string::npos, s.c.save_text());
  CHECK_MSG(s.c.save_text().find("s_volume") == std::string::npos, s.c.save_text());
  s.load("first", "");
  CHECK_MSG(s.value("snd_vol") == "0.7", s.value("snd_vol"));
  s.file = "s_volume 0.4\n";
  s.loaded.clear();
  s.load("second", "s_volume 0.2\n");
  CHECK_MSG(s.value("snd_vol") == "0.4", s.value("snd_vol"));
  CHECK_MSG(s.saves("set second:snd_vol \"0.4\""), s.c.save_text());
}

// The player's choice of the registered default over the game's own is saved, and stays whichever
// game is loaded next.
TEST(the_registered_default_chosen_over_a_games_own_files_is_saved) {
  Series s;
  s.load("second", kSecond);
  s.c.execute("cl_run 1; name player");
  CHECK_MSG(s.saves("set cl_run \"1\"") && s.saves("set name \"player\""), s.c.save_text());
  s.load("first", "");
  CHECK(s.value("cl_run") == "1" && s.value("name") == "player");
  CHECK_MSG(s.saves("set cl_run \"1\"") && s.saves("set name \"player\""), s.c.save_text());
  s.load("second", kSecond);
  CHECK(s.value("cl_run") == "1" && s.value("name") == "player");
  // The same through a restart.
  Series again;
  again.file = s.c.save_text();
  again.load("second", kSecond);
  CHECK(again.value("cl_run") == "1" && again.value("name") == "player");
  // Put back to its default: this game's, now and at the next start, and no line left.
  again.c.execute("reset cl_run");
  CHECK(again.value("cl_run") == "0");
  CHECK_MSG(again.c.save_text().find("cl_run") == std::string::npos, again.c.save_text());
}

// A value the player saved under one game is still theirs under a game whose own files set the
// same; one only tried there and put back is not.
TEST(a_saved_value_a_games_own_files_also_set_is_kept) {
  Series s;
  s.load("first", "");
  s.c.execute("cl_run 0");
  s.load("second", kSecond);
  s.c.execute("cl_run 1; cl_run 0");
  CHECK_MSG(s.saves("cl_run \"0\""), s.c.save_text());
  s.load("first", "");
  CHECK(s.value("cl_run") == "0");
  s.c.execute("cl_run 1");
  s.load("second", kSecond);
  s.c.execute("cl_run 1; cl_run 0");
  s.load("first", "");
  CHECK(s.value("cl_run") == "1");
}

// The same by the startup order a game without a series uses, and for a setting registered late.
TEST(the_startup_order_keeps_default_cfg_out_of_the_save) {
  Console c;
  c.cvars().add({.name = "con_height", .fallback = "0.5", .flags = kArchive});
  c.cvars().add({.name = "r_glow", .fallback = "1", .flags = kArchive});
  const std::string saved =
      std::string(kSavedHeader) + "\nset con_height \"0.5\"\nset cl_late \"0\"\n";
  use_files(c, {{"default.cfg", "con_height 0.4\nr_glow 0.25\n"}, {"config.cfg", saved}});
  start(c, client_order(c), {});
  CHECK(c.cvars().find("con_height")->value == "0.5" && c.cvars().find("r_glow")->number == 0.25);
  const Cvar& late = c.cvars().add({.name = "cl_late", .fallback = "0", .flags = kArchive});
  CHECK(late.default_chosen);
  const std::string text = c.save_text();
  CHECK_MSG(text.find("\nset con_height \"0.5\"\n") != std::string::npos, text);
  CHECK_MSG(text.find("\nset cl_late \"0\"\n") != std::string::npos, text);
  CHECK_MSG(text.find("r_glow") == std::string::npos, text);
}

TEST(a_per_game_setting_is_saved_in_its_games_file_alone) {
  Console con;
  con.cvars().add(
      {.name = "demo_dirs", .fallback = "", .flags = kArchive | kPerGame, .kind = CvarKind::text});
  SaveScope shared, own;
  shared.per_game = SavePerGame::left_out;
  own.per_game = SavePerGame::own;
  const auto has = [&](const SaveScope& s, const char* line) {
    return con.save_text(s).find(line) != std::string::npos;
  };
  con.cvars().set_scope("q3");
  con.execute("demo_dirs /three");
  CHECK(!has(shared, "demo_dirs") && has(own, "set q3:demo_dirs \"/three\"\n"));
  CHECK(has({}, "set q3:demo_dirs \"/three\"\n"));
  // Given to a game that is not loaded: it waits in the shared file for that game's own.
  con.execute("q1:demo_dirs /one");
  CHECK(has(shared, "set q1:demo_dirs \"/one\"\n") && !has(own, "q1:"));
  con.cvars().set_scope("q1");
  CHECK(!has(shared, "demo_dirs") && has(own, "set q1:demo_dirs \"/one\"\n"));
  CHECK(!has(own, "q3:"));
}
