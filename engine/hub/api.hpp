// THE HUB'S JSON API (docs/hub.md § The JSON API): read-only, CORS open, every answer cacheable
// for its refresh time. The pages will use nothing else, so another community's tools can too.
// Pure: an answer is a function of the poller's index, the game's spec, the path and the time,
// so labs and tests call it without a socket and the HTTP server (http.hpp) only carries it.
//
// THE PATHS:
// - `/v1`: the game, the hub's counts, every path below.
// - `/v1/servers?mode=&min_players=&kind=&has_players=`: game nodes' records, by interest; each
//   names its own relays (`relays`: the game's relays broadcasting its match, and `watch`, the
//   hub's page that carries one, relays.hpp, when the hub starts relays).
// - `/v1/servers/{address}`: one node's record; 404 when unknown.
// - `/v1/servers/{address}/events`: server-sent events (http.hpp), the record as it changes.
// - `/v1/streams`: every live broadcast a record names: node, stream, server, delay, viewers.
// - `/v1/nodes?kind=`: every node the masters list, answered or not (TV nodes, forwarders too).
// - `/v1/masters`: the masters and when their list last came.
//
// THE TEXT: every string is valid UTF-8 (`plain_text`): a server of a classic game sends its own
// charset's bytes, whose high bit picks the same letter in another colour; such a byte that is not
// part of a UTF-8 sequence is written as that letter, the charset's own brackets and digits (its
// first 32 glyphs) as theirs, and one with no letter is left out. The pages write every name
// through the same function (`html_escape`).
//
// ge:summary The hub's JSON API: servers by interest, one server, streams, nodes, masters
// ge:keywords hub api json v1 servers streams nodes masters filter mode interest cors cache 404
// ge:keywords plain_text utf-8 high-bit relays-json
// ge:skill net
// ge:test tests/hub_api_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "hub/poller.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

struct Answer {
  int code = 200;
  std::string type = "application/json";
  std::string body;
  int max_age_s = 0;         // Cache-Control's max-age
  std::string etag;          // ETag: the browser keeps it and asks each time if it is still so
  size_t whole = 0;          // X-Ge-Size: the body's bytes before any gzip (0: not said)
  std::string encoding;      // Content-Encoding ("gzip": the body is packed; "" plain)
  bool events = false;       // the path asks for an event stream (http.hpp keeps it open)
  net::Address node;         // ... of this node
  std::string cookie;        // Set-Cookie's value ("" none; games.hpp's switch)
  bool vary_cookie = false;  // the page depends on the reader's cookie
  std::string lock;          // the body is this file of the game's (lock.hpp's id; "" none)
  std::vector<std::string> locks;  // the body is a pak of these files, in order, each locked alone
  std::string ticket;              // X-Ge-Ticket: a drawing page's, for its files' keys (lock.hpp)
  bool own_page = false;           // for the hub's own pages alone: no CORS
  bool ranges = false;             // Accept-Ranges: a part of `file` may be asked for
  std::string game;  // the match's own, on the page of one match (the switch marks it)
  // A large file sent from the disk as the reader takes it (movies.hpp), in place of `body`: its
  // path ("" none), the part of it, and for a part its Content-Range.
  std::string file;
  int64_t file_at = 0, file_size = 0;
  std::string content_range;
};

// The answer to GET `target` (a path with its query). `now_us` dates the ages in it.
// `relay_watch`: the hub starts its own relays (relays.hpp), so each record's relays name their
// Watch page.
Answer api_answer(const Poller& p, const HubSpec& spec, std::string_view target, int64_t now_us,
                  bool relay_watch = false);

// One node's record as the API writes it (the events stream sends the same).
std::string node_json(const HubSpec& spec, const HubNode& n, int64_t now_us,
                      bool relay_watch = false);

// `s` as valid UTF-8: its UTF-8 sequences kept, any other byte with the high bit set written as
// the printable ASCII letter of its low seven bits, or left out when that is not printable.
std::string plain_text(std::string_view s);

// A query parameter's value ("" when absent), percent-decoding it.
std::string query_param(std::string_view target, std::string_view key);
// The path of a target without its query, percent-decoded.
std::string target_path(std::string_view target);

}  // namespace ge::hub
