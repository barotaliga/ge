// WHAT IS KNOWN OF A LEVEL'S WAYS: the places a body can be and the legs between them, felt out one
// place at a time as searches come to them (way_look.hpp) and kept. One memory serves every player
// of one body on a level: nothing in it is one bot's.
//
// PLACES stand in columns `kWayCell` across, mostly at a column's middle; one may stand off it (in
// a gap the middle does not fit), so a column holds a list. A place is known again when it lies
// within `kWaySame` across and `kWaySameUp` in height (`kWaySameWet` in the water; a spot in the
// water he must hold to exactly, only within `kWaySameTight`).
//
// FORGETTING. Each place looked round from keeps the box of everything that was swept for it. When
// a thing moves, `watch` drops what was felt through where it was and where it is now, and nothing
// else: a leap 200 long over a lift goes, a floor beside a crate that never moves stays. A place
// whose own body the thing touched is gone, and its number is free for another. `revision` counts
// those times, so a search half done knows to begin again.
//
// Plain vectors, no hashing library: the columns are an open-addressed table keyed by the cell.
//
// ge:summary The way search's memory of a level: places in columns, their legs, forgetting
// ge:summary what moved
// ge:keywords way memory place leg gait column cell forget moved-thing watch revision shared
// ge:keywords way_memory way_place way_leg way_gait
// ge:skill shooterbots
// ge:test tests/shooterbots_way_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "shooterbots/way_level.hpp"

namespace ge::shooterbots {

inline constexpr float kWayCell = 16;
inline constexpr float kWaySame = 1.5f, kWaySameUp = 9, kWaySameWet = 13;
inline constexpr float kWaySameTight = 0.5f;

// How a leg is gone.
enum class WayGait : uint8_t {
  start,    // where he is
  walk,     // on his feet, stairs and slopes with it
  stoop,    // the same, stooped
  hop,      // a jump up onto what is beside him, or out of the water onto a bank
  leap,     // a jump on the run (or from standing) that lands further off, higher or lower
  fall,     // over an edge and down
  slide,    // down a floor too steep to stand on
  climb,    // up a ladder
  descend,  // down one
  swim,
  ride,  // taken by a carry
};
inline constexpr int kWayGaits = 11;
const char* way_gait_name(WayGait g);

// A place's marks.
inline constexpr uint16_t kWayLooked = 1;    // its legs are known
inline constexpr uint16_t kWaySteep = 2;     // no standing here
inline constexpr uint16_t kWayLow = 4;       // stooped only
inline constexpr uint16_t kWayWet = 8;       // swimming
inline constexpr uint16_t kWayBreath = 16;   // swimming with the head out
inline constexpr uint16_t kWayBurning = 32;  // feet in lava or slime
inline constexpr uint16_t kWayTight = 64;    // hardly room: the very spot, not beside it
inline constexpr uint16_t kWayBrink = 128;   // a deep or burning drop beside it
inline constexpr uint16_t kWayGone = 256;    // no place any more, its number free

struct WayPlace {
  Vec3f at;
  Vec3f lo, hi;       // the box of all that was swept from here
  int32_t first = 0;  // its legs in the memory's list
  int32_t legs = 0;
  int32_t beside = -1;  // the next place of the same column
  uint16_t marks = 0;

  [[nodiscard]] bool is(uint16_t mark) const { return (marks & mark) != 0; }
};

struct WayLeg {
  int32_t to = -1;
  WayGait gait = WayGait::walk;
  float seconds = 0;  // to go it, with what the risk of it is held to be worth
  float harm = 0;
  float speed = 0;  // a leap's, across, as he leaves the ground
  Vec3f corner;     // where a leg turns up or down: over the landing, at a ladder's rungs
  float into_x = 0, into_y = 0;  // a ladder's: toward its face
  int32_t thing = -1;            // the zone or the carry it goes through
  bool barred = false;           // that zone is a bar
};

class WayMemory {
 public:
  explicit WayMemory(const WayWalker& body) : body_(body) {}

  [[nodiscard]] const WayWalker& body() const { return body_; }
  void clear();

  // Holds what may move against the last time and forgets round each change. True: something was.
  bool watch(std::span<const WayThing> things);
  // Forgets all that was felt through the box.
  void forget(Vec3f lo, Vec3f hi);

  // The place at `at`, a new one if none is known there.
  int32_t settle(Vec3f at, uint16_t marks);
  // The next place of the column at (x, y) after `after` (-1: the first), or -1.
  [[nodiscard]] int32_t in_column(float x, float y, int32_t after = -1) const;
  void keep(int32_t place, std::span<const WayLeg> legs, uint16_t marks, Vec3f lo, Vec3f hi);

  // One leg more from a place already looked round from.
  void more(int32_t place, const WayLeg& leg);

  [[nodiscard]] const WayPlace& place(int32_t i) const { return places_[static_cast<size_t>(i)]; }
  [[nodiscard]] std::span<const WayLeg> legs(int32_t i) const {
    const WayPlace& p = place(i);
    return {legs_.data() + p.first, static_cast<size_t>(p.legs)};
  }
  [[nodiscard]] size_t size() const { return places_.size(); }  // the numbers in use and free
  [[nodiscard]] size_t known() const { return places_.size() - free_.size(); }
  [[nodiscard]] size_t leg_count() const { return legs_.size() - spare_; }
  [[nodiscard]] uint32_t revision() const { return revision_; }
  // How many times a place was looked round from: the search's work.
  [[nodiscard]] size_t looks() const { return looks_; }

 private:
  struct Column {
    int32_t x = 0, y = 0;
    int32_t first = -1;
    bool used = false;
  };
  [[nodiscard]] size_t slot(int32_t x, int32_t y) const;
  void grow();
  void unlink(int32_t place);
  void pack();

  WayWalker body_;
  std::vector<WayPlace> places_;
  std::vector<int32_t> free_;
  std::vector<WayLeg> legs_;
  size_t spare_ = 0;  // legs in the list that no place owns
  std::vector<Column> columns_;
  size_t columns_used_ = 0;
  std::vector<WayThing> things_;
  uint32_t revision_ = 0;
  size_t looks_ = 0;
};

// The column a coordinate falls in, and its middle.
int32_t way_cell(float v);
inline float way_middle(int32_t cell) { return (static_cast<float>(cell) + 0.5f) * kWayCell; }

}  // namespace ge::shooterbots
