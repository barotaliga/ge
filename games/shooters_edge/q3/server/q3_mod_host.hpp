// A MOD'S OWN GAME MODULE AS THE MATCH'S RULES: a server that loads a mod's compiled rules (its
// `vm/qagame.qvm`) runs them on the compiled-module VM (progs/qvm.hpp) in place of our C++ rules,
// and every host keeps working unchanged: the module's world is mirrored into the same `Q3Game`
// our rules fill, and the rules' entry points (`q3_game_start`, `q3_client_connect`,
// `q3_game_frame` ...) hand the moment to the module when `Q3Game::module` is set.
//
// - **Taking a module** (`q3_mod_take`): the file is checked and loaded; from the next map
//   start the module is the rules. Its settings live in the server's own console settings (a
//   name the server binds is the server's setting, an unknown one is created for the module),
//   its files are read through the host's reader and written only under the host's folder,
//   a folder's files listed by the host's lister.
// - **What the module asks** (its system calls, by number, answered in groups: the console and
//   settings, files, clients and texts, the world, the shared helpers): its prints and its error,
//   the settings and their records in its memory, the words of the line it was handed, files,
//   console lines (queued for the host, like our rules' `console`), where its entities and
//   clients live, drops, commands to clients, numbered texts, user info, the server's info, the
//   entity text token by token, and the world: traces, contents, links, the entities in a box,
//   contact, inline models, sight (the map's own visibility), doors' portals, a client's last
//   command, a snapped vector. The bots' library is absent: its calls answer 0 and `bot_enable`
//   is 0 by default, so a module plays without bots. Any other number stops the match with the
//   call's number named.
// - **The mirror** (after every call into the module): each entity's wire state, its server
//   part, whether it is in use and its class; each client's player state; the module's texts and
//   lines moved into `Q3Game`'s outputs (`config`, `config_changed`, `out`, `drops`, `printed`,
//   `console`, `portals`, `log`) for the host to carry as it carries our rules'.
//
// Everything the module does is a function of its bytes, the map, the settings and what the
// server tells it in order: its clock is the level's, its date is the host's fixed one.
//
// ge:summary A mod's own Quake III Arena game module (qagame.qvm) run as the match's rules
// ge:keywords q3 q3-mod-host qagame mod game-module compiled-module system-call mirror
// ge:keywords q3_mod_take module-host trap locate-game-data entity-token bot_enable
// ge:skill progs shooter
// ge:test tests/shooters_edge_q3_mod_host_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/q3/server/q3_game.hpp"

namespace ge::console {
class Cvars;
}

namespace shooters_edge::server {

// What the host lends a module: its console settings, a reader of the game's files (false when
// there is no such file) and the folder the module may write under (empty: it writes nothing).
struct Q3ModHost {
  ge::console::Cvars* cvars = nullptr;
  std::function<bool(std::string_view path, std::string& bytes)> read;
  std::string folder;
  // The files right in a folder of the game whose names end `ext` (any case), each by its name in
  // the folder, in name order; none when not set.
  std::function<std::vector<std::string>(std::string_view dir, std::string_view ext)> list;
  int32_t date_seconds = 0;  // the wall clock the module is told, in seconds since 1970
};

// Loads `file` as `g`'s rules from the next map start; false with the reason when the file is
// not a module the VM runs.
bool q3_mod_take(Q3Game& g, std::span<const uint8_t> file, Q3ModHost host, std::string& error);
// The module's own name for the moment, as the rules' entry points hand it over.
void q3_mod_start(Q3Game& g, std::string_view entities, const Q3Collide& map, int32_t time,
                  uint32_t seed, bool restart);
void q3_mod_end(Q3Game& g, bool restart);
std::string q3_mod_connect(Q3Game& g, int32_t n, bool first_time, bool is_bot);
void q3_mod_begin(Q3Game& g, int32_t n);
void q3_mod_user_info(Q3Game& g, int32_t n);
void q3_mod_disconnect(Q3Game& g, int32_t n);
void q3_mod_think(Q3Game& g, int32_t n, const gc::Q3Command& cmd);
void q3_mod_typed(Q3Game& g, int32_t n, std::span<const std::string_view> words);
bool q3_mod_console(Q3Game& g, std::span<const std::string_view> words);
void q3_mod_frame(Q3Game& g, int32_t time);

}  // namespace shooters_edge::server
