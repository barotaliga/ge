// THE WINDOW'S OWN WORDS OVER THE GAME IT PLAYS: what a player types in the window's console that
// goes to the match the window hosts or to the server it joined.
//
// - `map <name>`: the map played next (no name: the one played now).
// - `sv <line>`: a line for the hosted server's console (the administrator's words first).
// - The chat line (`say`, `say_team`, `say_near`): to the server joined, else to the match hosted;
//   refused while watching a broadcast or with nobody to read it.
// - `v_cshift <r> <g> <b> <strength>`: a tint over the view in open air (a mod stuffs it).
// - `vote`, `yes`, `no`: the vote on a setting (engine/server/vote.hpp).
// - A setting of the server the window runs (`timelimit 10`): set there.
// - Any other word the window does not know: to Quake II's rules, then to the campaign's.
//
// ge:summary The window's own words over the game it plays: map, sv, chat, v_cshift, vote, the rest
// ge:keywords map sv chat say say_team say_near v_cshift vote yes no unknown-word window-words
// ge:keywords hosted_setting_word host-setting timelimit fraglimit
// ge:skill shooter console
// ge:test tests/shooters_edge_game_commands_test.cpp
#pragma once

#include <functional>

#include <span>
#include <string>
#include <string_view>

#include "shooters_edge/classic/content/files.hpp"

namespace ge::console {
class Console;
class ConsoleView;
}  // namespace ge::console
namespace shooters_edge::client {
struct Listen;
struct TeamChat;
}  // namespace shooters_edge::client

namespace shooters_edge::net {

struct Remote;

// The words above on `con` and the chat line on `view`, over `listen`, `remote` and the map asked
// for next (`next_map`); each must outlive `con`, as `profile` (the window's game, as it changes)
// must, whose server's settings are then taken by name (`hosted_setting_word`). `first`, when set,
// sees a line the console does not know before the games do (the window's own: `pause` over a demo
// played), true when it took it.
void add_window_words(ge::console::Console& con, ge::console::ConsoleView& view,
                      client::Listen& listen, Remote& remote, std::string& next_map,
                      const std::function<bool(const std::string& line)>* first = nullptr,
                      const std::string* profile = nullptr);

// A SERVER'S SETTING TYPED BY ITS NAME (`timelimit 10`) while the window hosts the match, or
// before its next map: set on the window's own server as `sv timelimit 10` sets it, or described
// when no value is given. `profile` is the window's game. False when the line names none, or on
// someone else's server.
bool hosted_setting_word(ge::console::Console& con, client::Listen& listen, const Remote& remote,
                         std::string_view profile, const std::string& line);

// `set timelimit 10` (and `seta`) over the console's own words: a name that is no setting of the
// window's but one of the server it hosts goes there as `hosted_setting_word` sends it, on the
// command line and in a cfg too. Any other name is the console's as before. `profile`, the
// window's game as it changes, must outlive `con`, as the other two must.
void take_set_words(ge::console::Console& con, client::Listen& listen, const Remote& remote,
                    const std::string* profile);

// The team chat's lines (client/chat/team_chat.hpp) to the server joined, else to the match hosted:
// its sending, whether a teammate is in the game, and the scene its %-codes read.
void wire_team_chat(client::TeamChat& chat, client::Listen& listen, Remote& remote);

// A PACK A SERVER SENT, KEPT: `name` as the server calls it ("baseq3/arena.pk3") written into
// the game's folder of `files` and mounted in its name's place among the folder's packs, as the
// next start mounts it, so the level that needs it reads.
// Kept only when the name is a plain pack file of that very folder (letters, digits, `-`, `_`
// and `.`, ending in .pk3, not one a leading `_` turns off) that is not there yet and whose
// bytes mount as an archive. A map's pack, named "<folder>/maps/<map>.pk3" (Quake III Arena's
// level played out of its map pack, games/q3/net/q3_remote.hpp), is written beside where its map
// would be and opened with the map, never mounted. False with `why` in a player's words otherwise;
// nothing is left behind then.
bool keep_fetched_pack(ge::classic::content::SearchPath& files, const std::string& name,
                       std::span<const uint8_t> bytes, std::string& why);

// THE FILES OF A SERVER JOINED: `remote`'s reads (a server's game folder: the window's own search
// path `files` when it is the same game, the base, or a folder the install does not hold, as `qw`
// often is; else that folder under `basedir`, mounted once) and its downloads (back into
// the archive they came from, else at their place in the game's folder;
// games/shooters_edge/classic/content/downloads.hpp), `locs_fetched` set when a map's place names
// come, and a pack it sends is kept (`keep_fetched_pack`). `basedir`, `game` and `profile` (the
// window's, as they change) must outlive `remote`.
void wire_remote_files(Remote& remote, ge::classic::content::SearchPath& files,
                       const std::string& basedir, const std::string& game,
                       const std::string& profile, bool& locs_fetched);

}  // namespace shooters_edge::net
