// A GAME'S SERVERS IN THE SERVER LIST: the four functions the engine's server list
// (net/server_list.hpp) asks a game for, over what differs between the games on this kit.
//
//   inline constexpr ListedGame kMine{.protocol = 68, .modes = kModes, .own_names = kNames};
//   ge::net::ServerQuery q = listed_query<kMine>();   // the four; the ids at our own masters are
//                                                     // the game's to fill
//
// - **The status ask** is the connectionless `getstatus`; the answer (browse.hpp) is read into
//   the engine's words: `sv_hostname` the name, `mapname`, `sv_maxclients` the seats, `game` the
//   mod's folder (else `gamename`, what a mod whose server names no folder calls itself; "" for
//   the game's own), `g_needpass` a password, `g_gametype` the mode by the game's names. A
//   player's line gives score, ping and name; every pair is kept as the server said it.
// - **The master ask** is `getservers <protocol> empty full` (servers with nobody in or no seat
//   left wanted too); the answer is `getserversResponse` and then, each after a `\`, six bytes a
//   server: its IPv4 address and its port, high byte first. An end word closes a list; a master
//   with many servers sends several answers.
// - **The short info ask** (`ListedGame::asks_info`, off by default) is a second question to each
//   server, the connectionless `getinfo`, for a game whose servers say in its short answer what
//   the status leaves out. Its pairs join the status's own, which win where both say a word.
//
// ge:summary The engine's server list asked and answered for any game on the kit
// ge:keywords server-list server-browser getstatus getservers master listed_query listedgame
// ge:keywords plain_listed_name colour-marks game-mode gamename protocol getinfo inforesponse
// ge:keywords second-question asks_info
// ge:skill gen3 net
// ge:test tests/gen3_server_list_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "net/server_list.hpp"

namespace ge::gen3 {

// What differs between the games.
struct ListedGame {
  int protocol = 0;                             // the number its master files servers under
  std::span<const char* const> modes;           // the list's word for each `g_gametype`, from 0
  std::span<const std::string_view> own_names;  // `game` or `gamename` words that are no mod
  bool asks_info = false;                       // the short info asked too (the header)
};

// A server's or a player's name without its colour marks (`^` and a letter or a figure), and
// without those left when a mod's own colours are wrapped in another's (`^^22`, `^^^222`).
std::string plain_listed_name(std::string_view name);

// The connectionless ask `words` into `out`; its size, or 0 when it does not fit.
size_t write_list_ask(std::string_view words, uint8_t* out, size_t cap);
// A status answer read; false when it is none.
bool read_listed_status(const ListedGame& game, const uint8_t* data, size_t size,
                        net::ServerInfo& out);
// A short info answer's pairs, in the server's order; false when it is none.
bool read_listed_info(const uint8_t* data, size_t size, net::ServerKeys& out);
// A master's answer's servers added to `out`; false when it is none.
bool read_master_list(const uint8_t* data, size_t size, std::vector<net::Address>& out);

// The four together for `kGame`, and the short info ask when it wants it.
template <const ListedGame& kGame>
net::ServerQuery listed_query() {
  net::ServerQuery q;
  q.status = [](uint8_t* out, size_t cap) { return write_list_ask("getstatus", out, cap); };
  q.read_status = [](const uint8_t* data, size_t size, net::ServerInfo& out) {
    return read_listed_status(kGame, data, size, out);
  };
  q.master = [](uint8_t* out, size_t cap) {
    return write_list_ask("getservers " + std::to_string(kGame.protocol) + " empty full", out, cap);
  };
  q.read_master = read_master_list;
  if (kGame.asks_info) {
    q.more = [](uint8_t* out, size_t cap) { return write_list_ask("getinfo", out, cap); };
    q.read_more = read_listed_info;
  }
  return q;
}

}  // namespace ge::gen3
