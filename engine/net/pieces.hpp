// A DATAGRAM IN TWO PIECES: a carrier whose datagrams are smaller than a game's (a WebTransport
// session's 1150 bytes against a game packet's 1450, webtransport/endpoint.hpp) sends one that
// does not fit as two numbered pieces, and the far end puts them together. Both ends are ours: the
// page (engine/web's `wt_pipe`) and the forwarder (webtransport/forward.hpp).
//
// NOTHING IS ADDED TO A DATAGRAM THAT FITS: it goes exactly as the game sent it. A piece starts
// with four bytes no game packet is likely to start with (`kPieceMark`), its datagram's number and
// its place; a whole datagram that happens to start with them goes as two pieces too, so what
// starts with the mark is always a piece. A piece whose other half never comes is dropped, as UDP
// drops a datagram that lost a fragment, and pieces out of order or doubled are put right.
//
// THE FAR END MUST KNOW. The end that opens the session says it reads pieces in the path it opens
// (`with_pieces`: "/play?to=...&pieces=1"), and the other sends it pieces only then
// (`names_pieces`).
//
//   PieceSplit out{1150};  split_send(out, data, size, [&](const uint8_t* d, size_t n) {...});
//   PieceJoin in;          if (join_piece(in, d, n, whole)) ... `whole` is the game's datagram
//
// ge:summary A datagram too big for its carrier sent as two numbered pieces and joined again
// ge:keywords net pieces split join fragment reassembly datagram too_big mtu webtransport wt_pipe
// ge:keywords with_pieces names_pieces
// ge:skill net
// ge:test tests/net_pieces_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace ge::net {

inline constexpr std::array<uint8_t, 4> kPieceMark = {0xd7, 0x70, 0xce, 0xfe};
constexpr size_t kPieceHeader = 7;  // the mark (4), the datagram's number (2), the place (1)

struct PieceSplit {
  size_t most = 0;      // the carrier's largest datagram
  uint16_t number = 0;  // the next split datagram's
};

// Whether `data` is a piece (starts with the mark).
bool is_piece(const uint8_t* data, size_t size);
// Whether two pieces of the carrier's datagrams hold `size` bytes.
bool pieces_hold(const PieceSplit& s, size_t size);
// Hands `send` the datagram as it is, or its two pieces; false when it is too big for two or a
// send failed.
bool split_send(PieceSplit& s, const uint8_t* data, size_t size,
                const std::function<bool(const uint8_t*, size_t)>& send);

struct PieceJoin {
  // Datagrams being put together, by their number: a few, for pieces that overtake each other.
  struct Slot {
    bool used = false;
    uint16_t number = 0;
    std::array<bool, 2> have{};  // both: joined already, so a doubled piece is dropped
    std::array<std::vector<uint8_t>, 2> part;
  };
  std::array<Slot, 4> slots;
};

// What the carrier handed over: true with the game's datagram in `whole` (a datagram that is no
// piece, or the one this piece completes), false when its other half is still to come.
bool join_piece(PieceJoin& j, const uint8_t* data, size_t size, std::vector<uint8_t>& whole);

// `url` (or a path) with the word that its opener reads pieces, and whether a path says so.
std::string with_pieces(std::string_view url);
bool names_pieces(std::string_view path);

}  // namespace ge::net
