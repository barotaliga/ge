// THE NATIVE PROTOCOL'S LINK (M18x, docs/goals/M18x.md): the node our client and our server run
// for every game Shooter's Edge plays (QuakeWorld's server and client, Quake II's), the game's own
// stream carried inside it (engine/net/tunnel.hpp) on the server's one port. A server's
// `sv_protocol` says who may join: `hybrid` (the default) offers the link to our client and serves
// a classic client beside it, `classic` never offers it, `native` refuses a client that did not
// come through it (`kNativeRefusal`).
//
// SEALED (secure joins, M18x slice 2): a server with accounts runs its node with security on,
// under the host key its master gave it (`account::JoinKey`, server/accounts.hpp), and opens its
// node only once that key is in. Its challenge then names its host id and its master's tag, and our
// client asks its own master (when the tag is its account file's) for a connect token to that host
// before it connects the node (`NativeJoin`); a player with no account there joins classically on
// a hybrid server. A server with no accounts runs its node unsealed.
//
// THE VERSION. The native protocol is ours to change as we please, with no promise to older
// clients yet: raise kNativeVersion with every change to what the link carries. Our client asks
// with its version; a server of another one offers it no node, so it joins the classic way where
// the server is hybrid (told which side is behind) and is refused with what to do where it speaks
// only its own (the node's handshake still refuses a client that skips the ask).
//
// ge:summary The native protocol's link for every game: its version, the node's config, the refusal
// ge:keywords native-protocol tunnel sv_protocol hybrid native-version native_config protocol-mode
// ge:keywords version-mismatch native_version_note native_version_refusal
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_test.cpp
#pragma once

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>

#include "account/join_service.hpp"
#include "net/front_link.hpp"
#include "net/node.hpp"
#include "net/token.hpp"
#include "net/tunnel.hpp"

