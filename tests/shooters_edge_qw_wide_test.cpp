// The wide multiview stream (qw_wide.hpp) rewritten as the classic one: a level of it built here
// field by field, fed in pieces as a socket gives them, and the match a watcher keeps from it.
//
// ge:summary A wide multiview stream reads as the same match: players, entities, baselines, temps
// ge:keywords qw-wide replacement-deltas multiview broadcast updateentities entity-reference
// ge:skill net testing
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q1/net/qw_mv_state.hpp"
#include "shooters_edge/games/q1/net/qw_wide.hpp"

namespace net = shooters_edge::net;

namespace {

using Bytes = std::vector<uint8_t>;

struct Say {
  Bytes b;
  Say& u8(int v) {
    b.push_back(static_cast<uint8_t>(v));
    return *this;
  }
  Say& u16(int v) { return u8(v & 255).u8(v >> 8 & 255); }
  Say& u32(uint32_t v) { return u16(static_cast<int>(v & 0xffff)).u16(static_cast<int>(v >> 16)); }
  Say& zeros(int n) {
    b.insert(b.end(), static_cast<size_t>(n), uint8_t{0});
    return *this;
  }
  Say& text(const std::string& s) {
    b.insert(b.end(), s.begin(), s.end());
    return u8(0);
  }
  Say& coord(float v) { return u16(static_cast<int>(v * 8) & 0xffff); }
};

Say server_data(uint32_t x2) {
  Say s;
  s.u8(11).u32(net::kMagicX).u32(net::kXSoundDbl | 0x400);
  if (x2 != 0) s.u32(net::kMagicX2).u32(x2);
  return s.u32(28).u32(1).text("qw").u32(0).text("A level").zeros(40);
}

// The flags of the wide form's fields, as its bytes hold them.
constexpr int kPlace = 2 | 4, kTurnXZ = 8, kTurnY = 16, kMotion = 64, kMore = 128;
constexpr int kReset = 1, kModel = 4, kSkin = 8;  // the second byte

void record(Bytes& out, int ms, int kind, const Say& body, uint32_t mask = 0) {
  net::mv_put_record(out, ms, kind, 0, mask, body.b);
}

// A level: two baselines (one of them past what the classic form holds), a frame with a player and
// both entities, one in which the player walks and an entity goes, and one that says nothing new.
Bytes wide_level() {
  Bytes out;
  record(out, 0, net::kMvRead, server_data(net::kX2Voice | net::kX2Wide));
  Say first;
  first.u8(66).u16(40).u8(kPlace | kMore).u8(kModel);
  first.coord(100).coord(200).coord(-24).u8(7);
  first.u8(66).u16(3000).u8(kPlace | kMore).u8(kModel).coord(1).coord(2).coord(3).u8(9);
  first.u8(21).u8(kPlace | kMore).u8(kModel).coord(5).coord(6).coord(7).u8(4);
  record(out, 0, net::kMvRead, first);
  Say one;
  one.u8(86).u32(0).u16(0x8000);
  one.u16(1).u8(kPlace | kTurnXZ | kTurnY | kMotion | kMore).u8(kReset | kModel | kSkin);
  one.coord(10).coord(20).coord(30);
  one.u16(0x0400).u16(0).u16(0x4000);  // pitch a third of his view's, turned over; yaw 90
  one.u8(8 | 16 | 128).u8(3 | 128).u16(80).u16(0).u8(5);  // walking, his speed, weapon frame 5
  one.u8(2).u8(1);
  one.u16(40).u8(kMore).u8(kReset);
  one.u16(3000).u8(kMore).u8(kReset);
  one.u16(0);
  one.u8(23).u8(6).u16(0x8000).u8(40).zeros(12);  // lightning of entity 40, its number the long way
  one.u8(23).u8(19).zeros(6).u8(3).u8(4);         // an explosion with its colours
  record(out, 13, net::kMvRead, one);
  Say two;
  two.u8(86).u32(0).u16(1).u8(2).coord(12).coord(20).u16(0x8000 | 40).u16(0);
  record(out, 13, net::kMvRead, two);
  record(out, 0, net::kMvMultiple, Say{}.u8(2).zeros(3).u8(86).u8(0).u8(86).u8(86));  // hidden
  record(out, 13, net::kMvRead, Say{}.u8(86).u32(0).u16(0));
  return out;
}

Bytes fed(std::span<const uint8_t> in, size_t piece, net::WideStream& s) {
  Bytes out;
  for (size_t at = 0; at < in.size(); at += piece)
    net::wide_feed(s, in.subspan(at, std::min(piece, in.size() - at)), out);
  return out;
}

// The records of `bytes` into `m`, `stop` of them at most.
void keep(net::MvState& m, std::span<const uint8_t> bytes, int stop = 1000) {
  size_t at = 0;
  net::MvRecord h;
  while (stop-- > 0 && net::mv_record(bytes.subspan(at), h) == net::MvSplit::ok) {
    CHECK(net::mv_apply(m, bytes.subspan(at, h.whole)));
    at += h.whole;
  }
}

}  // namespace

