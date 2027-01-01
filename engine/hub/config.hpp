// HUB.CFG (docs/hub.md § Hosting it): a hub's settings in a file, read when the hub starts, in the
// console's own language (`// comments`, one `name value` a line, `exec` of another file). Every
// flag is a setting of the same name with `hub_` in front and `_` for `-` (`--browse-master` is
// `hub_browse_master`); the order is the settings' defaults, then the file, then the flags, so a
// flag given on the command line wins.
//
// THE FILE: `--cfg=<file>`, else `hub.cfg` in the folder the hub starts in, else none (the
// defaults alone). A file that is named but not there is refused; a line the console does not
// know is refused with its file and line.
//
// WHAT IT SHOWS:
// - `hub_games q1 q2`: the games whose servers and demos the pages show, of those the game's hub
//   knows (`HubSpec::games`); "" (the default) every one.
// - `hub_servers`: servers asked for their status by hand, no master between, host:port words; a
//   port range asks each port ("127.0.0.1:27500-27505"). `local` (the default) is the game's own
//   ports on this machine (`HubSpec::local_servers`): a match a player hosts from the game's
//   window shows on the hub with nothing set. "" none.
// - `hub_demos`: folders whose recordings the archive takes where they lie (never moved), looked
//   through every `hub_demos_every` seconds, five folders deep: replay files, runs, and the game's
//   own recordings it packs (`HubSpec::demo_pack`). `local` (the default) is where the game keeps
//   a player's own (`HubSpec::local_demos`). "" none. They need an archive: `hub_archive`, else
//   `hub-archive` in the folder the hub starts in.
//
// ge:summary hub.cfg: a hub's settings in a cfg file, the games shown, local servers and demos
// ge:keywords hub hub-cfg cfg config settings hub_games hub_servers hub_demos local load_hub_cfg
// ge:keywords hub_download hub_free hub_lock free-content port-range local-server local-demos
// ge:keywords games-shown
// ge:skill net console
// ge:test tests/hub_config_test.cpp
#pragma once

#include <string>
#include <vector>

#include "hub/main.hpp"
#include "hub/spec.hpp"
#include "net/address.hpp"
#include "net/status.hpp"

namespace ge::console {
class Console;
}

namespace ge::hub {

// Every setting on `con`, bound to `o`'s fields, each at the value `o` holds now.
void bind_hub_settings(console::Console& con, HubOptions& o);

// The hub.cfg `args` name (`--cfg=<file>`), else `hub.cfg` in the current folder when there is one,
// else "".
std::string hub_cfg_path(const std::vector<std::string>& args);

// The file at `path` run on the settings in `o`; false with its file, line and the next action.
bool load_hub_cfg(const std::string& path, HubOptions& o, std::string& error);

// `--cfg-trace[=<setting>]`: the settings files `args` read in order with the flags over them, or
// every place that set `name` and which is in force (console/trace.hpp's words), then the servers
// folder's files.
std::string hub_cfg_trace(const HubSpec& spec, const std::vector<std::string>& args,
                          const std::string& name);

// THE SETTINGS FOR A TOOL that shows or changes them (the game CLI): every one on `con`, each
// game's own too, bound to `o`, which must outlive it; then the hub.cfg and the flags of `args` run
// on them as a hub started with those does, its mistakes left in the console's problems.
void bind_hub_console(const HubSpec& spec, console::Console& con, HubOptions& o);
void read_hub_settings(console::Console& con, const std::vector<std::string>& args);

// `hub_servers`' words as addresses: `local` the game's own, a range a port each. False with the
// word and the next action.
bool hub_server_list(const HubSpec& spec, const std::string& words, std::vector<net::Address>& out,
                     std::string& error);

// `hub_demos`' words as folders: `local` the game's own.
std::vector<std::string> hub_demo_folders(const HubSpec& spec, const std::string& words);

// `hub_games`' words, each one the spec names; empty when every game is shown. False with the
// word and the names it knows.
bool hub_game_list(const HubSpec& spec, const std::string& words, std::vector<std::string>& out,
                   std::string& error);

// `hub_download` acted on: with 2 everything the hub draws and sends comes from `hub_free`
// (`o.content`), with 0 from an empty folder it makes in the archive; its stills are kept apart, no
// maps are fetched, and the packs' indexes of the run before are dropped, since the folder may have
// changed. False with what is wrong and the next action.
bool hub_download_ready(HubOptions& o, std::string& error);
// The line an operator reads when anybody can reach a hub that sends the game's own files; ""
// otherwise.
std::string hub_download_warning(const HubOptions& o);

// Whether a node with `record` is of one of `games` (none: every game). A TV node's own record
// says its game only by the recording it carries (`net::kVariantKey`); one that does not say is
// shown.
bool hub_shows(const HubSpec& spec, const std::vector<std::string>& games,
               const net::Status& record);

}  // namespace ge::hub
