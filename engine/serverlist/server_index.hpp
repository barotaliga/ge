// THE SERVERS A GAME KNOWS, kept between launches: what each last said, when, how far away it was,
// whether it is a favourite and when it was last joined. A browser shows them the moment it opens
// and asks the network only what has aged, so its list is never empty and never a burden.
//
// ASKING GENTLY is this file's rule and every browser's: a MASTER (or a web list) again only when
// its last answer is five minutes old, thirty seconds when the player asks for it; a SERVER not
// within thirty seconds of its last answer, or of being given up; one that stayed silent five times
// running once an hour. `now_s` is the caller's clock in unix seconds, everywhere.
//
//   ServerIndex known;
//   known.open(path);                     // one file a game; damaged or missing: starts empty
//   for (const KeptServer& s : known.servers()) ...
//   known.heard(address, info, ping, now_s);  known.missed(address, now_s);
//   known.keep_up(now_s);                 // each frame: writes now and then, on a thread of its
//   own
//
// BOUNDED: `kMostKept` servers. One no master has named and that has not answered for
// `kForgetAfterS` goes, and past the bound the longest unheard goes first; a favourite and a server
// once joined stay.
//
// THE FILE: a mark and a version, the sources with their times, each server as its own run of
// bytes, a checksum of it all (little-endian, varints). A server is put in bytes when it changes,
// so a write only joins them: well under a millisecond of the frame for a thousand servers (`labs
// browser`).
//
// ge:summary The servers a game knows, kept on disk between launches, and when each may be asked
// ge:keywords server-index server-browser kept-servers cache favourite recent master-age gentle
// ge:keywords ask-due source-due stale misses servers-file bounded forget
// ge:skill net
// ge:test tests/serverlist_server_index_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "net/server_list.hpp"

namespace ge::serverlist {

inline constexpr int64_t kSourceAgesS =
    int64_t{5} * 60;                            // a master's answer, before it is asked again
inline constexpr int64_t kSourcePressedS = 30;  // the same when the player presses for it
inline constexpr int64_t kServerAgesS = 30;
inline constexpr int64_t kSilentAgesS =
    int64_t{60} * 60;  // a server silent `kSilentAfter` times running
inline constexpr int32_t kSilentAfter = 5;
inline constexpr int64_t kForgetAfterS = int64_t{14} * 24 * 60 * 60;
inline constexpr size_t kMostKept = 2048;

struct KeptServer {
  net::Address address;
  net::ServerInfo info;  // its last answer whole; empty before the first
  int32_t ping_ms = -1;
  int64_t heard_s = 0;  // its last answer; 0 never
  int64_t named_s = 0;  // a master or a web list last named it; 0 never
  int64_t asked_s = 0;  // last asked in vain; 0 never
  int32_t misses = 0;   // in vain since its last answer
  int32_t joins = 0;
  int64_t joined_s = 0;
  bool favourite = false;

  bool quiet() const { return misses >= kSilentAfter; }
};

// Whether the server may be asked at `now_s`.
bool ask_due(const KeptServer& s, int64_t now_s);

class ServerIndex {
 public:
  ServerIndex();
  ~ServerIndex();  // what is not written yet is
  ServerIndex(const ServerIndex&) = delete;
  ServerIndex& operator=(const ServerIndex&) = delete;

  // Another file in place of this one, which is written first. "": kept in memory alone.
  void open(const std::filesystem::path& file);
  const std::filesystem::path& file() const;

  const std::vector<KeptServer>& servers() const;
  // Its place in `servers()`, -1 unknown. Good until the next change.
  int find(const net::Address& a) const;

  void heard(const net::Address& a, const net::ServerInfo& info, int32_t ping_ms, int64_t now_s);
  // Its answer to another, a hub: kept unless ours is as fresh. The ping stays ours to measure, so
  // a server never asked from here is due at once.
  void heard_of(const net::Address& a, const net::ServerInfo& info, int64_t then_s);
  void missed(const net::Address& a, int64_t now_s);
  void named(const net::Address& a, int64_t now_s);
  void joined(const net::Address& a, int64_t now_s);
  void set_favourite(const net::Address& a, bool on);

  // A place servers are named (a master's address, a web list's), by how its answer has aged.
  bool source_due(std::string_view source, int64_t now_s, bool pressed) const;
  void source_answered(std::string_view source, int64_t now_s);
  int64_t source_age(std::string_view source, int64_t now_s) const;  // -1: it never answered

  // Forgets what has aged and writes what has changed, at most every ten seconds; `save_now` at
  // once.
  void keep_up(int64_t now_s);
  void save_now(int64_t now_s);
  // Until the write under way has ended.
  void wait();

 private:
  struct State;
  std::unique_ptr<State> st_;
};

// The file's bytes and back; false (and nothing read) for damaged ones or another version's.
struct KeptSource {
  std::string name;
  int64_t answered_s = 0;
};
std::vector<uint8_t> write_server_index(std::span<const KeptServer> servers,
                                        std::span<const KeptSource> sources);
bool read_server_index(std::span<const uint8_t> bytes, std::vector<KeptServer>& servers,
                       std::vector<KeptSource>& sources);

}  // namespace ge::serverlist
