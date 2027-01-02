// `secli host templates` and `secli host new`: a server ready to play a game's mode, made from a
// template as `dotnet new` makes a project (docs/gamecli.md § Servers from a template).
//
// A TEMPLATE is a text file, games/<id>/templates/<name>.template, which nothing lists: what it is
// (`topic:` its name, `title:`, `about:`, `game:`, `kind:`, `mod:`, `get:`, `source:`, `mod-sets:`,
// `mod-settings:`, `note:`, one a line, a few more than once), a line of `---`, then the config
// itself, one setting a line with what it does beside it. The config runs as it stands: a
// parameter replaces the line of the setting it names, or adds one, so there is nothing in it to
// fill in and the file can be read, checked and started alone.
//
//   secli host new ktx-4on4 --name="Ann's league" --map=dm3 sv_antilag=1 --rcon
//
// writes servers/ktx_4on4.cfg beside the game's server.cfg: a file no server reads until it is
// started with it, and a kind of play for `sesv --scale` (docs/servers.md). It never writes over a
// file unless told to, refuses a setting the server does not know, and makes up the passwords
// itself, so none is typed on a command line; they are in the file, never in the answer.
//
// ge:summary secli host templates and host new: a competition server's config from a template
// ge:keywords secli host new templates template server-config competition league ktx 4on4 duel
// ge:keywords dotnet-new scaffold-server server-template read_template fill_template
// ge:skill shooter agent-interface
// ge:test tests/shooters_edge_cli_templates_test.cpp
#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "cli/game/gamecli.hpp"

namespace shooters_edge::cli {

struct ServerTemplate {
  std::string name;          // `ktx-4on4`
  std::string title;         // "KTX, teams of four", as a list shows it
  std::string about;         // what a match on it is, one or two sentences
  std::string game;          // the setting fs_basegame's word: `q1`
  std::string kind;          // the game's name in scaling.cfg: `qw`
  std::string mod;           // the mod's folder beside the game's ("": the game's own rules)
  std::string get;           // where the mod comes from
  std::string mod_sets;      // settings the mod gives a value itself, so a line here would be lost
  std::string mod_settings;  // settings only the mod knows
  std::vector<std::string> sources;  // the leagues, guides and configs the values come from
  std::vector<std::string> notes;    // what the one who hosts must know
  std::string cfg;                   // the config
};

// `text` read; false with `error` naming what is wrong in it.
bool read_template(std::string_view text, ServerTemplate& out, std::string& error);
// Every template of the games built in, by game and name.
const std::vector<ServerTemplate>& server_templates();
// `cfg` with each setting given its value: on its own line, which keeps its comment, else added at
// the end. False with `error` for a value no config line can hold.
bool fill_template(std::string& cfg, const std::vector<std::pair<std::string, std::string>>& set,
                   std::string& error);

std::vector<ge::gamecli::Command> template_commands();
std::vector<ge::gamecli::CommandFlags> template_command_flags();

}  // namespace shooters_edge::cli
