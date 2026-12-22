// A SERVER'S ADDRESS LIST: the addresses an administrator bans (or, with the list turned round,
// the only ones let in), the same for every multiplayer game on the engine (docs/servers.md).
//
// AN ENTRY is an IPv4 pattern of up to four numbers, a missing or `*` part matching any number, so
// "10.0" and "10.0.*.*" both match the whole 10.0.x.x subnet; an optional `/<bits>` takes only the
// first bits of what is written ("10.0.4.0/22"). An IPv6 entry is an address with `/<bits>` or
// whole ("2001:db8::/32"); `*` alone matches every address of either kind. Each entry is `ban` or
// `safe` (an exact entry a player's vote may not ban) and may end at a time (Unix seconds; 0
// never). Entries match by their text as written: `remove` takes the same text.
//
// THE MODE (`sv_banmode`, classic `filterban`): 1, the list refuses the addresses it matches; 0,
// only the addresses it matches are let in (a private server). An address a safe entry matches is
// never refused, whatever else matches it.
//
// THE CONSOLE WORDS (`ban_command`): `addip <pattern> [ban|safe] [+<seconds>|<unix time>]`,
// `removeip <pattern>`, `listip`, `writeip` (the list as `addip` lines, for a cfg the server runs
// at start). Entries past their time are dropped when the list is next checked.
//
// A VIP LIST is the same list with a level in place of ban or safe (`vip_command`):
// `vip_addip <pattern> [level]` (1 when left out), `vip_removeip`, `vip_listip`, `vip_writeip`;
// `ban_match` finds the entry whose level an address gets.
//
// A BLACKHOLE LIST is the same list again, for addresses a server never hears: every datagram from
// one is dropped before it is read, an out-of-band query too (`blackhole_command`):
// `blackhole_addip <pattern> [+<seconds>|<unix time>]`, `blackhole_removeip`, `blackhole_listip`,
// `blackhole_writeip`; `blackholed` is the test a game's receive loop makes.
//
// The clock is the caller's (`now`, Unix seconds), so a list never reads one itself. A simulated
// address counts as the IPv4 address net/address.hpp maps it to.
//
// ge:summary A server's ban list by address: patterns, ban or safe, times, the mode, the words
// ge:keywords ban banlist addip removeip listip writeip filterban sv_banmode ban-mode safe-entry
// ge:keywords address-filter subnet ip-ban banned ban_command ban_refuses vip vip_addip vip-list
// ge:keywords vip_command vip-level ban_file_read ban_file_write listip-cfg blackhole
// ge:keywords blackhole_addip blackhole_removeip blackhole_listip blackholed ignored-address
// ge:skill net
// ge:test tests/server_bans_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "net/address.hpp"

namespace ge::server {

struct BanEntry {
  std::string text;   // the pattern as written
  int64_t until = 0;  // Unix seconds it ends at (0: never)
  int level = 0;      // a VIP list's level (at least 1)
  uint32_t ip = 0;    // the pattern's address, most significant byte first
  uint32_t mask = 0;  // the bits that must match
  int bits6 = -1;     // an IPv6 pattern's bits (0..128); -1: an IPv4 one
  uint8_t ip6[16] = {};
  bool safe = false;  // never refused; a vote may not ban it
};

struct BanList {
  std::vector<BanEntry> entries;
};

// `text` read as a pattern (above); false when it is not one.
bool parse_ban_pattern(std::string_view text, BanEntry& out);
// The entry that matches `a` at `now` (expired ones skipped); null when none does.
const BanEntry* ban_match(const BanList& list, const net::Address& a, int64_t now);
// Whether the server refuses `a` under `ban_mode` (1: the list bans; 0: only the list may join).
bool ban_refuses(const BanList& list, int ban_mode, const net::Address& a, int64_t now);
// A console line when it is one of the list's words: true, its answer in `out` (`writeip`'s is
// the cfg lines). Expired entries are dropped first.
bool ban_command(BanList& list, std::string_view line, int64_t now, std::string& out);
// The same for a VIP list's words (above).
bool vip_command(BanList& list, std::string_view line, int64_t now, std::string& out);
// The same for a blackhole list's words (above).
bool blackhole_command(BanList& list, std::string_view line, int64_t now, std::string& out);
// Whether every datagram from `a` is to be dropped unread: a blackhole entry matches it at `now`.
bool blackholed(const BanList& list, const net::Address& a, int64_t now);
// THE LIST'S FILE, for a game whose endpoint answers its own words: the `addip` lines `writeip`
// saved read back into `list` (a classic game's `sv addip` lines too; a line the words do not take
// is left out; no file: nothing), with `mode` given, a `set filterban <n>` line setting it; and
// `writeip`'s lines (`text`) saved to `path`, its answer the line an administrator reads.
void ban_file_read(BanList& list, const std::string& path, int64_t now, int* mode = nullptr);
std::string ban_file_write(const BanList& list, const std::string& path, const std::string& text);

}  // namespace ge::server