TEST(a_wide_match_reads_as_the_classic_one) {
  const Bytes wide = wide_level();
  net::MvState raw;  // what stopped a watcher: the wide form is no message a reader knows
  size_t at = 0;
  net::MvRecord h;
  bool read = true;
  for (; net::mv_record(std::span(wide).subspan(at), h) == net::MvSplit::ok; at += h.whole)
    read = net::mv_apply(raw, std::span(wide).subspan(at, h.whole)) && read;
  CHECK(!read);

  net::WideStream s;
  const Bytes plain = fed(wide, wide.size(), s);
  CHECK(s.on);
  CHECK(!s.broken);
  CHECK(s.levels == int64_t{1});
  net::MvState m;
  keep(m, plain, 3);  // up to the first frame
  CHECK(!m.broken);
  CHECK(!m.ext.has(net::ExtFamily::x2, net::kX2Wide));
  CHECK(m.ext.has(net::ExtFamily::x2, net::kX2Voice));
  CHECK(m.ents.size() == size_t{1});  // the one from 2048 up has no place in it
  CHECK(m.ents[0].number == 40);
  CHECK(m.ents[0].modelindex == 7);
  CHECK(m.ents[0].origin.y == 200.0f);
  const net::MvPlayer& p = m.players[0];
  CHECK(p.origin.x == 10.0f);
  CHECK(p.origin.z == 30.0f);
  CHECK(p.angles.y == 90.0f);
  CHECK(p.angles.x == -16.875f);
  CHECK(p.model == 2);
  CHECK(p.skin == 1);
  CHECK(p.weaponframe == 5);
  CHECK(!p.dead);

  net::MvState all;
  keep(all, plain);
  CHECK(all.ents.empty());
  CHECK(all.players[0].origin.x == 12.0f);
  CHECK(all.players[0].frame == all.frames);  // he stands still, and is still in the match
}

TEST(a_wide_stream_reads_the_same_in_any_pieces) {
  const Bytes wide = wide_level();
  net::WideStream whole, pieces;
  const Bytes a = fed(wide, wide.size(), whole), b = fed(wide, 7, pieces);
  CHECK(a == b);
  Bytes file = wide;
  net::wide_recording(file);
  CHECK(file == a);
}

TEST(a_classic_stream_passes_as_it_came) {
  Bytes classic;
  record(classic, 0, net::kMvRead, server_data(net::kX2Voice));
  record(classic, 13, net::kMvRead, Say{}.u8(86).u8(1));  // not ours to judge
  classic.push_back(4);                                   // cut short inside the next
  net::WideStream s;
  Bytes out = fed(classic, 5, s);
  CHECK(out.size() + s.held.size() == classic.size());
  Bytes file = classic;
  net::wide_recording(file);
  CHECK(file == classic);
}

TEST(a_wide_level_that_does_not_read_passes_as_it_came) {
  Bytes wide;
  record(wide, 0, net::kMvRead, server_data(net::kX2Wide));
  Bytes bad;
  record(bad, 13, net::kMvRead, Say{}.u8(86).u32(0).u16(40).u8(kMore).u8(kMore).u8(4).u16(0));
  net::WideStream s;
  Bytes out;
  net::wide_feed(s, wide, out);
  const size_t level = out.size();
  net::wide_feed(s, bad, out);
  CHECK(s.broken);
  CHECK(!s.why.empty());
  CHECK(Bytes(out.begin() + static_cast<std::ptrdiff_t>(level), out.end()) == bad);
}
