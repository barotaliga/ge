// REPLICATION'S MESSAGES, stated once for the server (replicate_server.cpp) and the client
// (replicate_client.cpp), and not installed: a game replicates through replicate.hpp.
//
//   snapshot  a HEAD byte: kind 1 in its low 3 bits, the flags above them; the tick, a varint;
//             back u8 (the tick less its baseline's; 0: whole, so a baseline is at most 255 ticks
//             old); then by the flags, as varints: the own entity (kHasOwn), the applied input as
//             a zigzag of its change from the one the baseline said (kHasInputs; against 0 when
//             whole) and the newest input the server has HEARD as a zigzag of its distance past
//             the applied one (kHasInputs); then slack i8 (kHasSlack: the fewest inputs the
//             client's queue held over the last window when one was applied; -1: a tick went
//             without); then the entries as BITS (least significant first), each its op first:
//               op 2, id 16:  update  a field mask, then each changed field in its bits
//                             new     every field in its bits
//                             gone    nothing more
//               op 2 end:     the last (no id)
//             a row of the baseline no entry names is kept as it was
//   snapshot with inputs  kind 3: a snapshot (as kind 1), then a TRAILER: for each other player
//             near the client's entity (THE PREDICTED WORLD), id u16 and the last input the server
//             applied for it (input_size), then the trailer's byte count u16, last
//   input     kind 2, then as varints: acked snapshot (0: none), view tick x256, rate (bytes a
//             second, 0: no cap), update rate (snapshots a second, 0: the server's), newest
//             input; then COUNT u8: the inputs sent (its low 7 bits) and, in its top bit, whether
//             the oldest is a change against the input just before it (one the server said it
//             heard; else the oldest is whole). Then the last `count` inputs, oldest first:
//             none the server has heard is sent again. The oldest is whole (input_size bytes) or
//             that change; each after it is a CHANGE against the one before: a mask of the bytes
//             that differ (a bit a byte, ceil(input_size / 8) bytes), then those bytes, so a held
//             stick costs the mask alone. After each input, how far behind the view tick it was
//             drawn when made (x256, saturated at 65535): a varint for the oldest, a zigzag
//             varint of the difference from the one before for the rest
//   event     kind 4 (reliable, server to the client that caused it), event kind u8, the input
//             that caused it u32, payload size u8, then the payload (at most kMaxEventPayload)
//
// Both little endian (wire.hpp) up to the bits.
//
// ge:summary Replication's messages: the snapshot's delta entries as bits, the inputs not yet heard
// ge:keywords net replicate wire snapshot delta bits bitstream bit-writer input ack encode decode
// ge:keywords snapshot-header varint input-heard input-delta
// ge:skill net
// ge:test tests/net_replicate_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>

#include "net/wire.hpp"

