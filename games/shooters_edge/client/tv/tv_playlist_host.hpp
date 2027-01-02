// A PLAYLIST ON THE AIR (docs/tv.md § A playlist on the air): `setv --playlist=<list>`. The node
// broadcasts a list of recordings one after another on a clock every viewer shares
// (engine/tv/playlist.hpp), so whoever opens the page sees the recording on the air at the moment
// everyone else does. Any recording the game plays goes in the list: each file is opened as the
// demo player opens it (demo.hpp: the format read off the bytes, packed files unpacked, a series
// entry by entry) and read to its end once for its length, its game and its map.
//
// THE NODE (engine/tv/net_link.hpp's `TvHost`) takes game windows over UDP and browsers over a
// WebSocket (`web_port`), holds every listed file in its library for a viewer to fetch by hash,
// and is listed on the masters as a TV node whose record says `playlist`, which a hub shows as a
// channel. The round is laid on the wall clock, so a node started again stands where it would
// have stood.
//
//   playlist_tv_open(p, bind, "friday.txt", cfg, unix_ms, error)
//   every frame: playlist_tv_update(p, now_us)        playlist_tv_close(p, now_us)
//
// ge:summary setv --playlist: a list of recordings of any format broadcast on one shared clock
// ge:keywords setv playlist tv-node broadcast clock demo-mode channel recordings library measure
// ge:keywords playlist_tv_open playlist_tv_update playlist_tv_load websocket master
// ge:keywords playlist_tv_refresh source-refresh
// ge:skill net replay
// ge:test tests/shooters_edge_tv_program_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "net/address.hpp"
#include "net/transport.hpp"
#include "shooters_edge/client/tv/tv_demo_source.hpp"
#include "tv/net_link.hpp"
#include "tv/playlist.hpp"
#include "tv/websocket.hpp"

namespace shooters_edge::client {

struct PlaylistTvConfig {
  std::string name = "Shooter's Edge TV";  // the node's name on the hub and in its viewers' chat
  int max_viewers = 32;                    // game windows over UDP (browsers are counted apart)
  uint16_t web_port = 0;                   // the WebSocket viewers' TCP port (0: none)
  std::vector<ge::net::Address> masters;   // listed there as a TV node (none: unlisted)
  uint64_t seed = 1;
  std::string shelf;  // a folder of playlist files viewers browse ("": none)
  // Demo sources (tv_demo_source.hpp: an Internet Archive item, a GitHub repository) whose
  // recordings viewers browse as playlists, each fetched when first picked and kept in `cache`.
  std::vector<std::string> sources;
  std::string cache;
  // Each source listed again this often while the node runs (0: only at start): what is new joins
  // its playlists (tv_demo_source.hpp: source_hold_add), nothing is taken away.
  double source_refresh_s = 0;
};

// A source being listed again (PlaylistTvConfig::source_refresh_s).
struct SourceWatch {
  DemoSource source;
  SourceListing listing;
  bool listing_now = false;
  double next_s = 0;  // when the next listing starts (the node's clock, seconds)
};

struct PlaylistTv {
  PlaylistTvConfig config;
  ge::net::Transport down;  // the TV node's: game windows, status asks, the masters
  ge::tv::TvHost host;
  ge::tv::TvWeb web;
  bool has_web = false;
  int on_air = -1;                    // the entry last said to be on the air
  SourceHold sources;                 // the demo sources' recordings, fetched on demand
  std::vector<SourceWatch> watching;  // the sources listed at start, listed again on a period
  std::vector<std::string> log;       // what happened, in the operator's words, oldest first
};

// One recording measured: opened as the demo player opens it and read to its end. False with the
// reason and the next step when it does not open or read.
bool playlist_measure(std::vector<uint8_t> bytes, ge::tv::PlaylistEntry& out, std::string& error);
// The list at `path` read (a file's path is beside the list unless absolute), each recording
// measured, into `node`'s playlist and library. A recording that does not open is left out and
// said in `log`. False with the reason when the list does not read or no recording is left.
bool playlist_tv_load(const std::string& path, ge::tv::Node& node, std::vector<std::string>& log,
                      std::string& error);
// Every playlist file (`*.txt`) of `folder`, by name, into `node`'s shelf of playlists to browse
// and its library: each one's `title:` and `description:` lines, then its recordings as in a
// list. A file that does not read is left out and said in `log`. False when none is left.
bool playlist_tv_shelf(const std::string& folder, ge::tv::Node& node, std::vector<std::string>& log,
                       std::string& error);
// Each demo source listed (this waits on the web: an item's metadata, an archive's directory) and
// its playlists put on `node`'s shelf, its recordings in `hold`. A source that does not list is
// said in `log` and left out. False when none of them lists. Each that lists is added to
// `watching` (given when sources are listed again), and there one with no recording yet counts too.
bool playlist_tv_sources(const std::vector<std::string>& sources, SourceHold& hold,
                         ge::tv::Node& node, std::vector<std::string>& log, std::string& error,
                         std::vector<SourceWatch>* watching = nullptr);
// The node bound at `bind` (and the WebSocket's port on the same host), the list loaded (`list`
// may be "" when `config.shelf` or `config.sources` name playlists to browse: then nothing is on
// the air), the round
// laid on `unix_ms` (the wall clock's ms since 1970, at the node clock's 0). False with the reason
// when a socket does not open or the list does not load.
bool playlist_tv_open(PlaylistTv& p, const ge::net::Address& bind, const std::string& list,
                      const PlaylistTvConfig& config, int64_t unix_ms, std::string& error);
// The same on `p.down` the caller opened and `p.host.tv` the caller loaded.
void playlist_tv_start(PlaylistTv& p, const PlaylistTvConfig& config, int64_t unix_ms);
// One frame: the node's viewers and the masters; a new entry on the air said in the log.
void playlist_tv_update(PlaylistTv& p, int64_t now_us);
// The sources listed again once `config.source_refresh_s` has passed since the last time
// (`now_s` the node's clock, seconds), a step at a time: called by playlist_tv_update.
void playlist_tv_refresh(PlaylistTv& p, double now_s);
// The node's line for the operator's status: what is on the air, its viewers, the bytes sent.
std::string playlist_tv_status(const PlaylistTv& p);
// The masters told it is gone, the sockets closed.
void playlist_tv_close(PlaylistTv& p, int64_t now_us);

}  // namespace shooters_edge::client
