// A SERVER'S RECORDINGS SENT TO A DEMO MASTER (docs/servers.md § Sent to a demo master): with
// `sv_demo_master` set to a hub's web address, every recording the dedicated server finishes
// (`sv_autorecord`'s matches, `serverrecord`'s) is sent there, so a community's servers fill one
// archive (hub/upload.hpp). Off when the setting is empty (the default).
//
// THE OUTBOX. A finished recording is copied at once into `demo-outbox/` in the game's folder,
// named by its SHA-256, so it is sent even when the recordings folder later moves it into a
// series or clears it, and a restart sends what was left. One file goes at a time, oldest first;
// the outbox keeps at most kOutboxBytes, the oldest dropped past that.
//
// THE KEY. Each upload is signed with the server's own key, `server.key` in the game's folder
// (made at the first start; the same key its match reports are signed with). Its public key is
// printed when the sender starts: the hub's operator puts that line in their list. Nothing secret
// is sent: the key never leaves the file.
//
// THE ANSWERS: kept or already kept: the file leaves the outbox. Too large or not a whole demo
// (413, 422): moved to `demo-outbox/refused/` with the hub's reason, never sent again. Anything
// else (the hub away, busy, over this server's caps, the key not yet on its list, the clock off):
// tried again, after the hub's `Retry-After` when it gives one, else after 30 s doubling to an
// hour.
//
//   DemoMaster m;  demo_master_set(m, config.demo_master, game_dir, lines)   // at start, on change
//   on a recording's close: demo_master_add(m, path, lines)
//   after every frame: demo_master_take(m, game.recording_done, state, lines)   // the game's own
//   every frame: demo_master_update(m, wall_s, unix_s, lines)
//
// ge:summary A server's recordings sent to a demo master: the outbox, the signed upload, retries
// ge:keywords demo-master sv_demo_master upload outbox demo-outbox server-key retry backoff
// ge:keywords demo_master_set demo_master_add demo_master_update upload-url
// ge:keywords demo_master_take recording_done
// ge:skill net replay
// ge:test tests/server_demo_master_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "net/crypto.hpp"
#include "net/http_fetch.hpp"

namespace ge::server {

constexpr int64_t kOutboxBytes = int64_t{2} << 30;
constexpr double kRetryFirstS = 30, kRetryMostS = 3600;

struct DemoMaster {
  std::string setting;  // sv_demo_master as last set ("" off)
  std::string url;      // ... read as the upload's URL
  std::filesystem::path outbox;
  net::SignKeys keys;
  bool on = false;
  bool asked = false;              // a setting was taken, usable or not
  std::filesystem::path game_dir;  // the one it was taken with
  net::HttpFetch fetch;
  bool sending = false;
  std::filesystem::path file;  // the one being sent
  double next_try_s = 0;
  double backoff_s = 0;
  uint64_t sent = 0, refused = 0;
};

// The upload URL a setting names: a bare `host[:port]` is `http://host[:port]`, and a URL with no
// path gets `/v1/upload`. "" when the setting is empty or not an address.
std::string demo_master_url(std::string_view setting);

// `setting` taken (asked every frame; it does nothing until sv_demo_master changes): on with the
// server's key read or made in `game_dir`, off when empty. What it did, or why it cannot, appended
// to `lines`.
void demo_master_set(DemoMaster& m, const std::string& setting,
                     const std::filesystem::path& game_dir, std::vector<std::string>& lines);

// A finished recording put in the outbox (nothing when off). False with why in `lines` when it
// cannot be read or copied.
bool demo_master_add(DemoMaster& m, const std::filesystem::path& recording,
                     std::vector<std::string>& lines);

// The sending moved on: the next file started when its time has come, the answer read.
void demo_master_update(DemoMaster& m, double now_s, int64_t unix_s,
                        std::vector<std::string>& lines);

// The files waiting in the outbox, oldest first.
std::vector<std::filesystem::path> demo_master_waiting(const DemoMaster& m);
// The recordings a game closed itself (ServerGame::recording_done), polled until it has no more
// or `most` came, each added as by demo_master_add; how many came. With no hub set they are
// taken and left alone, so a game's queue never grows.
int demo_master_take(DemoMaster& m, bool (*done)(void* game, std::string& path), void* game,
                     std::vector<std::string>& lines, int most = 64);

}  // namespace ge::server