namespace ge::net::replicate_wire {

constexpr size_t kMaxInputBytes = 32;  // replicate.hpp's kMaxInputSize, which a test holds equal
constexpr uint8_t kSnapshot = 1, kInput = 2, kSnapshotInputs = 3, kEvent = 4;
constexpr uint8_t kUpdate = 0, kNew = 1, kGone = 2, kEnd = 3;
constexpr uint8_t kHasOwn = 1, kHasSlack = 2, kHasInputs = 4;  // a snapshot's flags
constexpr int kKindBits = 3;                                   // the head byte's kind
constexpr uint8_t kKindMask = (1u << kKindBits) - 1;
constexpr uint8_t head_byte(uint8_t kind, uint8_t flags) {
  return static_cast<uint8_t>(kind | flags << kKindBits);
}
constexpr size_t kSnapshotHeader = 1 + 1 + 1;  // the least: head, tick, back
// The most: head, tick, back, own, applied, heard, slack.
constexpr size_t kSnapshotHeaderMax = 1 + 5 + 3 + 5 + 5 + 1 + 1;
// Inputs the server keeps as heard, by number, for a client's oldest to be a change against: a
// client that has not heard back for this many inputs sends its oldest whole.
constexpr uint32_t kHeardRing = 64;
constexpr uint8_t kCountMask = 0x7f, kOldestChanged = 0x80;  // an input message's count byte
constexpr uint32_t kMaxBack = 255;  // the oldest baseline a snapshot names, in ticks
constexpr size_t kInputHeader = 1 + 5 + 5 + 5 + 3 + 5 + 1;  // the most: kind, varints, count
constexpr size_t kInputTiming = 3;  // the most after each input: how far behind the view, a varint
// The most one input takes after the oldest: its mask and every byte changed.
constexpr size_t input_change_most(size_t n) { return (n + 7) / 8 + n; }
constexpr size_t kSnapshotFloor = 64;  // the least a rate leaves a snapshot

// Bits written least significant first into a caller's buffer; a write past its end sets
// `overflow` and writes nothing more.
struct BitWriter {
  uint8_t* data;
  size_t capacity;  // bytes
  size_t bits = 0;
  bool overflow = false;
};

inline void put_bits(BitWriter& w, uint32_t v, int n) {
  if (w.overflow || w.bits + static_cast<size_t>(n) > w.capacity * 8) {
    w.overflow = true;
    return;
  }
  for (int i = 0; i < n; i++) {
    const size_t at = w.bits + static_cast<size_t>(i);
    const auto bit = static_cast<uint8_t>(1u << (at & 7));
    if ((v >> i) & 1u) {
      w.data[at >> 3] |= bit;
    } else {
      w.data[at >> 3] &= static_cast<uint8_t>(~bit);
    }
  }
  w.bits += static_cast<size_t>(n);
}

inline size_t bytes_of(const BitWriter& w) { return (w.bits + 7) / 8; }

struct BitReader {
  const uint8_t* data;
  size_t size;  // bytes
  size_t bits = 0;
  bool bad = false;
};

inline uint32_t get_bits(BitReader& r, int n) {
  if (r.bad || r.bits + static_cast<size_t>(n) > r.size * 8) {
    r.bad = true;
    return 0;
  }
  uint32_t v = 0;
  for (int i = 0; i < n; i++) {
    const size_t at = r.bits + static_cast<size_t>(i);
    v |= static_cast<uint32_t>((r.data[at >> 3] >> (at & 7)) & 1u) << i;
  }
  r.bits += static_cast<size_t>(n);
  return v;
}

// An input as a change against `before` (input_size `n`): the mask, then the bytes that differ.
inline void write_input_change(Writer& w, const uint8_t* before, const uint8_t* input, size_t n) {
  for (size_t at = 0; at < n; at += 8) {
    uint8_t mask = 0;
    for (size_t k = 0; k < 8 && at + k < n; k++) {
      if (input[at + k] != before[at + k]) mask = static_cast<uint8_t>(mask | (1u << k));
    }
    write_u8(w, mask);
  }
  for (size_t k = 0; k < n; k++) {
    if (input[k] != before[k]) write_u8(w, input[k]);
  }
}
// The input a change against `before` names, into `input`; false when the message ran out.
inline bool read_input_change(Reader& r, const uint8_t* before, uint8_t* input, size_t n) {
  uint8_t masks[(kMaxInputBytes + 7) / 8];
  for (size_t at = 0; at < n; at += 8) masks[at / 8] = read_u8(r);
  for (size_t k = 0; k < n; k++) {
    input[k] = (masks[k / 8] >> (k % 8) & 1) ? read_u8(r) : before[k];
  }
  return !r.bad;
}

inline uint64_t zigzag(int64_t v) {
  return (static_cast<uint64_t>(v) << 1) ^ static_cast<uint64_t>(v >> 63);
}
inline int64_t unzigzag(uint64_t v) {
  return static_cast<int64_t>(v >> 1) ^ -static_cast<int64_t>(v & 1);
}

}  // namespace ge::net::replicate_wire
