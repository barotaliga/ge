// A SERVER ANSWERS A BROWSER: the two connectionless asks a server list sends a
// server before anyone joins, and the heartbeat that puts a server on a master's list.
//
// - **`getinfo [challenge]`** is answered `infoResponse` and one info string: the challenge
//   word back as it came (an asker tells its own answers from a stranger's by it), the protocol,
//   the host's name, the map, how many clients are in, the seats, the game type and whether
//   the files are checked, then the game's own pairs (`BrowseFacts::more`: a game's client may
//   list only servers that name it). Short: a list asks every server for it.
// - **`getstatus [challenge]`** is answered `statusResponse`, the whole server info with the
//   challenge, and a line a client in: his score, his ping and his name in quotes. A client
//   past what one datagram holds is left out.
// - **A flood of asks** from addresses that may be forged would make the server a sender of
//   datagrams larger than the asks. The answers are drawn from a bucket (`BrowseBucket`): ten
//   at once, ten more a second, the asks past it left unanswered.
// - **A heartbeat** (`heartbeat <the game's word>`) tells a master the server is up; the master
//   then asks `getinfo` itself. One goes to each master every five minutes, and at once when the
//   server goes from empty to not, from full to not, or back (`Beats`).
//
// ge:summary Browser answers: getinfo, getstatus, the bucket, master heartbeats
// ge:keywords browse getinfo getstatus inforesponse statusresponse challenge heartbeat master
// ge:keywords server-list lan amplification bucket gamename info_answer status_answer beats_due
// ge:skill gen3 net
// ge:test tests/gen3_browse_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "net/address.hpp"

namespace ge::gen3 {

constexpr size_t kBrowseBytes = 1300;  // the most an answer's text is, to fit one datagram

struct BrowsePlayer {
  int32_t score = 0;
  int32_t ping = 0;
  std::string name;
};

// What a server tells a browser of itself now.
struct BrowseFacts {
  std::string server_info;  // the whole info string clients are told (config string 0)
  std::string host_name, map;
  int32_t protocol = 68;
  int32_t max_clients = 0;
  int32_t game_type = 0;
  bool pure = false;
  std::string game_folder;             // a mod's folder; "" for the base game
  int32_t min_ping = 0, max_ping = 0;  // the join's ping limits, told when set (ms)
  std::vector<BrowsePlayer> players;
  // The game's own pairs told in an info answer after the others, in this order.
  std::vector<std::pair<std::string, std::string>> more;
};

// The answers' text, the connectionless marker not in them. `challenge` is the asker's word; one
// an info string cannot carry is left out.
std::string info_answer(const BrowseFacts& facts, std::string_view challenge);
std::string status_answer(const BrowseFacts& facts, std::string_view challenge);

// An answer read, as a browser reads it: the info string, and for a status the players. False
// when `text` is not that answer.
bool read_info_answer(std::string_view text, std::string& info);
bool read_status_answer(std::string_view text, std::string& info,
                        std::vector<BrowsePlayer>& players);

// The answers a flood may draw (the header).
struct BrowseBucket {
  int32_t left = 10;
  int32_t filled_ms = 0;
  uint64_t answered = 0, unanswered = 0;
};
// True when an answer may go at `now_ms`, which is then drawn.
bool browse_draw(BrowseBucket& bucket, int32_t now_ms);

// The heartbeats to the masters.
struct Beats {
  std::vector<ge::net::Address> masters;
  int64_t next_ms = 0;  // the next round's time
  int fill = -1;        // the last round's fill: 0 empty, 1 some, 2 full; -1 none yet
  uint64_t sent = 0;
};
// The heartbeat's text for a game's word (the master's name for the game).
std::string heartbeat_text(std::string_view game_word);
// The masters a round goes to at `now_ms` with `clients` of `max_clients` in (none when it is not
// time and the fill did not move); `force` sends one anyhow (the server's going down).
std::vector<ge::net::Address> beats_due(Beats& beats, int64_t now_ms, int clients, int max_clients,
                                        bool force = false);

}  // namespace ge::gen3
