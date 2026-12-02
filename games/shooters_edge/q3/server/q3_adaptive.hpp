// QUAKE III ARENA'S ADAPTIVE PACKING: the one place its protocol packs bytes with a code that
// LEARNS as it goes, the text of a client's `connect` packet (q3_oob.hpp). Every in-band message
// uses the fixed table of q3_bits.hpp instead.
//
// THE CODE. Both ends start with a tree of one leaf, "a byte value not sent before". A byte value
// met for the first time goes out as that leaf's path and then its eight bits, highest first; one
// met before goes out as its own leaf's path from the root (a 1 for each right turn). After each
// byte both ends count it and reorder the tree alike, so values met often rise and their paths
// shorten. Bits fill each byte from its lowest bit up.
//
// THE PACKED FORM is the plain length as two bytes, high byte first, then the bits. Its length is
// one byte more than the bits need when they end on a byte's edge (that byte is written as 0).
//
// UNPACKING never fails: the length it reads is cut to the caller's room, bits past the packed
// bytes' end read as zeros, and bytes it could not reach (a packed form cut short) are zeros,
// which `cut` reports. A hostile length costs at most `room` bytes.
//
// ge:summary Quake III Arena's adaptive byte packing of the connect packet: pack and unpack
// ge:keywords q3 adaptive huffman pack unpack connect not-yet-sent tree rank block-leader
// ge:keywords protocol-68 compress decompress
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_adaptive_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace shooters_edge::net {

constexpr size_t kQ3AdaptiveMost = 65535;  // the longest plain run the length's two bytes say

// `plain` packed (§ THE PACKED FORM). Nothing for an empty run or one longer than
// kQ3AdaptiveMost.
std::vector<uint8_t> q3_adaptive_pack(std::span<const uint8_t> plain);

// What `packed` holds, at most `room` bytes of it (§ UNPACKING). Nothing, and `cut`, for fewer
// than the length's two bytes.
std::vector<uint8_t> q3_adaptive_unpack(std::span<const uint8_t> packed, size_t room, bool& cut);

}  // namespace shooters_edge::net
