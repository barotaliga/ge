// THE HUB'S POLLER: what a community's hub knows of a game's live nodes (docs/hub.md § How the
// hub learns the state). It reads every configured master's list (net/master.hpp) on a period and
// asks each listed node for its status record (net/status.hpp), cookie round first, so the index
// holds one HubNode a node: where it is, its kind, the last record it answered and how often the
// record changed. A node the masters stop listing stays until its status has also gone quiet,
// so a master's restart does not empty the hub. One socket for everything; the caller passes the
// time, so the same poller runs on the simulated network in labs and on a UDP socket in the hub's
// process.
//
// SERVERS BY HAND (`servers`, config.hpp's `hub_servers`): asked as if a master listed them, from
// the first update on and never dropped, so a server no master knows (a match hosted on this
// machine) shows the moment it answers. THE GAMES SHOWN (`shown`): a record it refuses is kept
// unread (`have` false, `hidden` true): the pages pass it by, and it is asked again in its turn.
// A forward is never asked about: it carries every game and names none.
//
// The periods follow the design: the list every `list_us`, each node's status every `status_us`,
// or every `busy_us` while a human plays there or a broadcast carries it (the pages want
// those fresh). A node whose last answer is older than `drop_us` and that no master lists is
// dropped.
//
// ge:summary The hub's poller: the masters' lists and every node's status record, as an index
// ge:keywords hub poller index master list status record cookie busy refresh drop node
// ge:keywords server-list live
// ge:skill net
// ge:test tests/hub_poller_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "net/address.hpp"
#include "net/master.hpp"
#include "net/status.hpp"
#include "net/transport.hpp"

