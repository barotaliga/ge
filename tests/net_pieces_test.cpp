// engine/net/pieces.hpp: a datagram that fits its carrier goes untouched; a bigger one goes as two
// pieces that join again in any order, doubled or beside others; a lost half loses only its own
// datagram; one that starts with the pieces' mark is never mistaken for a piece; and the word in
// the path is written and read.
//
// ge:summary Test: datagrams split in two pieces and joined, lost, late, doubled and marked ones
// ge:keywords test net pieces split join fragment reassembly mark
// ge:skill net testing
#include "net/pieces.hpp"

#include <algorithm>
#include <vector>

#include "check.hpp"

using namespace ge::net;

namespace {

using Bytes = std::vector<uint8_t>;

Bytes bytes(size_t n, uint8_t seed) {
  Bytes v(n);
  for (size_t i = 0; i < n; i++) v[i] = static_cast<uint8_t>(seed + i * 7);
  return v;
}

std::vector<Bytes> sent(PieceSplit& s, const Bytes& d) {
  std::vector<Bytes> out;
  CHECK(split_send(s, d.data(), d.size(), [&](const uint8_t* p, size_t n) {
    CHECK(n <= s.most);
    out.emplace_back(p, p + n);
    return true;
  }));
  return out;
}

// What comes out of `j` for `d`: empty when its other half is still to come.
Bytes join(PieceJoin& j, const Bytes& d) {
  Bytes whole;
  return join_piece(j, d.data(), d.size(), whole) ? whole : Bytes{};
}

}  // namespace

TEST(pieces_leave_a_datagram_that_fits_alone) {
  PieceSplit s{1150};
  PieceJoin j;
  const Bytes d = bytes(1150, 1);
  const std::vector<Bytes> out = sent(s, d);
  CHECK(out.size() == 1 && out[0] == d);
  CHECK(join(j, out[0]) == d);
  CHECK(sent(s, {}).size() == 1);
}

TEST(pieces_join_in_any_order_and_once) {
  PieceSplit s{1150};
  PieceJoin j;
  const Bytes a = bytes(1151, 1), b = bytes(1450, 2);
  const std::vector<Bytes> pa = sent(s, a), pb = sent(s, b);
  CHECK(pa.size() == 2 && pb.size() == 2);
  CHECK(join(j, pa[0]).empty());
  CHECK(join(j, pb[1]).empty());
  CHECK(join(j, pa[0]).empty());  // doubled
  CHECK(join(j, pb[0]) == b);
  CHECK(join(j, pa[1]) == a);
  CHECK(join(j, pa[0]).empty() && join(j, pa[1]).empty());  // both doubled, after the join
}

TEST(pieces_lose_only_the_datagram_that_lost_a_half) {
  PieceSplit s{1150};
  PieceJoin j;
  // Past the number's wrap, every third datagram losing a half.
  for (int i = 0; i < 70000; i++) {
    const Bytes d = {kPieceMark[0], kPieceMark[1], kPieceMark[2], kPieceMark[3],
                     static_cast<uint8_t>(i)};
    const std::vector<Bytes> p = sent(s, d);
    CHECK(join(j, p[0]).empty());
    if (i % 3 != 0) CHECK(join(j, p[1]) == d);
  }
  // A half that comes long after its slot went to a newer datagram does not disturb that one.
  const std::vector<Bytes> old = sent(s, bytes(1450, 1));
  for (int i = 0; i < 3; i++) sent(s, bytes(1450, 2));
  const Bytes d = bytes(1450, 3);
  const std::vector<Bytes> p = sent(s, d);
  CHECK(join(j, p[0]).empty());
  CHECK(join(j, old[0]).empty() && join(j, old[1]).empty());
  CHECK(join(j, p[1]) == d);
  CHECK(join(j, Bytes{kPieceMark.begin(), kPieceMark.end()}).empty());  // cut short
}

TEST(pieces_carry_a_datagram_that_starts_with_their_mark) {
  PieceSplit s{1150};
  PieceJoin j;
  for (const size_t n : {size_t{4}, size_t{9}, size_t{1150}, size_t{1400}}) {
    Bytes d = bytes(n, 3);
    std::copy(kPieceMark.begin(), kPieceMark.end(), d.begin());
    const std::vector<Bytes> p = sent(s, d);
    CHECK(p.size() == 2);
    CHECK(join(j, p[0]).empty());
    CHECK(join(j, p[1]) == d);
  }
}

TEST(pieces_refuse_what_two_cannot_hold) {
  PieceSplit s{100};
  const Bytes d = bytes(187, 1);
  CHECK(pieces_hold(s, 186) && !pieces_hold(s, 187));
  CHECK(!split_send(s, d.data(), d.size(), [](const uint8_t*, size_t) { return true; }));
}

TEST(pieces_are_named_in_the_path) {
  CHECK(with_pieces("/play?to=1.2.3.4:5") == "/play?to=1.2.3.4:5&pieces=1");
  CHECK(with_pieces("https://h:1/play") == "https://h:1/play?pieces=1");
  CHECK(names_pieces(with_pieces("/play?to=1.2.3.4:5")) && names_pieces("/play?pieces=1&to=x"));
  CHECK(!names_pieces("/play?to=1.2.3.4:5") && !names_pieces("/play") &&
        !names_pieces("/p?pieces=12"));
}
