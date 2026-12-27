// engine/render/relight_door_ways: whatever door stands between a lamp and a place is named in the
// place's cell, few others are, and only what a door's move can change is worked out again.
//
// ge:summary Tests for the doors' ways from a lamp: none in the way unnamed, few beside, cached
// ge:keywords test render relight door shadow direction-map cell cache
// ge:skill render
// ge:test tests/render_relight_door_ways_test.cpp
#include "render/relight_door_ways.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "core/prng.hpp"
#include "relight/field.hpp"
#include "render/relight.hpp"

namespace r = ge::render;
namespace bake = ge::bake;

namespace {

// Whether the way from `from` to `at` goes through the box: the shader's own test.
bool stands_between(const r::RelightDoorWays::Box& b, const double from[3], const double at[3]) {
  double in = 0, out = 1;
  for (int k = 0; k < 3; k++) {
    double way = from[k] - at[k];
    if (std::fabs(way) < 1e-5) way = 1e-5;
    const double p = (double{b.low[k]} - at[k]) / way, q = (double{b.high[k]} - at[k]) / way;
    in = std::max(in, std::min(p, q));
    out = std::min(out, std::max(p, q));
  }
  return out > in;
}

// The doors lamp `lamp`'s square names toward `at`, as relight.wgsl reads them.
std::vector<uint32_t> named(const r::RelightDoorWays& w, size_t lamp, const double from[3],
                            const double at[3]) {
  std::vector<uint32_t> out;
  if (w.shaded[lamp] == 0) return out;
  const float way[3] = {static_cast<float>(at[0] - from[0]), static_cast<float>(at[1] - from[1]),
                        static_cast<float>(at[2] - from[2])};
  const size_t first = lamp * r::kRelightDoorWords + size_t{r::relight_way(way)} * 2;
  for (size_t i = 0; i < r::kRelightDoorsAWay; i++) {
    const uint32_t door = w.cells[first + i / 4] >> (i % 4 * 8) & 255u;
    if (door == 0) break;
    out.push_back(door - 1);
  }
  return out;
}

struct Level {
  std::vector<bake::Light> lamps;
  std::vector<const bake::Light*> places;
  std::vector<r::RelightDoor> doors;
};

// Two floors of rooms on a square, doors in their walls, lamps strewn about.
Level level(size_t lamps, size_t doors) {
  Level l;
  ge::core::Rng rng = ge::core::make_rng(11);
  const auto in = [&](double low, double high) { return low + (high - low) * ge::core::next(rng); };
  for (size_t i = 0; i < lamps; i++) {
    bake::Light& b = l.lamps.emplace_back();
    b.pos[0] = in(0, 80), b.pos[1] = in(0, 7), b.pos[2] = in(0, 80);
    b.reach = in(29, 103);
  }
  for (const bake::Light& b : l.lamps) l.places.push_back(&b);
  for (size_t i = 0; i < doors; i++) {
    r::RelightDoor& d = l.doors.emplace_back();
    const bool across = i % 2 == 0;
    const double size[3] = {across ? 1.4 : 0.1, 2.4, across ? 0.1 : 1.4};
    const double low[3] = {in(0, 78), i % 3 == 0 ? 3.5 : 0.0, in(0, 78)};
    for (int k = 0; k < 3; k++) {
      d.low[k] = static_cast<float>(low[k]);
      d.high[k] = static_cast<float>(low[k] + size[k]);
    }
  }
  return l;
}

size_t worked_out(const r::RelightDoorWays& w) {
  size_t n = 0;
  for (const auto& run : w.fresh) n += run.second;
  return n;
}

// Each lamp lights what lies within `reach` m of it, a tile a metre.
ge::relight::Field lit_round(const Level& l, double reach) {
  ge::relight::Field f;
  const auto wide = static_cast<int>(reach);
  for (size_t i = 0; i < l.lamps.size(); i++)
    for (int x = -wide; x <= wide; x++)
      for (int z = -wide; z <= wide; z++) {
        ge::relight::Tile t{};
        t.named = 1;
        t.lamps[0] = static_cast<uint16_t>(i);
        t.centre[0] = static_cast<float>(l.lamps[i].pos[0] + x);
        t.centre[1] = l.lamps[i].pos[1] < 3.5 ? 0.0f : 3.5f;
        t.centre[2] = static_cast<float>(l.lamps[i].pos[2] + z);
        t.radius = 0.7f;
        f.tiles.push_back(t);
      }
  return f;
}

// Ways out of each lamp to a place of `at`'s: how many doors its cells name, and how many doors
// that stand in the way and in the lamp's reach they leave out.
struct Asked {
  size_t ways = 0, named = 0, stood = 0, missed = 0;
};
template <class At>
Asked ask(const Level& l, const r::RelightDoorWays& w, int ways, At&& place) {
  Asked out;
  for (size_t i = 0; i < l.lamps.size(); i++) {
    const bake::Light& b = l.lamps[i];
    for (int n = 0; n < ways; n++) {
      double at[3];
      place(b, n, at);
      const auto names = named(w, i, b.pos, at);
      out.ways++;
      out.named += names.size();
      for (size_t d = 0; d < w.doors.size(); d++) {
        if (!w.doors[d].here || !stands_between(w.doors[d], b.pos, at)) continue;
        double off = 0;
        for (int k = 0; k < 3; k++) {
          const double o = std::max(
              {double{w.doors[d].low[k]} - b.pos[k], b.pos[k] - double{w.doors[d].high[k]}, 0.0});
          off += o * o;
        }
        if (off <= 0 || off >= b.reach * b.reach) continue;
        out.stood++;
        out.missed += std::find(names.begin(), names.end(), d) == names.end() ? 1 : 0;
      }
    }
  }
  return out;
}

}  // namespace