namespace ge::hub {

struct PollerConfig {
  std::vector<net::Address> masters;
  uint32_t protocol = 0;  // the game's (net/packet.hpp's protocol_id)
  uint8_t kinds = net::kAllKinds;
  int64_t list_us = 60000000;    // every master's list this often
  int64_t status_us = 30000000;  // each node's status this often
  int64_t busy_us = 4000000;     // ... and this often while played or carried (`node_carried`)
  int64_t retry_us = 1000000;    // an ask not answered is sent again this often
  int tries = 3;                 // ... this many times, then it waits for its next turn
  int64_t drop_us = 90000000;    // unlisted and silent this long: dropped
  int max_nodes = 4096;
  uint64_t seed = 0;
  std::vector<net::Address> servers;              // asked by hand (above)
  std::function<bool(const net::Status&)> shown;  // unset: every record; never a forward's
};

struct HubNode {
  net::Address address;
  net::NodeKind kind = net::NodeKind::game;
  uint32_t version = 0;
  bool listed = false;    // on the last whole list
  bool have = false;      // a record has come
  net::Status status;     // the last record
  int64_t first_us = 0;   // when the hub first heard of it
  int64_t heard_us = -1;  // the last record's arrival (-1: none yet)
  int64_t due_us = 0;     // the next ask
  int64_t asked_us = -1;  // the last ask (-1: none outstanding)
  int tries = 0;          // asks sent for the outstanding one
  uint64_t nonce = 0, cookie = 0;
  uint64_t record_hash = 0;   // the last record's bytes, hashed: a change bumps `changes`
  uint64_t changes = 0;       // records that differed from the one before
  int64_t phase_us = -1;      // when the record's phase last changed
  bool browsed = false;       // read by the game's own protocol (browse.hpp), never asked here
  std::string browsed_for;    // ... the game whose browse it was ("": the hub has one)
  bool pinned = false;        // named by hand (`PollerConfig::servers`): never dropped
  bool silent = false;        // asked as often as it is at a turn, and never yet heard
  bool silence_told = false;  // ... and the log has said so (`poller_silent`)
  bool started = false;  // the hub's own (`poller_pin`): shown whatever games the hub is set to
  // A browsed server named by hand is asked for the engine's record too: one of ours says there
  // what its game's own status answer has no word for (the sides). `browse_update` lays it over.
  bool both = false;
  net::Status own;       // ... the last such record
  int64_t own_us = -1;   // ... and when it came (-1: none, as from a server that is not ours)
  bool own_new = false;  // ... not laid over yet
  bool hidden = false;   // its record is of a game the hub does not show (`shown`)
  // The game's own relays broadcasting its match (browse.hpp: read by the game's status query);
  // a hub with relays on (relays.hpp) starts its own TV node on one when a visitor asks.
  std::vector<net::ServerRelay> relays;
};

struct PollerStats {
  uint64_t lists = 0, list_entries = 0;
  uint64_t asks = 0, cookies = 0, records = 0, changes = 0;
  uint64_t added = 0, dropped = 0;
  uint64_t stray = 0;  // datagrams that were nobody's answer
};

struct Poller {
  PollerConfig config;
  net::MasterQuery query;
  bool querying = false;
  int64_t started_us = 0;
  int64_t next_list_us = 0;
  int64_t listed_us = -1;  // the last whole list's arrival
  std::vector<HubNode> nodes;
  PollerStats stats;
  uint64_t serial = 0;  // bumps on every change the pages show: a node added, dropped or changed
  uint64_t rng = 0;
};

void poller_init(Poller& p, const PollerConfig& config, int64_t now_us);
// True while a hub just started may yet find a forwarder: until its second whole list (one started
// beside the hub is often too late for the first) and until every forwarder listed has answered or
// run out of tries. Never longer than `kPollerLookUs` after the start.
inline constexpr int64_t kPollerLookUs = 120000000;
bool poller_looking(const Poller& p, int64_t now_us);
// The asks due now: the list when its period is up, each node's status when its turn is.
void poller_update(Poller& p, net::Transport& t, int64_t now_us);
// One datagram that came to the poller's socket; false when it was nobody's answer.
bool poller_read(Poller& p, net::Transport& t, const uint8_t* data, size_t size,
                 const net::Address& from, int64_t now_us);
// Everything waiting on the socket read, then the asks due: one call a frame.
void poller_pump(Poller& p, net::Transport& t, int64_t now_us);

bool loopback(const net::Address& a);  // this machine itself
// The address masters and servers are asked from, for a hub whose pages are served on `served`. A
// socket on loopback gets no answer from another machine, so a hub kept to this machine asks from
// every address, on the same port; any other address is asked from as it is. Such a socket gives
// nothing away: what it reads is only ever taken as the answer to a question it put.
net::Address asking_from(const net::Address& served);
// A line for each server named by hand that has never answered, once: what an operator reads to
// see why it is on no page. One on this machine is left out: the hub looks for those on every
// usual port.
std::vector<std::string> poller_silent(Poller& p);

// The status key a TV node names the game server it broadcasts under (tv/net_link.hpp writes it).
inline constexpr std::string_view kSourceKey = "source";
// Said (`all`) by a broadcast of every player's view rather than one spectator's (the same file).
inline constexpr std::string_view kViewsKey = "views";
// A stream the hub added to a game server's record because a TV node's record names that server
// as its source (`kSourceKey`): the server says nothing of the broadcast itself (a classic
// server, or ours with a TV node watching it). Never on the wire; put back after every update.
inline constexpr uint8_t kStreamNamedByNode = 0x80;
// Every TV node's broadcast laid on the record of the server it names (`kStreamNamedByNode`), the
// best to watch first (a card opens the first: one a browser can watch, then one of every view),
// those of the last call taken off first; `poller_update` calls it. A source on loopback or
// "any" is the TV node's own host.
void poller_attach_broadcasts(Poller& p);
// A broadcast carries this game's match, or this is the TV node that carries one: someone may be
// on its Watch page, so its record is asked for at the busy pace.
bool node_carried(const HubNode& n);
// A node asked for its record by hand from now on, as `PollerConfig::servers` are (a TV node the
// hub started itself, relays.hpp); false when the hub holds as many nodes as it may. Pinned
// already: nothing changes. `poller_unpin` drops it again.
bool poller_pin(Poller& p, const net::Address& address, int64_t now_us);
void poller_unpin(Poller& p, const net::Address& address);

// Whether the hub shows a record (`PollerConfig::shown`).
bool record_shown(const Poller& p, const net::Status& s);
// The node at `address`, or null.
const HubNode* poller_find(const Poller& p, const net::Address& address);
// Nodes of these kinds that have answered.
int poller_count(const Poller& p, uint8_t kinds);
// The forwarder a browser page joins the game server at `server` through: one that answered,
// takes pages (its record names a WebTransport port and a certificate, or a WebSocket port) and
// reaches `server`; the one with the fewest clients, or null when none does (docs/hub.md §
// Playing in a browser).
const HubNode* poller_page_forward(const Poller& p, const net::Address& server);
// Humans on a node's record: players who are neither bots, spectators nor viewers.
// A record's bytes hashed (FNV-1a over status_write): equal records hash equal.
uint64_t record_hash(const net::Status& s);
int humans(const net::Status& s);

}  // namespace ge::hub
