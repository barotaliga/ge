// A SERVER THAT REFINES ITS BOTS' NETS (docs/goals/M82.md § M82o): with `sv_botnets 1` every
// match the server records (`sv_autorecord`) is read, when it ends, into rows for the where head
// (kits/shooterbots/where.hpp: which kind of key area a player holds 10 s on), and the head is
// trained on a little further from the last one, the way the server's hot files grow (M80). The
// net is the server's own, `nets/where.genet` in the game's folder beside `hotspots/`, and sebot
// run beside the server plays with it (bot/cli). The shipped head is where it starts.
//
// - THE ROWS (`where_rows_of`): every player of a recording of every player (a multiview one)
//   each second: his view of the map's key areas by kind (their distances, the teammates holding
//   one, whether he stands in one; the kind he holds, his team's plan) and the label, the kind he
//   holds 10 s on, read as the se-roles lab reads them (kits/shooterbots/roles.hpp). The areas
//   come off the map's own items, so the map's file must be in the server's game folders.
// - THE STORE (`nets/where.rows`): the rows of the last `kNetKeepRecordings` recordings, each
//   under its recording's name (a recording handed over twice is read once).
// - THE REFINEMENT (`refine_where`): the newest recording is HELD BACK and the rest trained on, a
//   few epochs warm from the net in use (net_train.hpp: the same bits everywhere); the new net is
//   kept only when it does better than the old on the held-back rows (lower cross-entropy). The
//   next match's turn trains on this one. A first recording only starts the store.
// - THE SERVER'S HOOK (`net_recorded`): what a game's `ServerGame::recorded` calls with the
//   finished recording; the reading and the training run on a worker thread, off the frame.
//
// ge:summary sv_botnets: a server's finished recordings refine its bots' where head, held back
// ge:keywords sv_botnets net-refine refine_where where-rows server-learns where-head genet
// ge:keywords match-end recording autorecord train-bots nets-folder held-back m82o
// ge:skill shooterbots
// ge:test tests/shooters_edge_net_refine_test.cpp
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "server/server.hpp"
#include "shooterbots/net_train.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace shooters_edge::client {

inline constexpr char kNetsFolder[] = "nets";  // in the game's folder, beside hotspots/
inline constexpr int kNetKeepRecordings = 24;  // recordings whose rows the store keeps

inline constexpr ge::server::GameRule kNetRules[] = {
    {"sv_botnets",
     "Whether each match the server records goes on training its bots' where head when it ends: "
     "which key areas players hold and when, learnt from the matches played here.",
     nullptr,
     "0: off (the default); 1: each finished recording into nets/where.genet in the game's "
     "folder, kept only when it does better on the newest match (needs sv_autorecord)",
     false, "sv_autorecord sv_hotspots"},
};

// Whether `rule` is one of `kNetRules`' (the server reads it, the game's rules never see it).
bool is_net_rule(std::string_view rule);

// The where head's rows off the recording `bytes` (its first level), the map's items found
// through `files`; `map` its map. False with `error` when it is no recording, holds no level or
// the map's file is not there.
bool where_rows_of(std::vector<uint8_t> bytes, const ge::classic::content::SearchPath& files,
                   ge::shooterbots::NetRows& out, std::string& map, std::string& error);

// One recording's rows in the store.
struct NetRowsBlock {
  std::string name;
  ge::shooterbots::NetRows rows;
};
// The store's bytes for `blocks` and back. False with `error` when the bytes are no store.
std::vector<uint8_t> write_net_rows(const std::vector<NetRowsBlock>& blocks);
bool read_net_rows(std::span<const uint8_t> bytes, std::vector<NetRowsBlock>& out,
                   std::string& error);

struct NetRefine {
  std::string map;
  int rows = 0;                             // the recording's rows
  int recordings = 0;                       // in the store
  int trained_rows = 0;                     // trained on
  int held_rows = 0;                        // held back (the newest recording)
  ge::shooterbots::NetScore before, after;  // on the held-back rows
  bool kept = false;                        // the new net was written
  bool read_before = false;                 // the store already had this recording
  std::string file;                         // the net's file
};

// The rows of `blocks` other than the newest (the last) trained on from `net` by `options`, and
// both nets scored on the newest's; `net` becomes the new one only when it does better there.
// False when there is nothing to hold back or nothing to train on (`net` unchanged).
bool refine_net(ge::shooterbots::Net& net, const std::vector<NetRowsBlock>& blocks,
                const ge::shooterbots::NetTrainOptions& options, NetRefine& out);

// A recording's rows added to `dir`'s store and the where head there (else the shipped one)
// refined on it (refine_net). False with `error` when the recording does not read or a file
// there cannot be read or written.
bool refine_where(std::vector<uint8_t> bytes, const std::string& name,
                  const ge::classic::content::SearchPath& files, const std::filesystem::path& dir,
                  NetRefine& out, std::string& error);

// `ServerGame::recorded` for a game whose folder under the server's root is `folder`: with
// `sv_botnets` on, `path`'s bytes are taken at once and refined in by a worker thread (one at a
// time; it prints what it did on the server's console). The answer is a line only when the
// recording cannot be read.
std::string net_recorded(const ge::server::ServerConfig& config, std::string_view folder,
                         const std::string& path);
// Blocks until the worker has nothing left, and gives the lines it said since the last call.
std::vector<std::string> net_wait();

}  // namespace shooters_edge::client
