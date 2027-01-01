// WHAT TWO OF OUR OWN ENDS SAY BEHIND A MESSAGE'S END. A message of this generation closes with an
// end operation, and a reader stops there: bytes past it are nobody's. Our server and our client
// put what the classic wire has no word for (a player's voice) in those bytes, and a recording
// keeps the message as it came, so any program that reads the generation's recordings still does.
//
// Neither end writes a tail before the other has said that it reads one (the game's to agree on):
// another program's client or server is never sent a byte of it.
//
// THE BYTES, behind the message's last whole byte and not in its packed code: the mark `47 45`,
// then parts to the message's end, each a kind, a little-endian 16-bit length and its bytes. Bytes
// that are not exactly so are no tail, and are passed over.
//
// ge:summary Bytes of our own behind a message's end, which every other reader passes over
// ge:keywords tail message-end extension voice parts tail_put tail_bytes tail_parts gen3
// ge:skill gen3 net
// ge:test tests/gen3_tail_test.cpp
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ge::gen3 {

inline constexpr uint8_t kTailMark[2] = {0x47, 0x45};
inline constexpr size_t kTailPartHead = 3;  // a part's kind and length

// The kinds of part.
inline constexpr uint8_t kTailVoice = 1;     // a player's voice, as the server relays it
inline constexpr uint8_t kTailOwnVoice = 2;  // in a recording: what its maker said

// One part added to `parts`, which is kept without the mark until a message takes it.
inline void tail_put(std::vector<uint8_t>& parts, uint8_t kind, std::span<const uint8_t> bytes) {
  if (bytes.size() > 0xffff) return;
  const size_t at = parts.size();
  parts.resize(at + kTailPartHead + bytes.size());
  const std::span<uint8_t> part = std::span(parts).subspan(at);
  part[0] = kind;
  part[1] = uint8_t(bytes.size() & 255);
  part[2] = uint8_t(bytes.size() >> 8);
  std::copy(bytes.begin(), bytes.end(), part.begin() + kTailPartHead);
}

// Each part of `parts` handed to `take(kind, bytes)`; false, with the rest left, at one cut short.
template <class Take>
bool tail_parts(std::span<const uint8_t> parts, Take&& take) {
  while (!parts.empty()) {
    if (parts.size() < kTailPartHead) return false;
    const size_t size = size_t(parts[1]) | size_t(parts[2]) << 8;
    if (parts.size() - kTailPartHead < size) return false;
    take(parts[0], parts.subspan(kTailPartHead, size));
    parts = parts.subspan(kTailPartHead + size);
  }
  return true;
}

// The parts behind a message whose end operation was read up to `bit`; empty when it has no tail.
inline std::span<const uint8_t> tail_bytes(std::span<const uint8_t> message, size_t bit) {
  const size_t end = (bit >> 3) + 1;  // the length the writer gave the message (bits.hpp)
  if (message.size() <= end + sizeof kTailMark) return {};
  if (message[end] != kTailMark[0] || message[end + 1] != kTailMark[1]) return {};
  const std::span<const uint8_t> parts = message.subspan(end + sizeof kTailMark);
  return tail_parts(parts, [](uint8_t, std::span<const uint8_t>) {}) ? parts
                                                                     : std::span<const uint8_t>{};
}

// `parts` put behind a message of `size` bytes in `room`, and let go. The message's new size; the
// old one when there are none or they do not fit.
inline size_t tail_close(std::span<uint8_t> room, size_t size, std::vector<uint8_t>& parts) {
  const size_t left = room.size() - std::min(size, room.size());
  const size_t adds = sizeof kTailMark + parts.size();
  if (!parts.empty() && adds <= left) {
    const std::span<uint8_t> tail = room.last(left);
    std::ranges::copy(kTailMark, tail.begin());
    std::ranges::copy(parts, tail.begin() + sizeof kTailMark);
    size += adds;
  }
  parts.clear();
  return size;
}

}  // namespace ge::gen3
