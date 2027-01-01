// The engine's commands of a player's game CLI, one function each, defined by subject:
// settings.cpp (the player's config and the server's server.cfg), servers.cpp (the browser, one
// server's info and players, the remote console), launch.cpp (hosting, joining, the logs), path.cpp
// (the game's folders and files) and account.cpp (a player's account at a master's account
// service), script.cpp (the console language's guide and live lists), toolkit.cpp (the toolkit's
// groups, engine/cli/toolkit, which ge runs too).
// service.cpp (programs kept running by the system, service_plan.hpp).
// config.cpp and config_change.cpp (the player's configs looked at and changed).
// skills.cpp (the skills a player's agent gets).
// gamecli.cpp's table names them; nothing else calls them.
// masters.cpp keeps the masters every program shares.
//
// ge:summary The engine's game CLI commands, declared for the table in gamecli.cpp
// ge:keywords gamecli commands settings servers players rcon host join logs path account
// ge:skill agent-interface
// ge:test tests/gamecli_cli_test.cpp tests/gamecli_settings_test.cpp
#pragma once

#include <span>
#include <string_view>

#include "cli/game/gamecli.hpp"

namespace ge::gamecli {

// The toolkit's rows as this CLI's commands, and each one's flags (toolkit.cpp).
std::span<const Command> toolkit_commands();
std::span<const Flag> toolkit_flags(std::string_view command);
// Whether this game's CLI offers the toolkit row: every row that needs nothing, and those whose
// need the game offers (`Spec::offers`).
bool toolkit_offers(const Spec& spec, std::string_view command);

// The dedicated server's game: the one `ctx` names, else the CLI's one; null for none.
inline const server::ServerGame* server_game(const Ctx& ctx) {
  return ctx.spec.server_game_of != nullptr ? ctx.spec.server_game_of(ctx) : ctx.spec.server_game;
}

// How servers are asked: as those of the game `ctx` names, else as the CLI's one game's.
inline Asks asks(const Ctx& ctx) {
  const Spec& s = ctx.spec;
  if (s.asks_of != nullptr) return s.asks_of(ctx);
  return {s.default_port, s.lan_first, s.lan_last,  s.master_port, s.query,
          s.routes,       s.rcon,      s.read_rcon, s.masters.game};
}

int cmd_settings_list(Ctx& ctx);
int cmd_script_help(Ctx& ctx);  // script.cpp
int cmd_settings_get(Ctx& ctx);
int cmd_settings_set(Ctx& ctx);
int cmd_settings_reset(Ctx& ctx);
int cmd_server_settings(Ctx& ctx);
int cmd_settings_check(Ctx& ctx);
int cmd_settings_format(Ctx& ctx);
int cmd_settings_import(Ctx& ctx);
int cmd_server_check(Ctx& ctx);
int cmd_server_format(Ctx& ctx);
int cmd_server_set(Ctx& ctx);

int cmd_settings_search(Ctx& ctx);  // config.cpp
int cmd_settings_trace(Ctx& ctx);
int cmd_config_list(Ctx& ctx);
int cmd_config_show(Ctx& ctx);
int cmd_config_try(Ctx& ctx);
int cmd_config_save(Ctx& ctx);  // config_change.cpp
int cmd_config_use(Ctx& ctx);
int cmd_config_bind(Ctx& ctx);
int cmd_config_alias(Ctx& ctx);
int cmd_config_backups(Ctx& ctx);
int cmd_config_restore(Ctx& ctx);
int cmd_config_get(Ctx& ctx);  // config_file.cpp
int cmd_config_set(Ctx& ctx);
int cmd_config_remove(Ctx& ctx);

int cmd_servers(Ctx& ctx);  // servers_find.cpp
int cmd_servers_find(Ctx& ctx);
int cmd_servers_filters(Ctx& ctx);
int cmd_servers_join(Ctx& ctx);  // servers_join.cpp
// masters.cpp: the shared servers folder (net/shared_servers.hpp), `--shared-servers` or the
// player's own, and its files.
std::string shared_folder(const Ctx& ctx);
int cmd_masters(Ctx& ctx);
int cmd_masters_add(Ctx& ctx);
int cmd_masters_remove(Ctx& ctx);
int cmd_server_info(Ctx& ctx);
int cmd_players(Ctx& ctx);
int cmd_rcon(Ctx& ctx);
int cmd_route(Ctx& ctx);

int cmd_host(Ctx& ctx);
int cmd_host_list(Ctx& ctx);
int cmd_host_stop(Ctx& ctx);
int cmd_host_send(Ctx& ctx);
// The folder the game's programs are in (`--bin`, else the CLI's own).
std::string bin_dir(const Ctx& ctx);
// The last `lines` lines of a log.
std::string log_tail(const std::string& path, int lines);
// A command line as one string to show, quoted where a word needs it.
std::string shown_words(const std::vector<std::string>& argv);
// Whether a server answers its status query on this machine's `port` within `wait_ms`.
bool server_serves(const Ctx& ctx, int port, int wait_ms);

// service.cpp: the game's programs run as services of the system.
int cmd_service_add(Ctx& ctx);
int cmd_service_list(Ctx& ctx);
int cmd_service_show(Ctx& ctx);
int cmd_service_start(Ctx& ctx);
int cmd_service_stop(Ctx& ctx);
int cmd_service_restart(Ctx& ctx);
int cmd_service_remove(Ctx& ctx);
int cmd_service_run(Ctx& ctx);
// The hosted records of servers that are services given the process each runs as now (a reboot or
// a restart gives it another one).
void refresh_service_records(const Ctx& ctx);

int cmd_join(Ctx& ctx);
int cmd_link_open(Ctx& ctx);
int cmd_link_register(Ctx& ctx);
// The player's home folder (link.cpp); "" when it is not known.
std::string home_dir();

int cmd_account_signup(Ctx& ctx);
int cmd_account_signin(Ctx& ctx);
int cmd_account_code(Ctx& ctx);
int cmd_account_recover(Ctx& ctx);
int cmd_account_show(Ctx& ctx);
int cmd_friends_list(Ctx& ctx);
int cmd_friends_add(Ctx& ctx);
int cmd_friends_remove(Ctx& ctx);
int cmd_friends_block(Ctx& ctx);
int cmd_friends_unblock(Ctx& ctx);
int cmd_friends_invite(Ctx& ctx);
int cmd_friends_invites(Ctx& ctx);
int cmd_friends_status(Ctx& ctx);
int cmd_ranked_find(Ctx& ctx);
int cmd_ranked_status(Ctx& ctx);
int cmd_ranked_leave(Ctx& ctx);

// The window's program, and the window started with `argv` (its output in `<logs>/<log_name>.log`;
// `--dry-run` shows the command only); `what` finishes "the game is starting ...".
// A `--password` on the command line is shown as ***.
std::string window_path(const Ctx& ctx);
int start_window(Ctx& ctx, const std::vector<std::string>& argv, const std::string& log_name,
                 const std::string& what, const std::string& address);
int cmd_logs(Ctx& ctx);
int cmd_path(Ctx& ctx);            // path.cpp
int cmd_install_skills(Ctx& ctx);  // skills.cpp

}  // namespace ge::gamecli
