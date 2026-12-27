// The doors laid over the lamps' squares of ways (render/relight_door_ways.hpp).
//
// ge:summary Defines reset_door_ways and stage_door_ways: a door's cone marked round each lamp
// ge:keywords relight door shadow direction-map cell cone cull cache moved-door
// ge:skill render
// ge:test tests/render_relight_door_ways_test.cpp
#include "render/relight_door_ways.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "render/relight.hpp"

namespace ge::render {
namespace {

using Box = RelightDoorWays::Box;

// How far `at` is from the box, squared; 0 inside.
template <class B, class T>
double off_door(const B& d, const T at[3]) {
  double sum = 0;
  for (int k = 0; k < 3; k++) {
    const double off = std::max({double{d.low[k]} - at[k], double{at[k]} - double{d.high[k]}, 0.0});
    sum += off * off;
  }
  return sum;
}

bool in_reach(const bake::Light& l, double off) {
  return off > 0 && (l.reach <= 0 || off < l.reach * l.reach);
}

// The cone out of `from` that holds the whole box: its axis (unit) and the tangent of its half
// angle. False: the box is so near that it stands nearly all round.
bool box_cone(const Box& b, const double from[3], double axis[3], double& tangent) {
  std::array<std::array<double, 3>, 8> way{};
  double sum[3] = {0, 0, 0};
  for (size_t c = 0; c < 8; c++) {
    double length = 0;
    for (size_t k = 0; k < 3; k++) {
      way[c][k] = ((c >> k & 1) != 0 ? double{b.high[k]} : double{b.low[k]}) - from[k];
      length += way[c][k] * way[c][k];
    }
    length = std::sqrt(length);
    if (length < 1e-6) return false;
    for (size_t k = 0; k < 3; k++) sum[k] += way[c][k] /= length;
  }
  const double unit = std::sqrt(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]);
  if (unit < 1e-3) return false;
  for (int k = 0; k < 3; k++) axis[k] = sum[k] / unit;
  double least = 1;
  for (const auto& w : way)
    least = std::min(least, w[0] * axis[0] + w[1] * axis[1] + w[2] * axis[2]);
  if (least < 0.1) return false;
  tangent = std::sqrt(std::max(1 - least * least, 0.0)) / least;
  return true;
}

// Lamp `l`'s square worked out into `cells`. Whether any door is on it.
bool lay_doors(const RelightDoorWays& w, const bake::Light& l, uint32_t* cells) {
  std::fill_n(cells, kRelightDoorWords, 0u);
  if (l.kind == bake::LightKind::sun) return false;
  std::vector<std::pair<double, uint32_t>> near;
  for (size_t d = 0; d < w.doors.size(); d++) {
    if (!w.doors[d].here) continue;
    const double off = off_door(w.doors[d], l.pos);
    if (in_reach(l, off)) near.emplace_back(off, static_cast<uint32_t>(d));
  }
  std::sort(near.begin(), near.end());
  std::array<uint32_t, kRelightWays> marked{};
  std::array<uint8_t, kRelightWays> named{};
  for (const auto& [off, door] : near) {
    double axis[3], tangent = 0;
    if (box_cone(w.doors[door], l.pos, axis, tangent)) {
      marked.fill(0);
      mark_relight_ways(marked, axis, tangent, 1);
    } else {
      marked.fill(1);
    }
    for (uint32_t c = 0; c < kRelightWays; c++) {
      if (marked[c] == 0 || named[c] == kRelightDoorsAWay) continue;
      cells[c * (kRelightDoorsAWay / 4) + named[c] / 4] |= (door + 1) << (named[c] % 4 * 8);
      named[c]++;
    }
  }
  return !near.empty();
}

// The frame's doors given their numbers. `moved`: each box a door left or came to.
void number_doors(RelightDoorWays& w, std::span<const RelightDoor> doors, std::vector<Box>& moved) {
  std::vector<uint8_t> stays(w.doors.size(), 0);
  std::vector<const RelightDoor*> fresh;
  for (const RelightDoor& d : doors) {
    size_t at = 0;
    while (at < w.doors.size() &&
           (!w.doors[at].here || stays[at] != 0 || std::memcmp(w.doors[at].low, d.low, 12) != 0 ||
            std::memcmp(w.doors[at].high, d.high, 12) != 0))
      at++;
    if (at < w.doors.size())
      stays[at] = 1;
    else
      fresh.push_back(&d);
  }
  for (size_t at = 0; at < w.doors.size(); at++) {
    if (!w.doors[at].here || stays[at] != 0) continue;
    moved.push_back(w.doors[at]);
    w.doors[at].here = false;
  }
  size_t at = 0;
  for (const RelightDoor* d : fresh) {
    while (w.doors[at].here) at++;
    std::copy_n(d->low, 3, w.doors[at].low);
    std::copy_n(d->high, 3, w.doors[at].high);
    w.doors[at].here = true;
    moved.push_back(w.doors[at]);
  }
}

}  // namespace

void reset_door_ways(RelightDoorWays& w, size_t lamps) {
  w.doors.assign(kRelightDoors, {});
  w.cells.assign(lamps * kRelightDoorWords, 0);
  w.shaded.assign(lamps, 0);
  w.fresh.clear();
}

void stage_door_ways(RelightDoorWays& w, std::span<const bake::Light* const> lamps, size_t moving,
                     std::span<const RelightDoor> doors, const float* eye) {
  w.fresh.clear();
  std::vector<RelightDoor> nearest;
  if (doors.size() > kRelightDoors) {
    nearest.assign(doors.begin(), doors.end());
    if (eye != nullptr)
      std::stable_sort(nearest.begin(), nearest.end(),
                       [&](const RelightDoor& a, const RelightDoor& b) {
                         return off_door(a, eye) < off_door(b, eye);
                       });
    doors = std::span<const RelightDoor>(nearest).first(kRelightDoors);
  }
  std::vector<Box> moved;
  number_doors(w, doors, moved);
  const size_t count = std::min(lamps.size(), w.shaded.size());
  for (size_t i = 0; i < count; i++) {
    const bake::Light* l = lamps[i];
    if (l == nullptr) {
      w.shaded[i] = 0;
      continue;
    }
    // A guest starts from nothing each frame; without a door about there is nothing to do.
    const bool again =
        i >= moving ? !doors.empty() : std::any_of(moved.begin(), moved.end(), [&](const Box& b) {
          return in_reach(*l, off_door(b, l->pos));
        });
    if (i >= moving) w.shaded[i] = 0;
    if (!again) continue;
    w.shaded[i] = lay_doors(w, *l, &w.cells[i * kRelightDoorWords]) ? 1 : 0;
    if (w.shaded[i] == 0) continue;  // nobody will ask
    const auto at = static_cast<uint32_t>(i);
    if (!w.fresh.empty() && w.fresh.back().first + w.fresh.back().second == at)
      w.fresh.back().second++;
    else
      w.fresh.emplace_back(at, 1u);
  }
}

}  // namespace ge::render
