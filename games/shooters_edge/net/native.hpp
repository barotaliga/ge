// THE NATIVE PROTOCOL'S LINK (M18x, docs/goals/M18x.md): the node our client and our server run
// for every game Shooter's Edge plays (QuakeWorld's server and client, Quake II's), the game's own
// stream carried inside it (engine/net/tunnel.hpp) on the server's one port. A server's
// `sv_protocol` says who may join: `hybrid` (the default) offers the link to our client and serves
// a classic client beside it, `classic` never offers it, `native` refuses a client that did not
// come through it (`kNativeRefusal`).
//
// THE VERSION. The native protocol is ours to change as we please, with no promise to older
// clients yet: raise kNativeVersion with every change to what the link carries. A client of
// another version fails the node's handshake, so it joins the classic way where the server is
// hybrid and is refused with what to do where it speaks only its own.
//
// ge:summary The native protocol's link for every game: its version, the node's config, the refusal
// ge:keywords native-protocol tunnel sv_protocol hybrid native-version native_config protocol-mode
// ge:skill net shooter
// ge:test tests/shooters_edge_remote_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "net/tunnel.hpp"

namespace shooters_edge::net {

inline constexpr uint32_t kNativeVersion = 1;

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
  return c;
}

}  // namespace shooters_edge::net
