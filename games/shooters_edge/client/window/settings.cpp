// The window's settings, the user info and the mouse on the binds (settings.hpp).
//
// ge:summary The window's settings kept in config.cfg, the user info sent, the mouse on binds
// ge:keywords settings save_settings send_user_info mouse_to_binds keys_to_menu catalog cvars-txt
// ge:skill console input
// ge:test tests/shooters_edge_listen_test.cpp
#include "shooters_edge/client/window/settings.hpp"

#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "console/auto_save.hpp"
#include "console/binds.hpp"
#include "console/catalog.hpp"
#include "console/cfg.hpp"
#include "console/cfg_tidy.hpp"
#include "core/num_text.hpp"
#include "core/output.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/game_configs.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/content/kept_games.hpp"
#include "shooters_edge/client/window/settings_report.hpp"
#include "ui/console_keys.hpp"

namespace shooters_edge::client {

std::filesystem::path settings_dir(const std::string& basedir, const std::string& game) {
  return std::filesystem::path(ge::classic::content::kept_path(
             (std::filesystem::path(basedir.empty() ? "." : basedir) / game).string())) /
         "settings";
}

std::vector<std::filesystem::path> game_config_files(const std::string& basedir) {
  namespace fs = std::filesystem;
  std::vector<fs::path> out;
  std::error_code ec;
  for (const fs::directory_entry& game : fs::directory_iterator(
           ge::classic::content::kept_path(basedir.empty() ? "." : basedir), ec)) {
    if (!game.is_directory(ec)) continue;
    for (const fs::directory_entry& f : fs::directory_iterator(game.path() / "settings", ec)) {
      const std::string name = f.path().filename().string();
      if (f.is_regular_file(ec) && name.starts_with("config.") && name.ends_with(".cfg"))
        out.push_back(f.path());
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

bool remove_player_configs(const std::vector<std::filesystem::path>& series,
                           const std::string& basedir, const std::string& game) {
  std::vector<std::filesystem::path> all = with_game_files(series);
  for (const std::filesystem::path& f : series)  // a game's own folder's: the shared ones too
    if (const std::filesystem::path shared = shared_config_of(f); !shared.empty() && shared != f)
      all.push_back(shared);
  all.push_back(settings_dir(basedir, game) / ge::console::kConfigFile);
  for (std::filesystem::path& f : game_config_files(basedir)) all.push_back(std::move(f));
  bool ok = true;
  for (const std::filesystem::path& f : all) {
    std::error_code ec;
    std::filesystem::remove(f, ec);
    ok = ok && !ec;
  }
  return ok;
}

std::filesystem::path series_settings_file(const std::string& data_root) {
  if (data_root.empty()) return {};  // no data folder: each game's file holds everything
  return std::filesystem::path(data_root) / "settings" / std::string(ge::console::kConfigFile);
}

std::vector<std::filesystem::path> series_settings_files(const std::string& data_root,
                                                         const std::string& placed) {
  std::vector<std::filesystem::path> out;
  if (data_root.empty()) return out;
  out.push_back(series_settings_file(data_root));
  if (placed.empty()) return out;
  const std::filesystem::path own =
      series_settings_file((std::filesystem::path(placed) / "data").string());
  std::error_code ec;
  if (std::filesystem::is_regular_file(own, ec) && !std::filesystem::equivalent(own, out[0], ec))
    out.push_back(own);
  return out;
}

namespace {

bool write_series(const std::filesystem::path& file, const std::string& text) {
  std::error_code ec;
  std::filesystem::create_directories(file.parent_path(), ec);
  std::ofstream out(file, std::ios::binary);
  const size_t head = std::min(text.find('\n'), text.size());  // cfg_save's own line stays first
  return out && (out << text.substr(0, head) << "\n" << kSeriesMark << text.substr(head));
}

// The player's own binds of a held button in our words: a key the loaded game's spelling holds
// (Quake III's and Quake II's `+moveup`, their jump) is written as the command it runs (`+jump`),
// so the series' config means the same in every game (Quake's `+moveup` only swims up).
void binds_in_our_words(ge::console::Console& con) {
  const std::vector<std::pair<std::string, std::string>> synonyms = con.command_synonyms();
  const auto ours = [&synonyms](std::string_view word) -> const std::string* {
    for (const auto& [name, target] : synonyms)
      if (name == word) return &target;
    return nullptr;
  };
  for (const ge::console::BindChange& c : con.binds().changes()) {
    if (c.command.size() < 2 || c.command[0] != '+') continue;
    const size_t end = std::min(c.command.find_first_of(" ;"), c.command.size());
    std::string word = c.command.substr(0, end);
    std::transform(word.begin(), word.end(), word.begin(),
                   [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    if (const std::string* target = ours(word); target != nullptr)
      con.binds().set(c.mode, c.key, *target + c.command.substr(end));
  }
}

// The engine's `config.cfg` is the series' for the length of `run` (the console's own is the loaded
// game's file, client/window/settings.hpp); a session's own config stays the one.
void with_series_config(ge::console::Console& con, const std::filesystem::path& series,
                        const std::function<void()>& run) {
  if (series.empty() || !con.config_file().empty()) return run();
  con.set_config_file(series);
  run();
  con.set_config_file({});
}

// Which config a save is for: the one in force, the series' even when the game has its own, or
// the game's own, made when it has none.
enum class SaveFor : uint8_t { in_force, series, game };

bool write_settings(ge::console::Console& con, const std::filesystem::path& series, SaveFor to) {
  namespace con_ = ge::console;
  const bool split = !series.empty() && con.config_file().empty();
  binds_in_our_words(con);
  // The loaded game's own values of common settings go with it; other games' wait in the series'.
  const std::string game = con.cvars().scope();
  const auto mine = [&game](std::string_view s) { return s == game; };
  const auto others = [&game](std::string_view s) { return s != game; };
  const auto outside = [](std::string_view l) { return !is_game_layer(l) && l != kLayerInstalls; };
  // Each written pretty, every setting with its description beside it (console/cfg_tidy.hpp). What
  // a game keeps for itself (console/cvar.hpp § PER GAME) is in its own file alone.
  const std::string own =
      con_::saved_pretty(con, split ? con.save_text({.binds = false,
                                                     .layers = is_game_layer,
                                                     .scopes = mine,
                                                     .per_game = con_::SavePerGame::own})
                                    : con.save_text());
  // The game's own file first: what the series' config still holds for the game is there by then.
  // The catalog beside it: every setting described, for the player's CLI (console/catalog.hpp).
  const bool one_file = !con.config_file().empty();
  const bool leave = to == SaveFor::game && !split && !one_file;  // that file is every game's
  const bool own_written = (leave || con.write_file(con_::kConfigFile, own)) &&
                           con.write_file(con_::kCatalogFile, con_::catalog_text(con.cvars()));
  if (own_written) con.write_file(kCommandsFile, commands_text(con));
  // A game with its own config (classic/game_configs.hpp) keeps the player's changes there, and
  // the series' config stays as it was, so the other games never see them.
  const bool game_own =
      to != SaveFor::series && !one_file && ge::classic::save_game_config(con, to == SaveFor::game);
  // The game played is no one game's setting: kept in the series' config all the same, or the
  // next start would open the one before.
  if (split && game_own && con.cvars().find(kBaseGame) != nullptr)
    with_series_config(con, series, [&con] { con_::keep_setting(con, kBaseGame); });
  if (split && !game_own &&
      !write_series(series, con_::saved_pretty(
                                con, con.save_text({.binds = true,
                                                    .bind_changes = true,
                                                    .layers = outside,
                                                    .scopes = others,
                                                    .per_game = con_::SavePerGame::left_out})))) {
    ge::core::output::status("shooters_edge: the settings were not saved: " + series.string() +
                             " cannot be written; next: check the data folder's permissions");
    return false;
  }
  // The next start opens the game played now by what the shared config says, not this folder's own.
  if (const std::filesystem::path shared = shared_config_of(series);
      split && !shared.empty() && shared != series && con.cvars().find(kBaseGame) != nullptr)
    with_series_config(con, shared, [&con] { con_::keep_setting(con, kBaseGame); });
  // Each game's folder in its own file, and nowhere else (kept_games.hpp).
  if (std::filesystem::path failed;
      split && !save_game_files(con.cvars(), series, game_own, &failed)) {
    ge::core::output::status(
        "shooters_edge: the games' folders were not saved: " + failed.string() +
        " cannot be written; next: check the data folder's permissions");
    return false;
  }
  if (own_written) return true;
  const std::filesystem::path dir =
      con.search_path().empty() ? std::filesystem::path(".") : con.search_path()[0];
  const std::filesystem::path file =
      con.config_file().empty() ? dir / ge::console::kConfigFile : con.config_file();
  ge::core::output::status("shooters_edge: the settings were not saved: " + file.string() +
                           " cannot be written; next: check the game folder's permissions");
  return false;
}

}  // namespace

bool save_settings(ge::console::Console& con, const std::filesystem::path& series, bool to_series) {
  return write_settings(con, series, to_series ? SaveFor::series : SaveFor::in_force);
}

bool auto_save_settings(ge::console::Console& con, const std::filesystem::path& series) {
  namespace con_ = ge::console;
  con_::SaveTo to = con_::SaveTo::config;
  with_series_config(con, series, [&] { to = con_::auto_save(con); });
  if (to != con_::SaveTo::nothing)
    return write_settings(con, series,
                          to == con_::SaveTo::game_config ? SaveFor::game : SaveFor::in_force);
  // A game added is no setting: it has a file of its own.
  std::filesystem::path failed;
  return series.empty() || !con.config_file().empty() ||
         save_game_files(con.cvars(), series, false, &failed);
}

void add_auto_save_setting(ge::console::Console& con,
                           const std::vector<std::filesystem::path>& series) {
  ge::console::add_auto_save(con);
  // The engine keeps a typed change at once in config.cfg: the series' here.
  const auto keep = con.cvars().find(ge::console::kAutoSaveName)->on_change;
  con.cvars().on_change(
      ge::console::kAutoSaveName, [&con, &series, keep](const ge::console::Cvar& v) {
        with_series_config(con, series.empty() ? std::filesystem::path() : series.back(),
                           [&] { keep(v); });
      });
}

void add_save_global_command(ge::console::Console& con,
                             const std::vector<std::filesystem::path>& series) {
  con.add_command("cfg_save_global",
                  "cfg_save_global: Saves your settings to your own config, the one every copy of "
                  "the game reads. It does so even when this copy keeps a config of its own.",
                  [&series](ge::console::Console& c, const ge::console::Args&) {
                    if (series.empty()) {
                      c.print("There is no folder of your own to save the settings in.");
                    } else if (save_settings(c, series.front(), true)) {
                      c.print("Saved the settings to " + series.front().string() + ".");
                    } else {
                      c.print("Couldn't save the settings to " + series.front().string() + ".");
                    }
                  });
}

void add_series_config_commands(ge::console::Console& con,
                                const std::vector<std::filesystem::path>& series,
                                const std::function<void()>& save) {
  namespace con_ = ge::console;
  if (series.empty() || !con.config_file().empty()) return;
  // The named config's folder first, the console's own after it, for the length of `run`.
  const auto in_series = [&series](con_::Console& c, const std::function<void()>& run) {
    std::vector<std::filesystem::path> dirs = c.search_path();
    std::vector<std::filesystem::path> first{series.back().parent_path()};
    first.insert(first.end(), dirs.begin(), dirs.end());
    c.set_search_path(first);
    run();
    c.set_search_path(dirs);
  };
  if (const auto it = con.commands().find("cfg_save"); it != con.commands().end()) {
    con_::CommandFn named = it->second.fn;
    con.add_command(
        "cfg_save",
        "cfg_save [<name>]: Saves what you changed from the defaults (settings, aliases and key "
        "binds) to your config for every game, as the game does on its own. With a name, saves "
        "<name>.cfg beside it instead (.cfg may be left off), which changes only when you save it "
        "again and is read only by cfg_load <name>. A setting left at its default is not saved, "
        "so a new default reaches it.",
        [named, in_series, &save](con_::Console& c, const con_::Args& a) {
          if (a.size() < 2) {
            save();
            c.print("Saved your settings.");
            return;
          }
          in_series(c, [&] { named(c, a); });
        });
    con.set_command_related("cfg_save", "cfg_load cfg_save_game cfg_reset exec");
  }
  if (const auto it = con.commands().find("cfg_load"); it != con.commands().end()) {
    con_::CommandFn load = it->second.fn;
    con.add_command(
        "cfg_load",
        "cfg_load [<name>]: Runs a config you saved with cfg_save <name> (.cfg may be left off), "
        "or this game's saved settings without a name.",
        [load, in_series](con_::Console& c, const con_::Args& a) {
          if (a.size() < 2) {
            load(c, a);
            return;
          }
          in_series(c, [&] { load(c, a); });
        });
    con.set_command_related("cfg_load", "cfg_save cfg_load_game exec");
  }
}

void add_user_info_cvars(ge::console::Console& con, UserInfo& info) {
  {
    // Every classic game's, each with its own default (Quake's here; Quake II says its own).
    ge::console::CvarLayer classic(con.cvars(), kLayerClassic);
    con.cvars().bind({.name = "rate",
                      .fallback = "2500",
                      .flags = ge::console::kArchive | ge::console::kUserInfo,
                      .help = "How many bytes a second a joined server may send you.",
                      .kind = ge::console::CvarKind::integer,
                      .min = 500,
                      .max = 1000000,
                      .values = "500..1000000: that many bytes a second, held to the server's "
                                "own bounds (2500 the default)",
                      .related = "cl_c2spps"},
                     &info.rate);
    con.cvars().bind({.name = "password",
                      .fallback = "",
                      .flags = ge::console::kUserInfo,
                      .help = "The password a closed server asks of its players.",
                      .kind = ge::console::CvarKind::text,
                      .values = "\"\": none (the default); TEXT: sent when you join",
                      .related = "connect"},
                     &info.password);
    con.cvars().bind(
        {.name = "spectator",
         .fallback = "",
         .flags = ge::console::kUserInfo,
         .help = "Whether you join a server to watch rather than to play.",
         .kind = ge::console::CvarKind::text,
         .values = "\"\" or 0: play (the default); 1: watch; TEXT: watch a server that "
                   "asks its spectators for that password",
         .related = "observe connect password"},
        &info.spectator);
    con.cvars().bind({.name = "msg",
                      .fallback = "1",
                      .flags = ge::console::kArchive | ge::console::kUserInfo,
                      .help = "The least important messages a joined server sends you.",
                      .kind = ge::console::CvarKind::integer,
                      .min = 0,
                      .max = 3,
                      .values = "0: pickups and everything; 1: from medium up, no pickups (the "
                                "default); 2: important ones and chat; 3: chat alone"},
                     &info.msg);
    con.cvars().bind({.name = "noaim",
                      .fallback = "0",
                      .flags = ge::console::kArchive | ge::console::kUserInfo,
                      .help = "Whether you ask a joined QuakeWorld server for no aim help on "
                              "rockets and grenades.",
                      .kind = ge::console::CvarKind::boolean,
                      .values = "0: the server's aim help (the default); 1: none",
                      .related = "aimhelp"},
                     &info.noaim);
  }
  ge::console::CvarLayer shell(con.cvars(), kLayerShell);  // client/window/cvar_layers.hpp
  // Quake's one word for both colours: `color 4` dresses you all in one, `color 4 12` apart.
  con.add_command("color",
                  "color <shirt> [pants]: Sets your shirt and pants colours, 0 to 13 each; one "
                  "number sets both. Alone, it shows them.",
                  [&info](ge::console::Console& c, const ge::console::Args& a) {
                    if (a.size() < 2) {
                      c.print("Your shirt is colour " + std::to_string(info.top) +
                              " and your pants colour " + std::to_string(info.bottom) + ".");
                      c.print("To change them: color <shirt> [pants], each 0 to 13.");
                      return;
                    }
                    // Each value as Quake keeps it: its low four bits, past 13 held at 13 (16 is 0,
                    // 15 is 13).
                    const auto colour = [](const std::string& text) {
                      return std::to_string(std::min(std::atoi(text.c_str()) & 15, 13));
                    };
                    c.cvars().set("topcolor", colour(a[1]), ge::console::Source::local);
                    c.cvars().set("bottomcolor", colour(a.size() >= 3 ? a[2] : a[1]),
                                  ge::console::Source::local);
                  });
  con.set_command_related("color", "topcolor bottomcolor");
  for (const auto& [name, field, what] :
       {std::tuple{"topcolor", &info.top,
                   "Your shirt's colour, which a team game sets to the team's."},
        std::tuple{"bottomcolor", &info.bottom,
                   "Your pants' colour, which a team game sets to the team's."}})
    con.cvars().bind({.name = name,
                      .fallback = "0",
                      .flags = ge::console::kArchive | ge::console::kUserInfo,
                      .help = what,
                      .kind = ge::console::CvarKind::integer,
                      .min = 0,
                      .max = 13,
                      .values = "0..13: that colour of the palette's rows (0 the default)"},
                     field);
  // A figure or a skin of one game is not in another: each keeps its own, and what a player had
  // while the games shared them goes to every game.
  constexpr uint32_t kLooks = ge::console::kArchive | ge::console::kUserInfo |
                              ge::console::kPerGame | ge::console::kOldToAll;
  con.cvars().bind({.name = "skin",
                    .fallback = "",
                    .flags = kLooks,
                    .help = "The skin others see you in: a picture in their skins folder.",
                    .kind = ge::console::CvarKind::text,
                    .values = "\"\": theirs to choose (the default); TEXT: skins/TEXT.pcx",
                    .related = "model"},
                   &info.skin);
  con.cvars().bind({.name = "model",
                    .fallback = "",
                    .flags = kLooks,
                    .help = "The figure others see you as: a folder in their players folder.",
                    .kind = ge::console::CvarKind::text,
                    .values = "\"\": the game's own (the default); TEXT: players/TEXT/",
                    .related = "skin"},
                   &info.model);
  con.cvars().bind(
      {.name = "cl_speedjump",
       .fallback = "0",
       .flags = ge::console::kArchive | ge::console::kUserInfo,
       .help = "Whether the easy jump strafes for you when you hold forward and jump, at the share "
               "the server's pm_speedjump sets.",
       .kind = ge::console::CvarKind::boolean,
       .values =
           "0: off (the default); 1: the game weaves the hops for speed and the mouse steers"},
      &info.speedjump);
  con.cvars().bind(
      {.name = "cl_speedjump_view",
       .fallback = "0.5",
       .flags = ge::console::kArchive,
       .help = "How much of the easy jump's left and right swing your view shows.",
       .kind = ge::console::CvarKind::number,
       .min = 0,
       .max = 1,
       .values =
           "0: a still view; 0..1: that share; 1: all of it, as a strafer sees (0.5 the default)"},
      &info.speedjump_view);
}

void send_user_info(Listen& l, const ge::console::Console& con, UserInfo& info) {
  if (l.server == nullptr) return;
  const ge::console::Cvar* n = con.cvars().find("name");
  const std::string name = n != nullptr && !n->value.empty() ? n->value : "player";
  // The easy jump's ask again whenever the slot lost it (a rejoin clears the server's user info).
  if (l.server->sv.clients[0].active && l.server->sv.clients[0].speedjump != info.speedjump)
    l.rules->user_info(0, "cl_speedjump", info.speedjump ? "1" : "0");
  // Rules that hold the view to the field of view they are told (a game module's `sent_fov`).
  const ge::console::Cvar* lens = con.cvars().find("fov");
  bool told = false;
  std::string fov = info.sent_fov;
  for (const ClientModule* m : client_modules()) {
    double sent = 0;
    if (lens == nullptr || m->sent_fov == nullptr ||
        !m->sent_fov(l, std::strtod(lens->value.c_str(), nullptr), sent))
      continue;
    told = true;
    fov = ge::core::num::to_string(sent);
    break;
  }
  // The stride view drawn here (v_stride, v_stride_gun): rules that work the walk out themselves
  // (Quake II's) leave theirs out (`cl_stride`: 1 the view's, 2 the gun's), so it is not drawn
  // twice. Told a new server only when asked for.
  const auto on = [&con](const char* cvar) {
    const ge::console::Cvar* c = con.cvars().find(cvar);
    return c != nullptr && c->on();
  };
  const std::string stride =
      std::to_string((on("v_stride") ? 1 : 0) | (on("v_stride_gun") ? 2 : 0));
  if (l.server == info.sent_to && name == info.name && info.top == info.sent_top &&
      info.bottom == info.sent_bottom && info.skin == info.sent_skin &&
      info.model == info.sent_model && fov == info.sent_fov && stride == info.sent_stride)
    return;
  const bool fov_new = l.server != info.sent_to || fov != info.sent_fov;
  const bool stride_new = l.server != info.sent_to ? stride != "0" : stride != info.sent_stride;
  info.sent_fov = fov;
  info.sent_stride = stride;
  info.sent_to = l.server;
  info.name = name, info.sent_top = info.top, info.sent_bottom = info.bottom;
  info.sent_skin = info.skin;
  const bool model_named = !info.model.empty() || !info.sent_model.empty();  // none: not sent
  info.sent_model = info.model;
  l.opt.player = name;
  namespace sv = shooters_edge::server;
  // A match's server tells every client (ListenHost::set_info); a campaign's rules take it.
  const auto set = [&l](const std::string& key, const std::string& value) {
    if (l.host)
      l.host->set_info(l.host->game, key, value);
    else
      l.rules->user_info(0, key, value);
  };
  set("name", name);
  set("skin", info.skin);
  if (model_named) set("model", info.model);
  if (told && fov_new) set("fov", fov);
  if (stride_new) set("cl_stride", stride);
  if (l.room) return;  // a team game's lobby wears the team's colours (lobby.cpp)
  set("topcolor", std::to_string(info.top));
  set("bottomcolor", std::to_string(info.bottom));
}

void mouse_to_binds(ge::console::Console& con, const ge::input::InputState& in,
                    const ge::input::Queue* queue) {
  // Each edge at the time its event came (the queue's last of that button and way), so a held
  // button's `+` command counts a click's true length; none in the queue: now.
  const auto at = [queue](int b, bool down) -> int64_t {
    if (queue == nullptr) return 0;
    for (auto e = queue->events.rbegin(); e != queue->events.rend(); ++e)
      if (e->type == ge::input::EventType::mouse_button && e->code == b && (e->v[0] != 0) == down)
        return ge::ui::console_time(*queue, *e);
    return 0;
  };
  for (int b = 0; b < 5; b++) {
    const std::string key = "mouse" + std::to_string(b + 1);
    if (in.mouse.buttons.went_down(b)) con.key(key, true, ge::console::BindMode::game, at(b, true));
    if (in.mouse.buttons.went_up(b)) con.key(key, false, ge::console::BindMode::game, at(b, false));
  }
  if (in.mouse.wheel_y != 0) {
    const char* wheel = in.mouse.wheel_y > 0 ? "mwheelup" : "mwheeldown";
    con.key(wheel, true);
    con.key(wheel, false);
  }
  con.run();
}

void keys_to_menu(shooters_edge::menu::GameMenu& menu, shooters_edge::menu::Host& host,
                  const ge::input::Queue& queue, const ge::input::InputState& in) {
  if (!menu.waiting_key()) return;
  for (const ge::input::Event& e : queue.events) {
    if (e.type != ge::input::EventType::key || e.v[0] <= 0.5f || e.aux != 0) continue;
    const std::string_view key = ge::console::usage_key(e.code);
    if (!key.empty()) menu.press_key(key, host);
  }
  for (int b = 0; b < 5; b++)
    if (in.mouse.buttons.went_down(b)) menu.press_key("mouse" + std::to_string(b + 1), host);
  if (in.mouse.wheel_y != 0) menu.press_key(in.mouse.wheel_y > 0 ? "mwheelup" : "mwheeldown", host);
}

}  // namespace shooters_edge::client
