// THE RELAYS' RECORDINGS (docs/hub.md § Watching in a browser, ANOTHER RELAY'S RECORDINGS): a
// game's own TV relays record the matches they carry and list those files over plain HTTP on their
// stream port. The hub reads each relay's list every `every_us`, shows the recordings on the Demos
// page beside its own archive, and fetches one only when a visitor asks to watch it: the bytes go
// through the game's `HubSpec::demo_pack` into the archive (tagged `relay`) and the reader is sent
// on to that demo's page.
//
// THE RELAYS (`hub_demo_relays`): `host:port` words, and the word `browsed` for every relay a
// browsed server's status names (browse.hpp keeps them on each node). At most `most_relays`.
//
// A LIST: GET `http://<relay>/demo_filenames`, and on a failure or a status other than 200
// `/demo_filenames.txt` at once; both failing keeps the reason for the page and waits a period.
// One name a line (CR/LF trimmed), newest first; a line `<hash> <name>` gives its last word. A
// name is kept when it is plain (no '/', '\', control byte or leading '.', at most 200 bytes) and
// ends in one of the game's `demo_endings` (any case; a ".gz" after one too). Each read replaces
// that relay's rows; the game's `relay_demo` reads each name's mode, map, sides and time.
//
// A RECORDING (`/relay-demo?at=<relay>&name=<file>`): only a name the hub lists at that relay. One
// fetch per relay and name (a second ask joins it): GET `http://<relay>/demos/<name>`, redirects
// followed, `most_bytes` at most, failed after `stall_s` with no byte. A failed one is started
// again by an ask more than `retry_us` after it ended.
//
//   relay_demos_init(r, config, now)             the relays named
//   every turn: relay_demos_learn(r, poller)     browsed servers' relays added (with `browsed`)
//               relay_demos_update(r, spec, archive, now, unix_s)   lists and fetches stepped
//   relay_demos_html(r, spec, query)             the Demos page's section
//   relay_demos_api(r, target, answer)           the same rows in /v1/demos
//   relay_demo_answer(r, spec, target, now, out) the `/relay-demo` page
//
// The HTTP is net/http_fetch, stepped each turn: the hub's loop never waits on a relay.
//
// ge:summary The relays' recordings: their HTTP lists on the Demos page, one fetched when watched
// ge:keywords hub relay-demos demo_filenames relay recordings list fetch watch demos-page
// ge:keywords hub_demo_relays hub_demo_relays_every relay-demo relay_demo browsed-relays
// ge:keywords relay_demos_api v1-demos relay-rows
// ge:skill net
// ge:test tests/hub_relay_demos_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "hub/api.hpp"
#include "hub/archive.hpp"
#include "hub/poller.hpp"
#include "net/http_fetch.hpp"

namespace ge::hub {

struct HubSpec;  // spec.hpp

inline constexpr std::string_view kRelayTag = "relay";  // a recording fetched from a relay

// One recording a relay lists, and what the game read from its name.
struct RelayDemoRow {
  std::string relay;  // host:port
  std::string name;   // the file's name at the relay
  int place = 0;      // in the relay's list (0 newest)
  std::string game;   // which of the hub's games it is of ("": listed under every one)
  std::string mode, map;
  std::vector<std::string> sides;  // the teams or the players
  int64_t time_s = 0;              // when it was recorded (Unix seconds; 0 unknown)
};

struct RelayDemosConfig {
  std::vector<std::string> relays;  // host:port words
  bool browsed = false;             // ... and every relay a browsed server names
  int64_t every_us = 300'000'000;
  size_t most_relays = 32, most_names = 200;
  size_t most_bytes = size_t{64} << 20;  // a recording
  size_t most_list = size_t{4} << 20;    // a list
  double stall_s = 15;
  int64_t retry_us = 10'000'000;  // a failed recording asked again after this: started again
};

struct DemoRelay {
  std::string at;  // host:port
  bool browsed = false;
  std::vector<RelayDemoRow> rows;
  net::HttpFetch fetch;
  int asking = 0;  // 0 idle, 1 the list, 2 its `.txt`
  int64_t next_us = 0;
  bool read = false;  // a list has been read
  std::string error;  // why the last read failed ("" it did not)
};

enum class RelayFetchState : uint8_t { going, done, failed };

struct RelayDemoFetch {
  std::string relay, name;
  net::HttpFetch fetch;
  RelayFetchState state = RelayFetchState::going;
  std::string error;  // failed: why
  std::string sha;    // done: the archive's demo
  int64_t ended_us = 0;
};

struct RelayDemos {
  RelayDemosConfig config;
  std::vector<DemoRelay> relays;
  std::vector<RelayDemoRow> rows;  // every relay's, newest first (the game's time, then place)
  std::vector<RelayDemoFetch> fetches;
  std::vector<std::string> endings;  // the game's `demo_endings`
  bool on = false;
};

// `hub_demo_relays`' words (spaces or commas between): host:port relays and `browsed`. False with
// the word and the next action.
bool relay_demo_words(std::string_view words, RelayDemosConfig& out, std::string& error);
// Whether `name` is a plain file name ending in one of `endings` (a ".gz" after one too).
bool relay_demo_name_ok(std::string_view name, const std::vector<std::string>& endings);
// A list's body as the names kept from it, in its order, at most `most`.
std::vector<std::string> relay_demo_list(std::string_view body,
                                         const std::vector<std::string>& endings, size_t most);

void relay_demos_init(RelayDemos& r, const RelayDemosConfig& config,
                      const std::vector<std::string>& endings, int64_t now_us);
// The relays the browsed servers name, added when `browsed` is set (up to `most_relays`).
void relay_demos_learn(RelayDemos& r, const Poller& p);
// A list's body taken as relay `index`'s rows (the read's end; tests call it).
void relay_demos_take(RelayDemos& r, size_t index, std::string_view body, const HubSpec& spec);
// Lists read when due and fetches stepped; a finished recording packed into `archive`.
void relay_demos_update(RelayDemos& r, const HubSpec& spec, Archive* archive, int64_t now_us,
                        int64_t unix_s);
// The rows matching the Demos page's search, of its game: mode exact, map part of the map or the
// name, player part of a side or the name (any case); at most `most`.
std::vector<const RelayDemoRow*> relay_demos_find(const RelayDemos& r, const DemoQuery& q,
                                                  size_t most = 50);
// The Demos page's section: the counts, the matching rows, the relays whose last list failed.
std::string relay_demos_html(const RelayDemos& r, const HubSpec& spec, const DemoQuery& q);
// `/v1/demos`' answer (`demos`, the archive's search) given the relays' recordings too, on its
// first page: `relay_demos` (each row's relay, name, mode, map, sides, time, `watch` the hub's
// page that fetches it and `file` the relay's own address of it), `relay_total` (every row the
// relays list) and `relays_read` (relays whose list has come). Nothing for another answer.
void relay_demos_api(const RelayDemos& r, std::string_view target, Answer& demos);
// `/relay-demo?at=&name=`: the recording asked for (a fetch started or joined) and its page:
// waiting, on to its demo page, or why it failed. False for any other path.
bool relay_demo_answer(RelayDemos& r, const HubSpec& spec, std::string_view target, int64_t now_us,
                       Answer& out);

}  // namespace ge::hub
