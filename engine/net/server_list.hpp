// THE SERVER LIST: what a game's server browser reads when its servers answer a STATUS QUERY of
// the game's own protocol (a game whose servers are not the engine's sessions; those are
// directory.hpp's). The game hands it its protocol as a table of functions (`ServerQuery`):
// the status query's bytes, the reply read into a `ServerInfo`, and, when the game has masters,
// the master's query and its reply read into addresses. The list does the rest, the same for
// every game:
//
// - ONE REFRESH gathers servers from three places: the LAN (the status query broadcast to each of
//   `lan`, a broadcast address on a port the game's servers listen on; whoever answers inside
//   `lan_wait_us` is found), the MASTERS (each asked for its list, again every `master_timeout_us`
//   up to `master_tries` times; every address any master gives is queried), the engine's own
//   masters (`own_masters`: the ones the game's servers beat to with `sv_master`, asked for the
//   game nodes of the query's `protocol` a page at a time, net/master.hpp), and the servers the
//   player named (`servers`, or `server_list_add` for one typed in). A browser that also reads
//   the rendezvous's list (a Directory of the query's `listing`, directory.hpp) takes its games
//   in with `server_list_take_listed`: each is queried like the rest and shown before it answers
//   with what its advert says, since a host behind a home router that lets no stranger in never
//   answers; its session's id is kept for the join through the rendezvous (reach.hpp).
// - EVERY SERVER IS QUERIED: the status query sent straight to it, `tries` times at most, again
//   when no reply came in `timeout_us`. A reply is matched to its server by the address it came
//   from; the time from the query's send to the update that read its reply is the server's PING
//   (so it includes the wait for the caller's next frame: a browser updates every frame). The
//   sends are paced, one every `gap_us` round the whole list, so a refresh of a master's thousand
//   servers does not burst.
// - A VIEW is the rows that pass a filter (full, empty, unanswered, a ping bound, a part of the
//   name, the map or the mode, an INFO FILTER on the server's own keys), sorted by ping, players,
//   name, map or mode, ties broken by name and then the address, so the same entries always give
//   the same rows; or sorted by a browser's columns in turn (`ServerSortKey`), each either way.
// - A SECOND QUESTION (`ServerQuery::more`), when the game has one: a server that answered is asked
//   it too, and its answer adds the words the first left out. The list shows the server meanwhile.
// - A LIVE UPDATE asks one answered server again (`server_list_requery`) while its rows stay.
//
//   server_list_init(l, config, query, transport)   a socket of the browser's own
//   server_list_refresh(l, now)                      when the browser opens, or the player asks
//   every frame: server_list_update(l, now)          replies read, queries sent
//   server_list_view(l, filter, sort, rows)          the rows to draw
//
// The clock is the caller's: a refresh over the simulated network replays to the bit.
//
// ge:summary The server list: status queries to the LAN, the masters and named servers, pinged
// ge:keywords net server-list server-browser status-query master-server masters lan broadcast
// ge:keywords own-masters sv-master info-filter parse_info_filter info_filter_passes requery
// ge:keywords server_list_requery sort-keys server-column hide-not-empty live-update
// ge:keywords second-question server-more read_more kept-server server_list_keep people bots want
// ge:keywords ping refresh filter sort full empty mode map players slots skill join favourites
// ge:skill net
// ge:test tests/net_server_list_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "net/address.hpp"
#include "net/directory.hpp"
#include "net/master.hpp"
#include "net/status.hpp"
#include "net/transport.hpp"

