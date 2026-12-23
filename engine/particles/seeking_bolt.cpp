// Seeking lightning worked out: the foes sorted and shared among the bolts, the three ways a bolt
// probes the world, when a mark is let go, and the crooked line with its forks.
//
// ge:summary Seeking lightning's marks and lines: foes shared, probes, letting go, bends, forks
// ge:keywords particles lightning tesla seeking-bolt probe mark fork bend writhe knobs
// ge:skill render
// ge:test tests/particles_seeking_bolt_test.cpp
#include "particles/seeking_bolt.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"

namespace ge::particles {

namespace {

namespace libm = core::libm;
constexpr double kTurn = 6.28318530717958647692;
constexpr double kClear = 0.999;  // a line this far done has reached its end

struct Vec {
  double x = 0, y = 0, z = 0;
};
Vec vec(const double p[3]) { return {p[0], p[1], p[2]}; }
void put(double out[3], Vec v) {
  out[0] = v.x;
  out[1] = v.y;
  out[2] = v.z;
}
Vec operator+(Vec a, Vec b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec operator*(Vec a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec cross(Vec a, Vec b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
double length(Vec a) { return std::sqrt(dot(a, a)); }
Vec unit(Vec a, Vec otherwise) {
  const double n = length(a);
  return n > 1e-9 ? a * (1 / n) : otherwise;
}
double cosine(Vec way, Vec aim) { return dot(unit(way, aim), aim); }

// Two directions across `axis`, the first level.
struct Across {
  Vec side, up;
};
Across across(Vec axis) {
  const Vec pole = std::abs(axis.y) > 0.99 ? Vec{0, 0, 1} : Vec{0, 1, 0};
  const Vec side = unit(cross(pole, axis), {1, 0, 0});
  return {side, cross(axis, side)};
}

double either_way(core::Rng& r, double most) { return core::range(r, -most, most); }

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

// ── The line ──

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

uint32_t stir(uint32_t h) {
  h = (h ^ (h >> 16)) * 0x7feb352du;
  h = (h ^ (h >> 15)) * 0x846ca68bu;
  return h ^ (h >> 16);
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
