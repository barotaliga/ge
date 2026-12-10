// The words a player types that go to the server joined (remote.hpp): the lobby's, and the
// rules' words the console does not know, each sent as it is unless the joined game takes it its
// own way (net/join_quirks.hpp's `lobby_word`, `rules_word`).
//
// ge:summary The typed words sent to the server joined: the lobby's and the rules', by the game
// ge:keywords remote_lobby remote_rules_word lobby-words rules-words join-quirks
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_test.cpp tests/shooters_edge_lobby_test.cpp
#include <string>

#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"

namespace shooters_edge::net {

bool remote_lobby(Remote& r, const std::string& line) {
  if (!r.active || r.watch) return false;
  if (r.joined != nullptr && r.joined->quirks.lobby_word != nullptr &&
      r.joined->quirks.lobby_word(r, line))
    return true;
  remote_command(r, line);
  return true;
}

bool remote_rules_word(Remote& r, const std::string& line) {
  if (!r.active || r.watch) return false;
  if (r.joined != nullptr && r.joined->quirks.rules_word != nullptr)
    if (const int took = r.joined->quirks.rules_word(r, line); took >= 0) return took == 1;
  remote_command(r, line);  // Quake II's: every word the window does not know (`use Railgun`)
  return true;
}

}  // namespace shooters_edge::net