namespace shooters_edge::net {

// 2: entities on the node's snapshots; 3: QuakeWorld's moves on the replication inputs; 4: its
// other players on the snapshots; 5: the classic channel's compact header
// (shooters_edge/classic/protocol/channel.hpp § CARRIED); 6: Quake II's moves on the replication
// inputs; 7: svc ge_moved in 16 bits; 8: a laser's far end in Quake II's entity rows
inline constexpr uint32_t kNativeVersion = 8;

// The node's channels beyond the tunnel's (net/tunnel.hpp § THE GAME'S OWN CHANNELS): the
// entities' snapshots down and the acks up (replication, net/replicate.hpp).
inline constexpr int kNativeSnapshotChannel = 1, kNativeInputChannel = 2;

// What `sv_protocol native` tells a client that came the classic way.
inline constexpr const char* kNativeRefusal =
    "This server takes only Shooter's Edge players on its own protocol. Join it with an "
    "up-to-date Shooter's Edge.";

// `sv_protocol`'s word read into the two switches a server keeps ("" the default, hybrid); false
// with `error` naming the setting for a word that is no mode.
inline bool protocol_mode(const std::string& word, bool& native, bool& native_only,
                          std::string& error) {
  if (!word.empty() && word != "classic" && word != "hybrid" && word != "native") {
    error =
        "sv_protocol is \"" + word + "\", which is no protocol mode: set classic, hybrid or native";
    return false;
  }
  native = word != "classic";
  native_only = word == "native";
  return true;
}

// sv_protocol's entry in a server's rules, the same for every game.
inline constexpr const char* kProtocolHelp =
    "Which protocols the server speaks: the classic one, Shooter's Edge's own, or both.";
inline constexpr const char* kProtocolValues =
    "classic: everyone the classic way; hybrid: Shooter's Edge's players through its own "
    "protocol, the others the classic way (the default); native: Shooter's Edge's players alone";

inline ge::net::TunnelConfig native_config(uint64_t seed) {
  ge::net::TunnelConfig c;
  c.protocol = ge::net::protocol_id("shooters_edge-native", kNativeVersion);
  c.seed = seed;
  c.channels = 2;
  c.delivery[kNativeSnapshotChannel - 1] = ge::net::Delivery::unreliable;
  c.delivery[kNativeInputChannel - 1] = ge::net::Delivery::unreliable;
  return c;
}

inline uint32_t native_protocol() { return native_config(0).protocol; }

// A master's tag (16 hex digits) as a number for the wire, and back.
inline uint64_t tag_number(const std::string& tag) {
  return std::strtoull(tag.c_str(), nullptr, 16);
}
inline std::string tag_text(uint64_t n) {
  static constexpr char kHex[] = "0123456789abcdef";
  std::string s(16, '0');
  for (int i = 15; i >= 0; i--, n >>= 4) s[size_t(i)] = kHex[n & 15];
  return s;
}

// Why a match behind a router could not be reached through the rendezvous, in a player's words
// (a join's refusal, said after "couldn't join <address>: ").
inline std::string reach_refusal(ge::net::ReachWhy why) {
  switch (why) {
    case ge::net::ReachWhy::unknown_session:
      return "the match is no longer listed, it may have ended";
    case ge::net::ReachWhy::no_answer:
      return "the rendezvous that lists the match did not answer";
    case ge::net::ReachWhy::no_relay:
    case ge::net::ReachWhy::timed_out:
    case ge::net::ReachWhy::none:
      break;
  }
  return "could not get through to the match's router";
}

// THE VERSION ASKED. Our client asks for the link with its version (`getchallenge native <n>`);
// a server of another version offers no node, so the client joins the classic way where the
// server is hybrid (told so by `native_version_note`) and is refused with which side is behind
// (`native_version_refusal`) where it speaks only its own. An ask with no number is taken as the
// server's own version (the node's handshake still refuses another).
inline uint32_t native_asked_version(const std::string& word) {
  return word.empty() ? kNativeVersion
                      : static_cast<uint32_t>(std::strtoul(word.c_str(), nullptr, 10));
}
// How our client writes that ask: the one place, for the client and for a port that answers while
// its server sleeps (scale_games.hpp). QuakeWorld's and Quake II's handshake takes two words;
// the third generation's takes ONE, after its own request (gen3_host.hpp § THE OFFER).
inline std::string native_challenge_ask() {
  return "getchallenge native " + std::to_string(kNativeVersion);
}
inline constexpr std::string_view kOfferWord = "native";
inline std::string offer_ask(uint32_t version) {
  return std::string(kOfferWord) + std::to_string(version);
}
inline std::string native_version_note(uint32_t theirs) {
  return theirs < kNativeVersion
             ? "This server runs a newer Shooter's Edge than yours, so you join it the classic "
               "way. Update Shooter's Edge to play it on its own protocol."
             : "This server runs an older Shooter's Edge than yours, so you join it the classic "
               "way until it is updated.";
}
inline std::string native_version_refusal(uint32_t theirs) {
  return theirs < kNativeVersion
             ? "This server runs a newer Shooter's Edge than yours and takes only its own "
               "protocol. Update Shooter's Edge to join it."
             : "This server runs an older Shooter's Edge than yours and takes only its own "
               "protocol. It can be joined again once it is updated.";
}
// The last few clients whose asks named another version than the server's, by address, so the
// connect that follows the challenge is refused in the right words (`native_ask_keep` with 0: the
// address asked with the server's own since, and is forgotten).
struct NativeAsks {
  struct Ask {
    ge::net::Address from;
    uint32_t version = 0;
  };
  Ask asks[32];
  size_t next = 0;
};
inline void native_ask_keep(NativeAsks& a, const ge::net::Address& from, uint32_t version) {
  for (NativeAsks::Ask& k : a.asks)
    if (k.from == from) {
      k.version = version;
      return;
    }
  if (version == 0) return;  // the server's own version, and nothing kept to forget
  a.asks[a.next] = {from, version};
  a.next = (a.next + 1) % (sizeof a.asks / sizeof a.asks[0]);
}
// The other version `from` asked with (0: none, or its own).
inline uint32_t native_ask_other(const NativeAsks& a, const ge::net::Address& from) {
  for (const NativeAsks::Ask& k : a.asks)
    if (k.version != 0 && k.from == from) return k.version;
  return 0;
}
// What a native-only server tells a client that connected the classic way: which side is behind
// when it asked with another version, else the general refusal.
inline std::string native_refusal(const NativeAsks& a, const ge::net::Address& from) {
  const uint32_t theirs = native_ask_other(a, from);
  return theirs != 0 ? native_version_refusal(theirs) : std::string(kNativeRefusal);
}

// A SERVER BEHIND A FRONT (`sesv --scale`): the front answers the first half of the node's
// handshake itself, so our node checks the second half with the front's secret. Without it no
// player's link comes up, and he joins the classic way after seconds of trying.
inline bool native_front_secret(uint64_t& secret) {
  const char* told = std::getenv(ge::net::kFrontEnv);
  ge::net::FrontPlace place;
  if (told == nullptr || *told == '\0' || !ge::net::front_place_read(told, place)) return false;
  secret = ge::net::front_secret(place.key);
  return true;
}
inline void native_behind_front(ge::net::Tunnel& tunnel) {
  uint64_t secret = 0;
  if (native_front_secret(secret)) tunnel.node->secret = secret;
}
// Whether `from` may connect with a challenge this server never gave. The front gives the numbers
// out too, and swaps a classic join's for one of ours on the way; a join inside the link it cannot
// read. Nothing is let by: a challenge proves that an address is its sender's own, and the link's
// handshake proved that before a byte came through it. So: behind a front, and on the link. The
// caller sees that the address holds no player, whom a datagram forged around the link would
// replace.
inline bool native_front_vouches(const ge::net::Tunnel* tunnel, const ge::net::Address& from) {
  uint64_t secret = 0;
  return tunnel != nullptr && tunnel->node && ge::net::tunnel_carried(*tunnel, from) &&
         native_front_secret(secret) && tunnel->node->secret == secret;
}

// The server's node on `socket`, opened once it can be: at once with no accounts (`join` null,
// unsealed), else sealed with the host key once `join->ready`, its clock set to the tokens' Unix
// one. `opened` false: not yet (call again next frame). False with `error` when the socket
// refuses the node.
inline bool native_host(std::unique_ptr<ge::net::Tunnel>& tunnel, ge::net::Transport& socket,
                        uint64_t seed, const ge::account::JoinKey* join, int64_t (*unix_us)(),
                        int64_t now_us, bool& opened, std::string& error) {
  opened = false;
  if (tunnel) {
    opened = true;
    return true;
  }
  ge::net::TunnelConfig c = native_config(seed);
  if (join != nullptr) {
    if (!join->ready || unix_us == nullptr) return true;
    c.security.on = true;
    c.security.host_id = join->host_id;
    c.security.key = join->key;
    c.security.clock_offset_us = unix_us() - now_us;
  }
  tunnel = std::make_unique<ge::net::Tunnel>();
  if (!ge::net::tunnel_host(*tunnel, socket, c)) {
    tunnel.reset();
    error = "the server's socket could not take the native protocol's node";
    return false;
  }
  native_behind_front(*tunnel);
  opened = true;
  return true;
}

// OUR CLIENT'S SIDE of a sealed offer: the host and master the challenge named, then the token the
// window's account asked for (`token`), or `skip` to join classically. A client waits at most
// kTokenWait_s for one or the other.
inline constexpr double kTokenWait_s = 5;
struct NativeJoin {
  bool waiting = false;  // a sealed offer came: the token is wanted before the node connects
  uint64_t host_id = 0;
  std::string tag;    // the server's master's tag
  bool have = false;  // `token` is set
  bool skip = false;  // no token to be had: join the classic way
  ge::net::ConnectToken token;
  double since = 0;  // when the offer came
  // No token came: the challenge is asked for again without the native word before the connect, so
  // the server times the line and not the wait (server/join_ping.hpp).
  bool plain = false;
};

// The protocol a game's servers are listed under at the rendezvous (`ServerGame::listing`) and its
// browser asks for (`ServerQuery::listing`): one per game ("qw", "q2"), so JOIN A GAME in
// QuakeWorld lists QuakeWorld's matches alone though both games' links are one protocol.
inline uint32_t listing_protocol(const char* game) {
  return ge::net::protocol_id(std::string("shooters_edge-native-") + game, kNativeVersion);
}

}  // namespace shooters_edge::net
