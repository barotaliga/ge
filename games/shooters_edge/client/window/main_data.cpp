// The data folder changed while the game runs (data_switch.hpp): one stage of the window's frame.
//
// ge:summary The window's side of fs_data and fs_data_game: asked, moved, switched, the old removed
// ge:keywords data_frame data-switch move-question main-stages fs_data fs_data_game
// ge:skill shooter
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>

#include "capture/screenshot.hpp"
#include "console/view.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/client/content/data_switch.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/game_home_setup.hpp"
#include "shooters_edge/client/content/install_configs.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/content/take_in.hpp"
#include "shooters_edge/client/demos/demo_archive.hpp"
#include "shooters_edge/client/window/main_internal.hpp"
#include "shooters_edge/client/window/settings.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/net/shared_masters.hpp"
#include "shooters_edge/profiles/built_games.hpp"

namespace shooters_edge::client {

namespace detail::main_window {
namespace {

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;

void say(MainRun& r, const std::string& line) { r.early.console.print(line); }

// The folder in use kept, the settings showing it again.
void keep_folders(MainRun& r, const std::string& why) {
  cl::DataSwitch& d = r.early.data;
  if (!why.empty()) say(r, why);
  cl::show_folders(r.early.console, d.folders, r.args.profile);
  d.change = {};
}

// Shooter's Edge's own files (no game loaded) in the new folder from here on.
void open_own(MainRun& r) {
  auto& args = r.args;
  args.basedir = cl::own_game_folder(r.early.data.folders.root);
  r.early.files.own = r.base.own_files(args.profile, args.basedir, args.game);
  r.early.game_menu.set_screenshots(r.shots.set_dir(r.early.files.own + "/screenshots"));
  r.con_view.set_dump_folder(r.early.files.own);
  r.early.console.set_search_path(cl::config_dirs(args.basedir, args.game, r.content_row()));
}

// Each game's install after the shared folder went from `from` to `to`; the settings with them.
void follow_installs(MainRun& r, const cl::FolderChange& ch, bool moved) {
  cl::BaseGame next = r.base;
  for (auto& [id, dir] : next.dirs) {
    if (r.early.data.folders.games.contains(id)) continue;  // its own folder, settled below
    const ge::classic::content::Profile* p = ge::classic::content::find_profile(id);
    std::string there, why;
    const std::string at = r.early.data.folders.of(id);
    const bool held = p != nullptr && cl::check_game_folder(at, &there, &why, *p);
    if (held && (dir.empty() || cl::inside(dir, ch.from)))
      dir = there;
    else if (!dir.empty() && cl::inside(dir, ch.from))  // left behind, or beside the games
      dir = moved ? (fs::path(ch.to) / fs::path(dir).lexically_relative(ch.from)).string() : "";
  }
  cl::settle_installs(next, r.early.data.folders, {});
  auto& cvars = r.early.console.cvars();
  for (const auto& [id, dir] : next.dirs)
    cvars.set(cl::basedir_setting(id), dir, ge::console::Source::code);
  cvars.set(std::string(cl::kBaseGame), next.game, ge::console::Source::code);
  r.base_seen = r.base.game + "\n" + r.base.dir(r.base.game);
  cl::demo_packings_look_in(r.base, r.early.data.folders.root);
}

// The change made: the settings of the old folder saved, the new one remembered and played from.
void change_folders(MainRun& r, bool moved) {
  auto& console = r.early.console;
  cl::DataSwitch& d = r.early.data;
  const cl::FolderChange ch = d.change;
  r.save_settings();  // the old folder's, as they are now, before they are brought over
  std::string error;
  if (moved && !cl::move_again(d.move.state(), &error))
    return keep_folders(r, error + " Your data stays in " + cl::short_path(ch.from) + ".");
  std::error_code ec;
  if (!moved) fs::create_directories(ch.to, ec);
  // Settings the new folder had before anything came there are its own.
  const fs::path config = cl::series_settings_file(ch.to);
  bool own_settings = ch.game.empty() && fs::is_regular_file(config, ec);
  if (moved)
    for (const cl::MovedFile& f : d.move.state().files)
      if (f.to == config) own_settings = false;  // ours, or the same
  if (!cl::take_change(d.folders, ch, moved))
    return keep_folders(r, "The new folder could not be remembered (" +
                               cl::short_path(d.folders.file) +
                               " cannot be written). Your data "
                               "stays in " +
                               cl::short_path(ch.from) + ".");
  const std::string was_playing = r.args.basedir;
  const std::string had_home = ge::classic::content::home_of(was_playing);
  d.note = cl::use_folders(d.folders, d.placed);
  const std::string game = r.base.game;
  if (ch.game.empty()) {
    follow_home(r, was_playing);
    if (own_settings) r.reload_global();
    console.cvars().set(std::string(cl::kBaseGame), game, ge::console::Source::code);
    follow_installs(r, ch, moved);
  }
  cl::show_folders(console, d.folders, r.args.profile);
  d.change = {};
  d.removing = moved;
  d.opening.clear();
  say(r, (ch.game.empty() ? std::string("Shooter's Edge") : std::string(r.content_row().what)) +
             " keeps its data in " + cl::short_path(ch.to) + " now." +
             (moved || cl::folder_size(ch.from).files == 0
                  ? ""
                  : " What was in " + cl::short_path(ch.from) + " is still there, unused."));
  if (!d.note.empty()) say(r, d.note);
  // The game played from the new folder, when it was played from the old one.
  const bool own_game = ge::classic::content::find_profile(r.args.profile) == nullptr ||
                        cl::inside(was_playing, cl::own_game_folder(ch.from));
  if (ch.game.empty() && own_game) {
    open_own(r);
  } else if (cl::inside(was_playing, ch.from)) {
    const std::string at = d.folders.of(r.args.profile);
    std::string basedir;
    if (cl::check_game_folder(at, &basedir, &error, r.content_row())) {
      r.folder_ask = d.opening = basedir;
      if (r.args.game != cl::game_of(basedir, r.content_row())) r.pack_ask = r.args.game;
    } else {
      say(r, std::string(r.content_row().what) +
                 " is not in that folder yet. Add it there with "
                 "ADD GAME on SELECT GAME. Until you do, you play on from " +
                 cl::short_path(was_playing) + ".");
    }
  } else if (ge::classic::content::home_of(was_playing) != had_home) {
    r.folder_ask = d.opening = was_playing;  // the same install, which keeps its own things now
  }
  r.save_settings();
}

}  // namespace

std::string prefs_folder(const cl::Args& args) {
  std::vector<std::string> plus = args.plus;
  const std::string prefs = ge::platform::prefs_dir("gameengine2", "shooters_edge");
  const std::string home = cl::carried_home(cl::placed_folder(ge::platform::app_dir()), prefs,
                                            cl::take_folder_words(&plus));
  return home.empty() ? prefs : home;
}

bool follow_home(MainRun& r, const std::string& basedir) {
  const cl::DataSwitch& d = r.early.data;
  ge::classic::content::set_played_install(basedir);
  const std::string servers = cl::shared_data_of(d.folders, basedir);
  shooters_edge::net::set_shared_data(servers);
  r.early.game_menu.servers().game.folder = servers;
  std::vector<fs::path> files = cl::settings_files(d.folders, d.placed, basedir);
  if (files == r.series) return false;
  r.series = std::move(files);
  return true;
}

std::string start_folders(cl::DataSwitch& d, cl::Args& args, const std::string& prefs,
                          const std::vector<cl::FoundInstall>& installs,
                          std::vector<fs::path>& series, cl::BaseGame& base) {
  d.placed = cl::placed_folder(ge::platform::app_dir());  // relative paths' start
  const cl::FolderWords said = cl::take_folder_words(&args.plus);
  d.folders = cl::open_folders(d.placed, prefs, said);
  series = cl::series_settings_files(d.folders.root, d.placed);
  base = cl::read_base_game(series, args.plus);
  base.from = d.placed;
  cl::place_game(d.folders, said, base.game, d.placed);
  cl::settle_installs(base, d.folders, args.plus);
  cl::demo_packings_look_in(base, d.folders.root);
  d.note = cl::use_folders(d.folders, d.placed);
  // A game pointed at is copied into the data folder and played from there.
  std::string first = cl::take_in_basedir(&base, d.folders, cl::played_live(args));
  constexpr std::string_view only = profiles::only_built_game();
  const std::string game = base.game.empty() ? std::string(only) : base.game;
  const bool away = !d.folders.out_of_reach(game).empty();  // its folder is not there: no other's
  if (first.empty() && !away) first = cl::only_game_install(installs, base);
  cl::choose_folder(args, first.empty() ? base : cl::BaseGame{},
                    cl::own_game_folder(d.folders.root));  // Shooter's Edge's own: <folder>/se
  if (away) args.ask_install = false;  // its folder comes back with its drive: none is asked for
  ge::classic::content::set_played_install(args.basedir);
  series = cl::settings_files(d.folders, d.placed, args.basedir);
  return first;
}

std::string setup_note(MainRun& r) {
  std::string note = cl::folders_note(r.early.data.folders, r.args.profile);
  if (!r.early.data.note.empty()) note += (note.empty() ? "" : " ") + r.early.data.note;
  return note.empty() ? cl::first_run_note() : note;
}

void data_frame(MainRun& r) {
  cl::DataSwitch& d = r.early.data;
  auto& game_menu = r.early.game_menu;
  auto& console = r.early.console;
  if (d.move.running()) {
    std::string error;
    if (d.move.finished(&error)) {
      if (error.empty())
        change_folders(r, true);
      else
        keep_folders(r, error + " Your data stays in " + cl::short_path(d.change.from) +
                            "; what was copied is not used.");
    }
    d.move.show(r.con_view);
    return;
  }
  // The game plays from the new folder (or what it would open with has been let go): the old
  // files go. Refused, the old files stay for it.
  if (d.removing && r.folder_ask.empty() && !r.copy_in.running()) {
    d.removing = false;
    if (d.opening.empty() || r.args.basedir == d.opening) {
      cl::move_remove(d.move.state());
      for (const std::string& line : cl::move_words(d.move.state())) say(r, line);
    } else {
      say(r, "The game did not open from the new folder, so its old files were not removed.");
    }
    d.saved = true;  // the other setting may ask for a change too
  }
  if (const std::string answer = d.change.asked ? game_menu.take_answer() : std::string();
      !answer.empty()) {
    if (answer == "yes")
      d.move.start(d.change.from, d.change.to, cl::moved_place(d.folders, d.change));
    else if (answer == "no")
      change_folders(r, false);
    else
      keep_folders(r, "Your data stays in " + cl::short_path(d.change.from) + ".");
  }
  if (!d.saved || d.change.asked || d.removing || r.copy_in.running() || !r.folder_ask.empty())
    return;
  d.saved = false;
  d.change = cl::folder_change(console, d.folders, r.args.profile, d.placed);
  if (!d.change.error.empty()) return keep_folders(r, d.change.error);
  if (!d.change.asked) return;
  std::error_code ec;
  const cl::FolderSize size = fs::equivalent(d.change.from, d.change.to, ec)
                                  ? cl::FolderSize{}
                                  : cl::folder_size(d.change.from);
  if (size.files == 0) return change_folders(r, false);
  r.con_view.set_open(false);
  game_menu.ask(r.menu_host, cl::move_question(d.change, size));
}

void ask_packing(MainRun& r, const cl::PackingFiles& files, const std::string& demo,
                 const std::vector<std::string>& with) {
  cl::PackingDesk& p = r.early.packing;
  if (r.early.data.change.asked || p.fetch.files != nullptr) return;  // one question at a time
  p = cl::PackingDesk{.asked = &files, .by_hand = false, .demo = demo, .with = with, .fetch = {}};
  r.con_view.set_open(false);
  r.early.game_menu.ask(r.menu_host, cl::packing_question(files));
}

void packing_frame(MainRun& r) {
  cl::PackingDesk& p = r.early.packing;
  const double now_s = static_cast<double>(ge::platform::now_ns()) * 1e-9;
  const auto setting = [&r](const char* name) {
    const ge::console::Cvar* v = r.early.console.cvars().find(name);
    return v != nullptr ? v->value : std::string();
  };
  const auto play = [&r, &p] {
    r.early.bench_ask = p.demo;
    r.early.with_ask = p.with;
    r.early.play_ask = true;
    p = cl::PackingDesk{};
  };
  if (p.asked != nullptr) {
    const std::string answer = r.early.game_menu.take_answer();
    if (answer.empty()) return;
    const cl::PackingFiles& files = *std::exchange(p.asked, nullptr);
    if (answer != "yes") return;
    if (p.by_hand) return play();
    cl::packing_fetch_start(p.fetch, files, setting(files.setting), setting("cl_http_proxy"),
                            now_s);
    r.early.game_menu.ask(r.menu_host, cl::packing_progress(p.fetch));
  }
  if (p.fetch.files == nullptr) return;
  if (!r.early.game_menu.take_answer().empty()) {  // he stopped it
    ge::net::http_cancel(p.fetch.http);
    p = cl::PackingDesk{};
    return;
  }
  if (!cl::packing_fetch_step(p.fetch, now_s)) {
    r.early.game_menu.tell_question(cl::packing_progress(p.fetch).lines);
    return;
  }
  const cl::PackingFiles& files = *std::exchange(p.fetch.files, nullptr);
  if (!p.fetch.where.empty()) {
    r.early.game_menu.hide();
    (void)r.early.game_menu.take_answer();  // the box closed by us, not stopped by him
    say(r, std::string(files.what) + "'s files are in " + cl::short_path(p.fetch.where) + ".");
    return play();
  }
  // No address gave them: no word of why, only what he can do himself.
  const std::string folder = files.folder();
  if (folder.empty()) return;
  p.asked = &files;
  p.by_hand = true;
  r.con_view.set_open(false);
  r.early.game_menu.ask(r.menu_host, cl::packing_by_hand(files, cl::short_path(folder)));
}

}  // namespace detail::main_window
}  // namespace shooters_edge::client
