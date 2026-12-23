// Seeking lightning worked out: the foes sorted and shared among the bolts, the three ways a bolt
// probes the world, and when a mark is let go.
//
// ge:summary Seeking lightning's marks: foes shared, probes, holding on, letting go, its knobs
// ge:keywords particles lightning tesla seeking-bolt probe mark creep knobs
// ge:skill render
// ge:test tests/particles_seeking_bolt_test.cpp
#include "particles/seeking_bolt.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "particles/bolt_math.hpp"

namespace ge::particles {

namespace {

namespace libm = core::libm;
using namespace bolt_math;
constexpr double kClear = 0.999;  // a line this far done has reached its end

Vec any_direction(core::Rng& r) {
  const double y = either_way(r, 1), turn = core::range(r, 0, kTurn);
  const double level = std::sqrt(std::max(0.0, 1 - y * y));
  return {level * libm::cos(turn), y, level * libm::sin(turn)};
}

// Where one probe starts and ends, and whether it may end in the air.
struct Line {
  Vec from, to;
  bool air = false;
};
Line probe_line(const SeekLaw& law, const SeekSource& s, core::Rng& r) {
  switch (law.probe) {
    case BoltProbe::below: {
      const double about = law.probe_reach;
      const Vec from = vec(s.bearer);
      const double x = either_way(r, about), y = either_way(r, about), z = either_way(r, about);
      return {from, from + Vec{x, y - about / 2, z}};
    }
    case BoltProbe::around:
      return {vec(s.from), vec(s.spot) + any_direction(r) * law.probe_reach, true};
    case BoltProbe::cone:
      break;
  }
  const Vec aim = vec(s.aim);
  const Across a = across(aim);
  const double up = either_way(r, law.spread_up), side = either_way(r, law.spread_side);
  const Vec level = aim * libm::cos(side) + a.side * libm::sin(side);
  const Vec way = level * libm::cos(up) + a.up * libm::sin(up);
  return {vec(s.from), vec(s.from) + way * law.probe_reach};
}

bool take_mark(const SeekLaw& law, const SeekSource& s, const SeekTrace& trace, double now_s,
               core::Rng& r, BoltMark& m) {
  for (int left = static_cast<int>(law.tries); left > 0; --left) {
    const Line line = probe_line(law, s, r);
    const double a[3] = {line.from.x, line.from.y, line.from.z};
    const double b[3] = {line.to.x, line.to.y, line.to.z};
    const SeekHit hit = trace(a, b);
    const bool met = hit.fraction < 1 && !hit.open;
    if (!met && !line.air) continue;
    const double share = std::min(1.0, hit.fraction);
    put(m.settled, line.from + (line.to - line.from) * share);
    m.kind = met ? MarkKind::wall : MarkKind::air;
    std::copy_n(hit.normal, 3, m.normal);
    m.found_s = now_s;
    m.until_s = now_s + core::range(r, law.stay_least_s, law.stay_most_s);
    put(m.creep, {});
    if (met && law.creep > 0) {
      const Across face = across(vec(m.normal));
      const double turn = core::range(r, 0, kTurn);
      put(m.creep, (face.side * libm::cos(turn) + face.up * libm::sin(turn)) * (law.creep * share));
    }
    ++m.serial;
    m.fresh = true;
    return true;
  }
  return false;
}

// Whether a mark on the world is still held. `look`: this is a frame the source looks about.
bool holds(const SeekLaw& law, const SeekSource& s, const SeekTrace& trace, double now_s, bool look,
           const BoltMark& m) {
  if (now_s >= m.until_s) return false;
  const Vec to = vec(m.settled);
  if (law.probe == BoltProbe::around) return true;
  if (law.probe == BoltProbe::below) return length(to - vec(s.bearer)) <= 2 * law.probe_reach;
  const Vec way = to - vec(s.from);
  if (length(way) > std::max(law.reach, law.probe_reach)) return false;
  if (cosine(way, vec(s.aim)) < law.keep_cos) return false;
  return law.watch == 0 || !look || trace(s.from, m.settled).fraction >= kClear;
}

void aim_at_foe(const SeekLaw& law, const SeekFoe& foe, core::Rng& r, BoltMark& m) {
  const double x = either_way(r, law.scatter), z = either_way(r, law.scatter);
  const double y = either_way(r, law.scatter_up) - law.aim_down;
  put(m.at, vec(foe.at) + Vec{x, y, z});
}

// The foes worth a bolt, nearest first, at most one a bolt.
int foes_in_sight(const SeekLaw& law, const SeekSource& s, const SeekTrace& trace, int bolts,
                  std::array<uint32_t, kMaxBolts>& found) {
  std::array<double, kMaxBolts> far{};
  int n = 0;
  for (const SeekFoe& foe : s.foes) {
    const double d = length(vec(foe.at) - vec(s.from));
    if (d >= law.reach || (n == bolts && d >= far[static_cast<size_t>(n - 1)])) continue;
    if (cosine(vec(foe.at) - vec(s.bearer), vec(s.aim)) < law.find_cos) continue;
    if (trace(s.bearer, foe.at).fraction < kClear) continue;
    // Into its place in the short list, the farthest pushed off its end.
    int at = n < bolts ? n++ : n - 1;
    for (; at > 0 && far[static_cast<size_t>(at - 1)] > d; --at) {
      far[static_cast<size_t>(at)] = far[static_cast<size_t>(at - 1)];
      found[static_cast<size_t>(at)] = found[static_cast<size_t>(at - 1)];
    }
    far[static_cast<size_t>(at)] = d;
    found[static_cast<size_t>(at)] = foe.id;
  }
  return n;
}

}  // namespace

std::span<const SeekKnob> seek_knobs() {
  using S = SeekLaw;
  using B = BoltLook;
  static constexpr SeekKnob kKnobs[] = {
      {"bolts", &S::bolts, nullptr, 0, kMaxBolts},
      {"look_every_s", &S::look_every_s, nullptr, 0, 10},
      {"reach", &S::reach, nullptr, 0, 1e5f},
      {"find_cos", &S::find_cos, nullptr, -1, 1},
      {"share_foes", &S::share_foes, nullptr, 0, 1},
      {"aim_down", &S::aim_down, nullptr, -100, 100},
      {"scatter", &S::scatter, nullptr, 0, 100},
      {"scatter_up", &S::scatter_up, nullptr, 0, 100},
      {"tries", &S::tries, nullptr, 0, 100},
      {"probe_reach", &S::probe_reach, nullptr, 0, 1e5f},
      {"spread_up", &S::spread_up, nullptr, 0, 1.5f},
      {"spread_side", &S::spread_side, nullptr, 0, 3.14f},
      {"stay_least_s", &S::stay_least_s, nullptr, 0, 60},
      {"stay_most_s", &S::stay_most_s, nullptr, 0, 60},
      {"keep_cos", &S::keep_cos, nullptr, -1, 1},
      {"watch", &S::watch, nullptr, 0, 1},
      {"creep", &S::creep, nullptr, 0, 1000},
      {"lengths", nullptr, &B::lengths, 1, kMaxBends},
      {"length_least", nullptr, &B::length_least, 0, 100},
      {"kick", nullptr, &B::kick, 0, 2},
      {"kick_end", nullptr, &B::kick_end, 0, 2},
      {"kick_most", nullptr, &B::kick_most, 0, 1000},
      {"calm", nullptr, &B::calm, 0, 1},
      {"writhe", nullptr, &B::writhe, 0, 100},
      {"forks", nullptr, &B::forks, 0, 8},
      {"fork_chance", nullptr, &B::fork_chance, 0, 1},
      {"fork_from", nullptr, &B::fork_from, 0, 1},
      {"fork_to", nullptr, &B::fork_to, 0, 1},
      {"fork_aside", nullptr, &B::fork_aside, 0, 2},
      {"width", nullptr, &B::width, 0, 1000},
      {"width_faded", nullptr, &B::width_faded, 0, 1},
      {"width_far", nullptr, &B::width_far, 0, 1e5f},
      {"width_least", nullptr, &B::width_least, 0, 1000},
  };
  return kKnobs;
}

bool set_seek_knob(SeekLaw& law, BoltLook& look, std::string_view name, float value) {
  for (const SeekKnob& k : seek_knobs()) {
    if (k.name != name) continue;
    float& field = k.law != nullptr ? law.*k.law : look.*k.look;
    field = std::clamp(value, k.lo, k.hi);
    return true;
  }
  return false;
}

Seeker make_seeker(uint32_t seed) {
  Seeker s;
  s.seed = seed;
  s.rng = core::make_rng(stir(seed + 0x9e3779b9u));
  return s;
}

void seek_bolts(const SeekLaw& law, const SeekSource& source, const SeekTrace& trace, double now_s,
                Seeker& seeker) {
  const int bolts = std::clamp(static_cast<int>(law.bolts), 0, kMaxBolts);
  const bool look = now_s - seeker.looked_s >= law.look_every_s || now_s < seeker.looked_s;
  if (look) {
    seeker.looked_s = now_s;
    std::array<uint32_t, kMaxBolts> found{};
    const int n = foes_in_sight(law, source, trace, bolts, found);
    for (int row = 0; row < bolts; ++row) {
      BoltMark& m = seeker.marks[static_cast<size_t>(row)];
      const bool given = row < n || (n > 0 && law.share_foes > 0);
      if (!given) {
        if (m.kind == MarkKind::foe) m.kind = MarkKind::none;
        continue;
      }
      const uint32_t id = found[static_cast<size_t>(row % n)];
      m.fresh = m.kind != MarkKind::foe || m.foe != id;
      if (m.fresh) {
        ++m.serial;
        m.found_s = now_s;
      }
      m.kind = MarkKind::foe;
      m.foe = id;
    }
  }
  for (int row = 0; row < bolts; ++row) {
    BoltMark& m = seeker.marks[static_cast<size_t>(row)];
    if (!look) m.fresh = false;
    if (m.kind == MarkKind::foe) {
      const auto foe = std::find_if(source.foes.begin(), source.foes.end(),
                                    [&](const SeekFoe& f) { return f.id == m.foe; });
      if (foe != source.foes.end()) {
        aim_at_foe(law, *foe, seeker.rng, m);
        continue;
      }
      m.kind = MarkKind::none;
    }
    if (m.kind != MarkKind::none && !holds(law, source, trace, now_s, look, m))
      m.kind = MarkKind::none;
    if (m.kind != MarkKind::none) {
      m.fresh = false;
    } else if (!take_mark(law, source, trace, now_s, seeker.rng, m)) {
      m.fresh = false;
      continue;
    }
    const double stay = std::max(1e-6, m.until_s - m.found_s);
    const double left = std::clamp((m.until_s - now_s) / stay, 0.0, 1.0);
    put(m.at, vec(m.settled) - vec(m.creep) * left);
  }
}

uint32_t bolt_dice(const Seeker& seeker, int row, int strand) {
  const uint32_t serial =
      seeker.marks[static_cast<size_t>(std::clamp(row, 0, kMaxBolts - 1))].serial;
  return stir(seeker.seed + 0x9e3779b9u * static_cast<uint32_t>(row * 8 + strand) +
              0x85ebca6bu * serial);
}

}  // namespace ge::particles
