// The way search's memory (way_memory.hpp): its columns, its list of legs, what a moved thing
// takes.
//
// ge:summary Places kept in a table of columns, legs in one list, dropped by the box they
// ge:summary were felt in
// ge:keywords way memory column table forget watch pack legs places
// ge:skill shooterbots
// ge:test tests/shooterbots_way_test.cpp
#include "shooterbots/way_memory.hpp"

#include <algorithm>
#include <cmath>

namespace ge::shooterbots {

namespace {

// How far a place's sweeps go across at the most: a column further off than this from a moved thing
// holds nothing that was felt through it (a leap's flight and his own half width, with room over).
constexpr float kFarthest = 640;

bool apart(Vec3f alo, Vec3f ahi, Vec3f blo, Vec3f bhi) {
  return ahi.x < blo.x || bhi.x < alo.x || ahi.y < blo.y || bhi.y < alo.y || ahi.z < blo.z ||
         bhi.z < alo.z;
}

}  // namespace

const char* way_gait_name(WayGait g) {
  static const char* const names[kWayGaits] = {"start", "walk",  "stoop",   "hop",  "leap", "fall",
                                               "slide", "climb", "descend", "swim", "ride"};
  return names[static_cast<size_t>(g)];
}

int32_t way_cell(float v) { return static_cast<int32_t>(std::floor(v / kWayCell)); }

void WayMemory::clear() {
  places_.clear();
  free_.clear();
  legs_.clear();
  columns_.clear();
  things_.clear();
  spare_ = columns_used_ = looks_ = 0;
  revision_++;
}

size_t WayMemory::slot(int32_t x, int32_t y) const {
  const uint32_t mixed =
      static_cast<uint32_t>(x) * 0x9E3779B1u ^ (static_cast<uint32_t>(y) * 0x85EBCA77u);
  const size_t mask = columns_.size() - 1;
  size_t i = (mixed ^ (mixed >> 15)) & mask;
  while (columns_[i].used && (columns_[i].x != x || columns_[i].y != y)) i = (i + 1) & mask;
  return i;
}

void WayMemory::grow() {
  std::vector<Column> old = std::move(columns_);
  columns_.assign(old.empty() ? 1024 : old.size() * 2, {});
  columns_used_ = 0;
  for (const Column& c : old) {
    if (!c.used || c.first < 0) continue;  // a column that lost every place is let go here
    columns_[slot(c.x, c.y)] = c;
    columns_used_++;
  }
}

int32_t WayMemory::in_column(float x, float y, int32_t after) const {
  if (after >= 0) return place(after).beside;
  if (columns_.empty()) return -1;
  const Column& c = columns_[slot(way_cell(x), way_cell(y))];
  return c.used ? c.first : -1;
}

int32_t WayMemory::settle(Vec3f at, uint16_t marks) {
  const bool wet = (marks & kWayWet) != 0;
  const bool exact = wet && (marks & kWayTight) != 0;
  const float up = exact ? kWaySameTight : wet ? kWaySameWet : kWaySameUp;
  const float off = exact ? kWaySameTight : kWaySame;
  for (int32_t i = in_column(at.x, at.y); i >= 0; i = place(i).beside) {
    const WayPlace& p = place(i);
    if (std::fabs(p.at.x - at.x) > off || std::fabs(p.at.y - at.y) > off ||
        std::fabs(p.at.z - at.z) > up || p.is(kWayWet) != wet)
      continue;
    if (exact) places_[static_cast<size_t>(i)].marks |= kWayTight;
    return i;
  }
  if (columns_used_ * 2 >= columns_.size()) grow();
  int32_t i = static_cast<int32_t>(places_.size());
  if (free_.empty()) {
    places_.emplace_back();
  } else {
    i = free_.back();
    free_.pop_back();
  }
  Column& c = columns_[slot(way_cell(at.x), way_cell(at.y))];
  if (!c.used) {
    c = {way_cell(at.x), way_cell(at.y), -1, true};
    columns_used_++;
  }
  WayPlace p;
  p.at = at;
  p.lo = at + body_.mins;
  p.hi = at + body_.maxs;
  p.marks = marks;
  p.beside = c.first;
  c.first = i;
  places_[static_cast<size_t>(i)] = p;
  return i;
}

void WayMemory::keep(int32_t place, std::span<const WayLeg> legs, uint16_t marks, Vec3f lo,
                     Vec3f hi) {
  WayPlace& p = places_[static_cast<size_t>(place)];
  spare_ += static_cast<size_t>(p.legs);
  p.first = static_cast<int32_t>(legs_.size());
  p.legs = static_cast<int32_t>(legs.size());
  legs_.insert(legs_.end(), legs.begin(), legs.end());
  p.marks |= static_cast<uint16_t>(marks | kWayLooked);
  p.lo = lo;
  p.hi = hi;
  looks_++;
}

void WayMemory::more(int32_t place, const WayLeg& leg) {
  WayPlace& p = places_[static_cast<size_t>(place)];
  const auto from = static_cast<size_t>(p.first);
  spare_ += static_cast<size_t>(p.legs);
  p.first = static_cast<int32_t>(legs_.size());
  for (size_t i = 0; i < static_cast<size_t>(p.legs); i++) legs_.push_back(WayLeg(legs_[from + i]));
  legs_.push_back(leg);
  p.legs++;
}

void WayMemory::unlink(int32_t place) {
  WayPlace& p = places_[static_cast<size_t>(place)];
  int32_t* link = &columns_[slot(way_cell(p.at.x), way_cell(p.at.y))].first;
  while (*link != place) link = &places_[static_cast<size_t>(*link)].beside;
  *link = p.beside;
  p.beside = -1;
  p.marks = kWayGone;
  free_.push_back(place);
}

void WayMemory::pack() {
  std::vector<WayLeg> kept;
  kept.reserve(legs_.size() - spare_);
  for (WayPlace& p : places_) {
    const auto from = legs_.begin() + p.first;
    p.first = static_cast<int32_t>(kept.size());
    kept.insert(kept.end(), from, from + p.legs);
  }
  legs_ = std::move(kept);
  spare_ = 0;
}

void WayMemory::forget(Vec3f lo, Vec3f hi) {
  revision_++;
  if (columns_.empty()) return;
  const Vec3f skin{1, 1, 2};  // what stands on a thing stands 1/32 over it
  // A leg ends at the place it was settled to, a little off where it was felt to: whoever has a leg
  // to a place that goes is asked anew.
  const Vec3f near{kWaySame, kWaySame, kWaySameWet};
  lo = lo - skin;
  hi = hi + skin;
  std::vector<int32_t> gone;
  const auto drop = [&](int32_t i) {
    WayPlace& p = places_[static_cast<size_t>(i)];
    if (p.is(kWayGone) || apart(p.lo, p.hi, lo - near, hi + near)) return;
    if (p.is(kWayLooked)) {
      spare_ += static_cast<size_t>(p.legs);
      p.legs = 0;
      p.marks = static_cast<uint16_t>(p.marks & ~(kWayLooked | kWayBrink));
    }
    if (!apart(p.at + body_.mins, p.at + body_.maxs, lo, hi)) gone.push_back(i);
  };
  const int32_t x0 = way_cell(lo.x - kFarthest), x1 = way_cell(hi.x + kFarthest);
  const int32_t y0 = way_cell(lo.y - kFarthest), y1 = way_cell(hi.y + kFarthest);
  const double cells = (static_cast<double>(x1) - x0 + 1) * (static_cast<double>(y1) - y0 + 1);
  if (cells < static_cast<double>(places_.size())) {
    for (int32_t y = y0; y <= y1; y++)
      for (int32_t x = x0; x <= x1; x++)
        for (int32_t i = in_column(way_middle(x), way_middle(y)); i >= 0; i = place(i).beside)
          drop(i);
  } else {
    for (size_t i = 0; i < places_.size(); i++) drop(static_cast<int32_t>(i));
  }
  for (const int32_t i : gone) unlink(i);
  if (spare_ > legs_.size() / 2 && spare_ > 4096) pack();
}

bool WayMemory::watch(std::span<const WayThing> things) {
  bool changed = false;
  const auto by_id = [](const WayThing& a, const WayThing& b) { return a.id < b.id; };
  std::vector<WayThing> now(things.begin(), things.end());
  std::sort(now.begin(), now.end(), by_id);
  const auto felt = [&](const WayThing& t) {
    if (!places_.empty()) forget(t.lo, t.hi);
    changed = true;
  };
  size_t a = 0, b = 0;
  while (a < things_.size() || b < now.size()) {
    if (b == now.size() || (a < things_.size() && things_[a].id < now[b].id)) {
      felt(things_[a++]);  // it is gone
    } else if (a == things_.size() || now[b].id < things_[a].id) {
      felt(now[b++]);  // it is new
    } else {
      const WayThing& was = things_[a++];
      const WayThing& is = now[b++];
      if (was == is) continue;
      felt(was);
      if (!(was.lo == is.lo) || !(was.hi == is.hi)) felt(is);
    }
  }
  things_ = std::move(now);
  return changed;
}

}  // namespace ge::shooterbots
