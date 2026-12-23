// A bolt's crooked line laid: equal lengths, bends off one number, the width by strength and by the
// eye's distance, and the forks of one that fades.
//
// ge:summary A lightning bolt's crooked line: bends, writhing, taper, width by distance, forks
// ge:keywords particles lightning tesla seeking-bolt bolt_line fork bend writhe taper width
// ge:skill render
// ge:test tests/particles_seeking_bolt_test.cpp
#include "particles/bolt_line.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/prng.hpp"
#include "particles/bolt_math.hpp"

namespace ge::particles {

namespace {

namespace libm = core::libm;
using namespace bolt_math;

struct Taper {
  float from, to;  // the strength at its ends
};

float width_at(const BoltLook& look, Vec p, float strength, const double eye[3]) {
  double w = look.width * (look.width_faded + (1 - look.width_faded) * strength);
  if (look.width_far > 0) w *= 0.5 + 0.5 * length(p - vec(eye)) / look.width_far;
  if (look.width_far > 0) w = std::min(w, 2.0 * look.width);
  return static_cast<float>(std::max(w, std::min<double>(look.width_least, look.width)));
}

// One crooked line; returns its place among the strands.
size_t lay_line(const BoltLook& look, Vec from, Vec to, Taper taper, core::Rng& r, double age_s,
                const double eye[3], bool fork, BoltDrawn& out) {
  const Vec way = to - from;
  const double whole = length(way);
  const int most = std::clamp(static_cast<int>(look.lengths), 1, kMaxBends);
  int cuts = most;
  if (look.length_least > 0)
    cuts = std::clamp(static_cast<int>(std::ceil(whole / look.length_least)), 1, most);
  const Vec axis = unit(way, {0, 0, 1});
  const Across a = across(axis);
  BoltStrand strand{static_cast<uint32_t>(out.points.size()), 0, fork};
  for (int i = 0; i <= cuts; ++i) {
    const double share = static_cast<double>(i) / cuts;
    Vec p = i == cuts ? to : from + way * share;
    // Three dice a point, ends too: a bolt that grows by a length keeps the bends it had.
    const double turn = core::range(r, 0, kTurn), push = core::range(r, 0.866, 1.732);
    const double spin = either_way(r, look.writhe);
    if (i > 0 && i < cuts) {
      const double kick = 1 - share < look.calm ? look.kick_end : look.kick;
      const double off = push * std::min<double>(look.kick_most, kick * whole / cuts);
      const double now = turn + spin * age_s;
      p = p + (a.side * libm::cos(now) + a.up * libm::sin(now)) * off;
    }
    BoltPoint point{};
    put(point.at, p);
    point.strength = taper.from + (taper.to - taper.from) * static_cast<float>(share);
    point.width = width_at(look, p, point.strength, eye);
    if (i > 0) {
      const BoltPoint& last = out.points.back();
      const double mean = 0.5 * (last.width + point.width);
      point.along =
          last.along + static_cast<float>(length(p - vec(last.at)) / std::max(mean, 1e-6));
    }
    out.points.push_back(point);
  }
  strand.count = static_cast<uint32_t>(cuts + 1);
  out.strands.push_back(strand);
  return out.strands.size() - 1;
}

}  // namespace

void draw_bolt(const BoltLook& look, const double from[3], const double to[3], bool struck,
               uint32_t dice, double age_s, const double eye[3], BoltDrawn& out) {
  core::Rng r = core::make_rng(dice);
  const Vec end = vec(to);
  const size_t main =
      lay_line(look, vec(from), end, {1, struck ? 1.0f : 0.0f}, r, age_s, eye, false, out);
  if (struck) return;
  const BoltStrand trunk = out.strands[main];
  int forks = static_cast<int>(look.forks);
  for (uint32_t i = 1; i + 1 < trunk.count && forks > 0; ++i) {
    const double share = static_cast<double>(i) / (trunk.count - 1);
    if (share < look.fork_from || share > look.fork_to) continue;
    core::Rng fr = core::make_rng(stir(dice + i));  // its own, whatever the bends and others drew
    if (!core::chance(fr, look.fork_chance)) continue;
    const BoltPoint root = out.points[trunk.first + i];
    const double aside = look.fork_aside * length(end - vec(root.at));
    const double x = either_way(fr, aside), y = either_way(fr, aside), z = either_way(fr, aside);
    const Vec heads = end + Vec{x, y, z} - vec(root.at);
    const Vec tip = vec(root.at) + heads * core::range(fr, 0.2, 0.9);
    lay_line(look, vec(root.at), tip, {root.strength, 0}, fr, age_s, eye, true, out);
    --forks;
  }
}

}  // namespace ge::particles