namespace ge::net {

// A server's words about itself, key and value, in the order it sent them.
using ServerKeys = std::vector<std::pair<std::string, std::string>>;

// One player a server's reply lists.
struct ServerPlayer {
  std::string name, team;
  int frags = 0;
  int ping_ms = 0;
  bool spectator = false;
  bool bot = false;                                   // as the reader can tell
  int minutes = -1;                                   // on the server; -1: not said
  uint8_t top = kNoColourRow, bottom = kNoColourRow;  // as StatusPlayer's
};

// What a server says about itself, in the engine's words; the game's reader fills what its
// protocol carries and leaves the rest.
struct ServerInfo {
  std::string name;   // the host's name for it
  std::string map;    // the map it is on
  std::string mode;   // the kind of game: "ffa", "team", "coop", "duel", a mod's own word
  std::string game;   // the game or mod folder it runs
  std::string state;  // what the match is doing, when it says ("Countdown", "Standby")
  // Bots are among `players`; `bots` says how many, left 0 the roster's are counted. A list, its
  // filters and its sorts go by `people`.
  int players = 0, max_players = 0, bots = 0;
  int spectators = 0, max_spectators = 0;
  int time_left_s = -1;                 // of the match; -1: not said
  std::string country;                  // ISO 3166-1 alpha-2; "": not said
  std::vector<StatusTeam> team_scores;  // as the server says them; none: the roster's sums
  int skill = -1;                       // the bots' or the monsters' skill; -1: not said
  bool locked = false;                  // a password is needed
  std::vector<std::string> mods;        // the mod packages it runs, each "name version"
  std::vector<ServerPlayer> roster;
  ServerKeys keys;                  // every key it sent, in its order
  std::vector<ServerRelay> relays;  // the game's own relays broadcasting this match
};

inline int people(const ServerInfo& s) { return s.players > s.bots ? s.players - s.bots : 0; }

// THE GAME'S PROTOCOL. Each writer returns the bytes written (at most `cap`); each reader returns
// false for a datagram that is not its reply.
struct ServerQuery {
  size_t (*status)(uint8_t* out, size_t cap) = nullptr;
  bool (*read_status)(const uint8_t* data, size_t size, ServerInfo& out) = nullptr;
  size_t (*master)(uint8_t* out, size_t cap) = nullptr;  // null: the game has no masters
  bool (*read_master)(const uint8_t* data, size_t size, std::vector<Address>& out) = nullptr;
  uint32_t protocol = 0;  // the game's id at the engine's masters (`own_masters`, packet.hpp)
  uint32_t listing = 0;   // the game's protocol at the rendezvous's list (0: not listed there)
  // A SECOND QUESTION, for a game whose status answer leaves out words a list needs (null: none).
  // Each server is asked it once its status answer is in, with the same pace, tries and timeout.
  // `read_more` gives the answer's pairs, and must refuse a status answer as `read_status` must
  // refuse this one. The pairs join `ServerInfo::keys` after the status answer's own; a key both
  // carry keeps the status answer's value. The ping stays the status answer's.
  size_t (*more)(uint8_t* out, size_t cap) = nullptr;
  bool (*read_more)(const uint8_t* data, size_t size, ServerKeys& out) = nullptr;
};

struct ServerListConfig {
  std::vector<Address> lan;      // broadcast addresses to query (one per port servers use)
  std::vector<Address> masters;  // the masters to ask for their lists (the game's own query)
  // The engine's masters (net/master.hpp) the game's own servers beat to (`sv_master`), asked for
  // the game nodes of `ServerQuery::protocol`; each one listed is queried like any other server.
  std::vector<Address> own_masters;
  std::vector<Address> servers;  // servers the player named (favourites)
  int64_t lan_wait_us = 600000;  // LAN replies taken this long after the broadcast
  int master_tries = 3;
  int64_t master_timeout_us = 1000000;
  int tries = 3;                // queries a server gets before it is given up
  int64_t timeout_us = 800000;  // a query not answered by then is asked again
  int64_t gap_us = 4000;        // queries sent this far apart, round the whole list
  size_t most = 2048;           // servers kept (a master's list beyond is dropped)
};

// ServerEntry::from.
// kServerFromCache: an address the player's cache remembered (`server_list_read_cache`, a master's
// list kept from an earlier answer), asked like a named one. kServerFromRendezvous: a game the
// rendezvous lists (`server_list_take_listed`).
constexpr uint8_t kServerFromLan = 1, kServerFromMaster = 2, kServerFromNamed = 4,
                  kServerFromCache = 8, kServerFromRendezvous = 16;

// Where a server stands with the second question (`ServerQuery::more`).
struct ServerMore {
  bool due = false;      // to be asked, or asked and not answered yet
  bool awaited = false;  // the refresh is not over until it answers or is given up
  int tries = 0;
  int64_t asked_us = -1;
  ServerKeys keys;      // its last answer; kept over a live update until the next one comes
  size_t own_keys = 0;  // how many of ServerInfo::keys the status answer sent
};

struct ServerEntry {
  Address address;
  uint8_t from = 0;
  bool answered = false;
  uint64_t session = 0;  // its id at the rendezvous (kServerFromRendezvous), 0: not listed there
  // A listed node that takes only token connects (discovery.hpp's kAdvertSealed): the host's id
  // the player's account asks its master `tag` about (both 0: open).
  uint64_t host_id = 0, tag = 0;
  ServerInfo info;
  int ping_ms = -1;  // -1: no reply yet
  int tries = 0;
  int64_t asked_us = -1;  // the last query's send; -1 never
  int64_t heard_us = -1;  // the last answer's arrival; -1 never
  bool again = false;     // answered, and asked again (`server_list_requery`)
  bool kept = false;      // `info` and `ping_ms` are an earlier session's (`server_list_keep`)
  bool silent = false;    // given up: asked `tries` times in vain
  uint8_t want = 0;       // 0 to 3: the higher asked first (a browser's rows on the screen)
  ServerMore more;
};

struct ServerListStats {
  uint64_t queries = 0, replies = 0;
  uint64_t more_queries = 0, more_replies = 0;  // the second question's
  uint64_t master_asks = 0, master_replies = 0, master_addresses = 0;
  uint64_t own_addresses = 0;  // game servers the engine's masters listed
  uint64_t dropped = 0;        // addresses past `most`
  uint64_t foreign = 0;        // anything else on the socket
};

struct ServerList {
  ServerListConfig config;
  ServerQuery query;
  Transport* transport = nullptr;
  int64_t refreshed_us = -1;
  int64_t lan_sent_us = -1;
  struct Master {
    int tries = 0;
    int64_t asked_us = -1;
    bool answered = false;
    std::vector<Address> got;  // the servers its answer listed (a cache keeps them)
  };
  std::vector<Master> masters;  // per config.masters
  MasterQuery own;              // config.own_masters' pages
  size_t own_taken = 0;         // own.found entries already added
  int64_t next_send_us = 0;
  std::vector<ServerEntry> entries;
  ServerListStats stats;
  std::vector<uint8_t> buffer;
};

void server_list_init(ServerList& l, const ServerListConfig& config, const ServerQuery& query,
                      Transport& transport);
// Forget the last refresh's servers and start again: the broadcast, the masters, the named.
void server_list_refresh(ServerList& l, int64_t now_us);
void server_list_update(ServerList& l, int64_t now_us);
// One server more, queried from the next update (an address typed in); its index.
int server_list_add(ServerList& l, const Address& address, uint8_t from, int64_t now_us);
// How a kept server stands (`server_list_keep`): to be asked like any other, heard so lately that
// its answer still holds, or left unasked as one that was silent when last asked.
enum class KeptStand : uint8_t { ask, holds, quiet };
// A server remembered with its last answer, shown while it is asked again: a view hides it as
// silent only once it is given up. One already in is left as it is. Its index, -1 past `most`.
int server_list_keep(ServerList& l, const Address& address, uint8_t from, const ServerInfo& info,
                     int ping_ms, KeptStand stand, int64_t now_us);
// The games `d` found on the rendezvous's list taken in at their public addresses (after each
// directory_update; one already in is not added twice): kServerFromRendezvous, the session's id
// kept, and until it answers, its info and ping what the advert and the directory say (the name,
// the seats and slots, a password; the directory's ping). The count added new.
int server_list_take_listed(ServerList& l, const Directory& d, int64_t now_us);
// Every reply this refresh will get is in: the LAN's window passed, every master answered or
// given up, every server answered or given up.
bool server_list_done(const ServerList& l, int64_t now_us);
// Servers answered so far, and servers known (answered or not).
int server_list_answered(const ServerList& l);

// THE CACHE: a list kept as text between sessions. `server_list_cache_text` writes the answered
// servers one a line (address, ping, players, slots, then name, map, game and mode, tabs
// between); `server_list_read_cache` reads that back as answered entries (no roster, no keys)
// and returns how many it read, a line of another shape left out and counted in `bad`. A list
// of addresses alone (one a line) reads too, as servers not yet answered.
std::string server_list_cache_text(const ServerList& l);
int server_list_read_cache(ServerList& l, std::string_view text, int* bad);
// A master's list as its cache file holds it: one address a line; `parse_address_lines` reads
// it back, a line that is no address left out.
std::string address_lines(const std::vector<Address>& addresses);
std::vector<Address> parse_address_lines(std::string_view text);

struct InfoPattern;  // a compiled pattern (server_list.cpp)

// One word of an INFO FILTER (`parse_info_filter`): a server's info key and a pattern its value
// must match for the word to decide (shown or hidden).
struct InfoRule {
  bool show = true;     // "+key" shows, "-key" hides
  std::string key;      // compared exactly with ServerInfo::keys' names; "*": every server
  std::string pattern;  // a regular expression, case folded, matched anywhere; "": not empty
  std::shared_ptr<const InfoPattern> compiled;  // `pattern` made once (null: not empty)
};

// `text` read as info-filter words: `+key`, `-key`, `+key=pattern` or `-key=pattern`, spaces
// between, double quotes round a word with spaces. A pattern that is empty or starts with `*`
// asks only that the key has a value. A word of another shape, or a pattern that is no regular
// expression, is left out and said in `problems` as a player reads it.
std::vector<InfoRule> parse_info_filter(std::string_view text, std::vector<std::string>* problems);
// Whether `keys` pass `rules`: the first word whose key the server has and whose pattern matches
// decides (+ shows, - hides); a word whose key it lacks is passed over. When none decides, the
// opposite of the last word's sign; with no words, shown.
bool info_filter_passes(const std::vector<InfoRule>& rules,
                        const std::vector<std::pair<std::string, std::string>>& keys);

// Whether there is something of the server to show: its answer, a kept one not given up, or what
// the rendezvous lists of it.
inline bool server_entry_stands(const ServerEntry& e) {
  return e.answered || e.session != 0 || (e.kept && !e.silent);
}

struct ServerFilter {
  // Full: the people (bots and watchers not counted) at the slots. Empty: nobody on, people and
  // watchers both. Only bots: bots, and nobody else.
  bool hide_full = false, hide_empty = false, hide_not_empty = false, hide_only_bots = false;
  bool hide_silent = true;  // servers that have not answered (one the rendezvous lists, or a kept
                            // one not given up, shows)
  int max_ping_ms = 0;      // 0: any; else hidden when strictly above
  std::string name_has;     // a part of the name, the map or the mode (ASCII case folded)
  std::string mode;         // "": every mode
  std::string game;         // "": every game or mod folder
  bool hide_locked = false;
  std::vector<InfoRule> info;  // the info filter's words (`parse_info_filter`); none: every one
  uint8_t from = kServerFromLan | kServerFromMaster | kServerFromNamed | kServerFromCache |
                 kServerFromRendezvous;
};
enum class ServerSort : uint8_t { ping, players, name, map, mode };
const char* server_sort_name(ServerSort s);

// A browser's sort by columns (`server_list_view`'s second form): the first key that tells two
// servers apart decides, the next ones break ties.
enum class ServerColumn : uint8_t {
  name,
  address,
  ping,  // the silent last either way
  game,
  map,
  players,  // the people, bots and watchers not counted
  mode,
  skill,
  key,       // the info key `ServerSortKey::key`'s value, as text
  activity,  // playing and not full first, then full, then empty; by ping, the full by players
};
struct ServerSortKey {
  ServerColumn column = ServerColumn::ping;
  bool descending = false;  // text Z to A, numbers high to low
  std::string key;          // ServerColumn::key's info key
};
const char* server_column_name(ServerColumn c);

// The entries (their indices) the filter passes, in the sort's order: ping lowest first and the
// silent last; players most first; name, map and mode A to Z.
void server_list_view(const ServerList& l, const ServerFilter& filter, ServerSort sort,
                      std::vector<int>& rows);
// The same sorted by `keys` (none: by activity), each low to high unless descending (the silent
// always last), ties by the address.
void server_list_view(const ServerList& l, const ServerFilter& filter,
                      const std::vector<ServerSortKey>& keys, std::vector<int>& rows);
// The server at `index` asked again from the next update (a browser's live update of the one the
// player has selected); its rows stay meanwhile, its ping is kept.
void server_list_requery(ServerList& l, int index);

}  // namespace ge::net
