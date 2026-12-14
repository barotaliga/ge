// STATIONS (docs/tv.md § A station on the air). A station is a TV node with no match behind it:
// recordings play on a loop laid on the wall clock, picked from text files of file names, and
// viewers may browse more of them on its shelf, some fetched from the web the first time anyone
// picks them (web_store.hpp). The engine does all of it; a game says how its recordings read
// (`Gauge`), the name of its protocol for the masters, and what to call the station by default.
//
// Calls, in a run's order: `open` (or `start` over sockets and a node the caller set up),
// `frame` every frame, `status` when the operator asks, `close`.
//
// ge:summary A node that broadcasts a list of recordings, with playlists to browse and web sources
// ge:keywords tv station broadcast playlist shelf list-file measure length relist sources
// ge:keywords station-open station-start station-frame station-status station-close
// ge:skill net
// ge:test tests/tv_station_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "net/address.hpp"
#include "net/transport.hpp"
#include "tv/gauge.hpp"
#include "tv/net_link.hpp"
#include "tv/playlist.hpp"
#include "tv/station_config.hpp"
#include "tv/web_index.hpp"
#include "tv/web_store.hpp"
#include "tv/websocket.hpp"

namespace ge::tv {

struct Station {
  // The sockets bound, the config's fill read, then started at wall-clock `unix_ms`.
  bool open(const StationConfig& settings, const net::Address& bind, int64_t unix_ms,
            std::string& why);
  // For a caller that opened `transport` and filled the node itself: the host made over it, the
  // node's contents kept, the round laid on the wall clock, the masters told.
  void start(const StationConfig& settings, int64_t unix_ms);
  // The host, the sources due a reading, the downloads, then a line when the air changes.
  void frame(int64_t now_us);
  // Counts, what plays now, the viewers and the bytes out, as the operator's one line.
  [[nodiscard]] std::string status() const;
  void close(int64_t now_us);

  TvHost host;  // the node itself is `host.tv`
  StationConfig config;
  std::vector<std::string> log;  // for the operator, oldest first
  int last_on_air = -1;          // the entry the log last named
  // Set by the game before anything opens.
  Gauge gauge;
  std::string protocol;
  // Sockets: game windows over `transport`, browsers over `web` when its listener is open.
  net::Transport transport;
  TvWeb web;
  // Recordings from the web.
  std::vector<WatchedSource> watched;
  IndexOptions index_options;
  WebStore store;

  // `into` filled from a list file (its head lines too when `head`): a recording the node knows by
  // hash keeps its numbers, a new one is gauged, and the files join the library. False with `why`
  // when not one of them plays.
  bool read_list(const std::string& path, bool head, NamedPlaylist& into, std::string& why);
  // The shelf rebuilt from the `.txt` files in `dir`; the reason when it comes out empty.
  std::optional<std::string> read_shelf(const std::string& dir);
  // Each named web source read to its end and shelved, and kept for later readings when `watch`;
  // the reason when not one of them gave recordings, or a big list could not be saved.
  std::optional<std::string> list_sources(const std::vector<std::string>& names, bool watch);
};

}  // namespace ge::tv
