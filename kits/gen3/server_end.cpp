// The server end's parts that hold no game record: the slots' state names and where an address
// is (this machine, the server's own network).
//
// ge:summary The server end's record-free parts: slot state names, this machine, own network
// ge:keywords server-end slot-state this_machine on_own_network private-address loopback
// ge:skill gen3 net
// ge:test tests/gen3_server_end_test.cpp
#include "gen3/server_end.hpp"

#include <algorithm>

namespace ge::gen3 {

namespace {

// An address no router carries past its own network: IPv4's private, link-local and loopback
// blocks, and IPv6's loopback, link-local and unique local ones.
struct Block {
  uint32_t prefix;
  int bits;
};
constexpr Block kOwnBlocks[] = {
    {0x0a000000u, 8}, {0xac100000u, 12}, {0xc0a80000u, 16}, {0xa9fe0000u, 16}, {0x7f000000u, 8}};

}  // namespace

bool on_own_network(const ge::net::Address& a) {
  if (a.family == ge::net::Family::ipv4) {
    uint32_t host = 0;
    for (int i = 0; i < 4; i++) host = host << 8 | a.bytes[i];
    for (const Block& block : kOwnBlocks)
      if ((host ^ block.prefix) >> (32 - block.bits) == 0) return true;
    return false;
  }
  if (a.family != ge::net::Family::ipv6) return false;
  // The first sixteen bits name the block: link-local is their top ten, unique local their top
  // seven; loopback is all zero up to a last one.
  const unsigned top = unsigned(a.bytes[0]) << 8 | a.bytes[1];
  if (top >> 6 == 0x3fa || top >> 9 == 0x7e) return true;
  const std::span<const uint8_t> all(a.bytes);
  return all.back() == 1 && std::count(all.begin(), all.end(), 0) == std::ptrdiff_t(all.size() - 1);
}

bool this_machine(const ge::net::Address& a) {
  if (a.family == ge::net::Family::ipv4) return a.bytes[0] == 127;
  if (a.family != ge::net::Family::ipv6) return false;
  for (int i = 0; i < 15; i++)
    if (a.bytes[i] != 0) return false;
  return a.bytes[15] == 1;
}

const char* slot_state_name(SlotState s) {
  switch (s) {
    case SlotState::free:
      return "free";
    case SlotState::zombie:
      return "zombie";
    case SlotState::connected:
      return "connected";
    case SlotState::primed:
      return "primed";
    case SlotState::active:
      return "active";
  }
  return "?";
}

}  // namespace ge::gen3
