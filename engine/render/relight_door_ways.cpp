// The doors laid over the lamps' squares of ways (render/relight_door_ways.hpp).
//
// ge:summary Defines reset_door_ways and stage_door_ways: a door's cone marked round each lamp
// ge:keywords relight door shadow direction-map cell cone cull cache moved-door lit-tiles
// ge:skill render
// ge:test tests/render_relight_door_ways_test.cpp
#include "render/relight_door_ways.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "core/parallel.hpp"
#include "relight/field.hpp"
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

// Whether box `b` stands between the lamp at `from` and any of the rounds it lights.
bool stands_before(const Box& b, const double from[3], std::span<const RelightRoundLit> lit) {
  float middle[3], half[3], about = 0;
  for (int k = 0; k < 3; k++) {
    half[k] = (b.high[k] - b.low[k]) * 0.5f;
    middle[k] = b.low[k] + half[k] - static_cast<float>(from[k]);  // from the lamp
    about += half[k] * half[k];
  }
  about = std::sqrt(about);
  const float off = middle[0] * middle[0] + middle[1] * middle[1] + middle[2] * middle[2];
  for (const RelightRoundLit& t : lit) {
    const float way[3] = {t[0] - static_cast<float>(from[0]), t[1] - static_cast<float>(from[1]),
                          t[2] - static_cast<float>(from[2])};
    // Most pass far beside it: the way against the round about the box, both grown by the tile's.
    const float along = way[0] * middle[0] + way[1] * middle[1] + way[2] * middle[2];
    const float long2 = way[0] * way[0] + way[1] * way[1] + way[2] * way[2];
    const float room = about + t[3];
    if (off * long2 - along * along > room * room * long2) continue;
    float in = 0, out = 1;
    for (int k = 0; k < 3; k++) {
      const float w = std::fabs(way[k]) < 1e-5f ? 1e-5f : way[k];
      const float p = (middle[k] - half[k] - t[3]) / w, q = (middle[k] + half[k] + t[3]) / w;
      in = std::max(in, std::min(p, q));
      out = std::min(out, std::max(p, q));
    }
    if (out > in) return true;
  }
  return false;
}

// Lamp `l`'s square worked out into `cells` from the doors it `sees`.
void lay_doors(const RelightDoorWays& w, const bake::Light& l, const uint8_t* sees,
               uint32_t* cells) {
  std::fill_n(cells, kRelightDoorWords, 0u);
  std::vector<std::pair<double, uint32_t>> near;
  for (size_t d = 0; d < w.doors.size(); d++)
    if (sees[d] != 0) near.emplace_back(off_door(w.doors[d], l.pos), static_cast<uint32_t>(d));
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
}

// The frame's doors given their numbers. The numbers whose box is not what it was.
std::vector<uint32_t> number_doors(RelightDoorWays& w, std::span<const RelightDoor> doors) {
  std::vector<uint8_t> stays(w.doors.size(), 0), turned(w.doors.size(), 0);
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
    turned[at] = 1;
    w.doors[at].here = false;
  }
  size_t at = 0;
  for (const RelightDoor* d : fresh) {
    while (w.doors[at].here) at++;
    std::copy_n(d->low, 3, w.doors[at].low);
    std::copy_n(d->high, 3, w.doors[at].high);
    w.doors[at].here = true;
    turned[at] = 1;
  }
  std::vector<uint32_t> out;
  for (uint32_t d = 0; d < turned.size(); d++)
    if (turned[d] != 0) out.push_back(d);
  return out;
}

}  // namespace

void reset_door_ways(RelightDoorWays& w, size_t lamps, const relight::Field* field) {
  w.doors.assign(kRelightDoors, {});
  w.cells.assign(lamps * kRelightDoorWords, 0);
  w.sees.assign(lamps * kRelightDoors, 0);
  w.shaded.assign(lamps, 0);
  w.fresh.clear();
  w.lit.clear();
  w.lit_first.assign(lamps + 1, 0);
  if (field == nullptr) return;
  const auto each = [&](auto&& tell) {
    for (const relight::Tile& t : field->tiles)
      for (size_t k = 0; k < t.named; k++)
        if (t.lamps[k] < lamps) tell(t.lamps[k], t);
  };
  each([&](size_t lamp, const relight::Tile&) { w.lit_first[lamp + 1]++; });
  for (size_t i = 0; i < lamps; i++) w.lit_first[i + 1] += w.lit_first[i];
  w.lit.resize(w.lit_first[lamps]);
  std::vector<uint32_t> at = w.lit_first;
  each([&](size_t lamp, const relight::Tile& t) {
    w.lit[at[lamp]++] = {t.centre[0], t.centre[1], t.centre[2], t.radius};
  });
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
  const std::vector<uint32_t> turned = number_doors(w, doors);
  const size_t count = std::min(lamps.size(), w.shaded.size());
  if (turned.empty() && doors.empty()) {
    std::fill(w.shaded.begin() + static_cast<std::ptrdiff_t>(std::min(moving, count)),
              w.shaded.end(), uint8_t{0});
    return;
  }
  std::vector<uint8_t> laid(count, 0);
  const auto look = [&](size_t i) {
    const bake::Light* l = lamps[i];
    uint8_t* sees = &w.sees[i * kRelightDoors];
    if (l == nullptr || l->kind == bake::LightKind::sun) {
      w.shaded[i] = 0;
      return;
    }
    if (i >= moving) {  // a guest starts from nothing each frame
      for (size_t d = 0; d < w.doors.size(); d++)
        sees[d] = w.doors[d].here && in_reach(*l, off_door(w.doors[d], l->pos)) ? 1 : 0;
      laid[i] = 1;
    } else {
      const auto lit = std::span<const RelightRoundLit>(w.lit).subspan(
          w.lit_first[i], w.lit_first[i + 1] - w.lit_first[i]);
      for (const uint32_t d : turned) {
        const Box& b = w.doors[d];
        const bool now =
            b.here && in_reach(*l, off_door(b, l->pos)) && stands_before(b, l->pos, lit);
        if (now || sees[d] != 0) laid[i] = 1;
        sees[d] = now ? 1 : 0;
      }
    }
    if (laid[i] == 0) return;
    w.shaded[i] = std::any_of(sees, sees + kRelightDoors, [](uint8_t x) { return x != 0; }) ? 1 : 0;
    if (w.shaded[i] != 0)
      lay_doors(w, *l, sees, &w.cells[i * kRelightDoorWords]);
    else
      laid[i] = 0;  // nobody will ask
  };
  // A map's first frame looks at every door from every lamp; after it, the few that move.
  constexpr size_t kMany = 8;
  core::parallel_bands(count, turned.size() > kMany ? core::default_workers() : 1,
                       [&](size_t low, size_t high) {
                         for (size_t i = low; i < high; i++) look(i);
                       });
  for (size_t i = 0; i < count; i++) {
    if (laid[i] == 0) continue;
    const auto at = static_cast<uint32_t>(i);
    if (!w.fresh.empty() && w.fresh.back().first + w.fresh.back().second == at)
      w.fresh.back().second++;
    else
      w.fresh.emplace_back(at, 1u);
  }
}

}  // namespace ge::render