// Lamps that move ask every door in reach: each one in the way is named, wherever the way ends.
TEST(a_door_in_the_way_is_named_that_way) {
  const Level l = level(60, 16);
  r::RelightDoorWays w;
  r::reset_door_ways(w, l.lamps.size(), nullptr);
  r::stage_door_ways(w, l.places, 0, l.doors, nullptr);
  ge::core::Rng rng = ge::core::make_rng(5);
  const Asked a = ask(l, w, 400, [&](const bake::Light& b, int n, double at[3]) {
    // Half of them past a door, or few ways meet one.
    const auto door = static_cast<size_t>(ge::core::next(rng) * 15.99);
    for (int k = 0; k < 3; k++) {
      const double any = ge::core::next(rng) * (k == 1 ? 7 : 80);
      at[k] = n % 2 == 0 ? b.pos[k] + (double{l.doors[door].low[k]} + 0.04 - b.pos[k]) * 1.1 : any;
    }
  });
  CHECK(a.stood > 1000);
  CHECK_MSG(a.missed == 0, std::to_string(a.missed) + " of " + std::to_string(a.stood) +
                               " doors in the way are not named");
}

// A still lamp on a map of many doors: none before what it lights is left out, however many more
// its reach goes to, and most ways are told of none.
TEST(a_still_lamp_names_the_doors_before_what_it_lights) {
  const Level l = level(60, 83);
  const ge::relight::Field f = lit_round(l, 8);
  r::RelightDoorWays w;
  r::reset_door_ways(w, l.lamps.size(), &f);
  r::stage_door_ways(w, l.places, l.lamps.size(), l.doors, nullptr);
  ge::core::Rng rng = ge::core::make_rng(6);
  const Asked a = ask(l, w, 400, [&](const bake::Light& b, int, double at[3]) {
    at[0] = b.pos[0] + ge::core::next(rng) * 16 - 8;
    at[1] = b.pos[1] < 3.5 ? 0 : 3.5;
    at[2] = b.pos[2] + ge::core::next(rng) * 16 - 8;
  });
  CHECK(a.stood > 200);
  CHECK_MSG(a.missed == 0, std::to_string(a.missed) + " of " + std::to_string(a.stood) +
                               " doors in the way are not named");
  CHECK_MSG(a.named * 3 < a.ways,
            std::to_string(a.named) + " doors named in " + std::to_string(a.ways) + " ways");
}

TEST(a_door_that_moves_is_all_that_is_worked_out_again) {
  Level l = level(60, 40);
  const ge::relight::Field f = lit_round(l, 12);
  r::RelightDoorWays w;
  r::reset_door_ways(w, l.lamps.size(), &f);
  const auto stage = [&] {
    r::stage_door_ways(w, l.places, l.lamps.size(), l.doors, nullptr);
    return worked_out(w);
  };
  CHECK(stage() > 30);
  CHECK(stage() == 0);
  std::reverse(l.doors.begin(), l.doors.end());  // the same doors in another order
  CHECK(stage() == 0);
  l.doors[7].low[0] += 0.3f;
  l.doors[7].high[0] += 0.3f;
  const size_t moved = stage();
  CHECK_MSG(moved > 0 && moved < 20, std::to_string(moved) + " lamps worked out for one door");
  // What is kept is what a fresh start would come to: the doors named by their boxes.
  r::RelightDoorWays fresh;
  r::reset_door_ways(fresh, l.lamps.size(), &f);
  r::stage_door_ways(fresh, l.places, l.lamps.size(), l.doors, nullptr);
  CHECK(w.shaded == fresh.shaded);
  const auto boxes = [](const r::RelightDoorWays& of, size_t lamp, size_t cell) {
    std::vector<float> out;
    for (size_t i = 0; i < r::kRelightDoorsAWay && of.shaded[lamp] != 0; i++) {
      const uint32_t door =
          of.cells[lamp * r::kRelightDoorWords + cell * 2 + i / 4] >> (i % 4 * 8) & 255u;
      if (door == 0) break;
      out.insert(out.end(), of.doors[door - 1].low, of.doors[door - 1].low + 3);
    }
    return out;
  };
  size_t differ = 0;
  for (size_t i = 0; i < l.lamps.size(); i++)
    for (size_t c = 0; c < r::kRelightWays; c++) differ += boxes(w, i, c) != boxes(fresh, i, c);
  CHECK_MSG(differ == 0, std::to_string(differ) + " cells differ");
  l.doors.clear();
  stage();
  CHECK(std::count(w.shaded.begin(), w.shaded.end(), 1) == 0);
}

TEST(a_door_too_many_is_the_farthest) {
  Level l = level(1, 300);
  const float eye[3] = {0, 0, 0};
  r::RelightDoorWays w;
  r::reset_door_ways(w, 1, nullptr);
  r::stage_door_ways(w, l.places, 1, l.doors, eye);
  CHECK(std::all_of(w.doors.begin(), w.doors.end(), [](const auto& d) { return d.here; }));
  float farthest = 0;
  for (const auto& d : w.doors) farthest = std::max(farthest, d.low[0] + d.low[2]);
  float out = 0;
  for (const auto& d : l.doors) out = std::max(out, d.low[0] + d.low[2]);
  CHECK(farthest < out);
}
