// A match's multi-view broadcast: the parts no game's records reach (tv.hpp).
//
// ge:summary A match's multi-view broadcast: the one-byte frame and the writing room
// ge:keywords tv multi-view same-frame scratch
// ge:skill gen3 net replay
// ge:test tests/gen3_tv_test.cpp
#include "gen3/tv.hpp"

#include <algorithm>

#include "gen3/tv_impl.hpp"

namespace ge::gen3 {

namespace tv_detail {

namespace {

// Room for the largest keyframe: every string at its longest never happens; a level's strings,
// its players and a full list of entities come to a tenth of this.
constexpr size_t kRoom = size_t{1} << 20;

}  // namespace

std::vector<uint8_t>& scratch() {
  thread_local std::vector<uint8_t> room(kRoom);
  return room;
}

void give_back(std::vector<uint8_t>& room, size_t used) {
  std::fill_n(room.begin(), std::min(room.size(), used + 8), uint8_t{0});
}

}  // namespace tv_detail

void tv_write_same(std::vector<uint8_t>& out) { out.push_back(uint8_t{tv_detail::kSame}); }

}  // namespace ge::gen3
