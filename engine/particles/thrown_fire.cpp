// A stream's parts turned into strips and billows: which part is a point of a strip, which joins
// its neighbour, which the eye need not see, and the hearts its light comes from.
//
// ge:summary Thrown fire's drawing: strip points, joined and crowded billows, light hearts
// ge:keywords particles flamethrower thrown-fire strip billow joining crowding hearts knobs
// ge:skill render
// ge:test tests/particles_thrown_fire_test.cpp
#include "particles/thrown_fire.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace ge::particles {

namespace {

constexpr float kQuarterTurn = 1.57079632679489661923f;

struct Vec {
  double x, y, z;
};
Vec vec(const double p[3]) { return {p[0], p[1], p[2]}; }
Vec operator-(Vec a, Vec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double length(Vec a) { return std::sqrt(dot(a, a)); }
Vec way_of(const FirePart& p) { return {p.way[0], p.way[1], p.way[2]}; }

float unit(float v) { return std::clamp(v, 0.0f, 1.0f); }

// A strip's strength along its time: up out of the nozzle, whole, down to nothing.
float jet_strength(const FireLook& look, float share) {
  const float up = look.jet_rise > 0 ? share / look.jet_rise : 1.0f;
  const float down = look.jet_fall > 0 ? (1 - share) / look.jet_fall : 1.0f;
  return unit(std::min(up, down));
}

struct StripLaw {
  FireStripKind kind;
  float until_s;  // the parts it runs through
  float width, most;
};

// Lays one strip through the parts younger than its time and returns how many parts it spans.
size_t lay_strip(const FireLook& look, const StripLaw& law, std::span<const FirePart> parts,
                 float fed_s, float fade, FireDrawn& out) {
  size_t span = 0;
  while (span < parts.size() && parts[span].age_s - fed_s < law.until_s && !parts[span].resting)
    ++span;
  if (span < 2 || fade <= 0) return span;
  FireStrip strip{law.kind, static_cast<uint32_t>(out.points.size()), 0};
  for (size_t i = 0; i < span; ++i) {
    const FirePart& p = parts[i];
    float along = 0;
    if (strip.count > 0) {
      const FireStripPoint& last = out.points.back();
      const Vec step = vec(p.at) - vec(last.at);
      const double gap = length(step);
      const bool end = i + 1 == span;
      if (!end && (gap < 0.5 * p.size || dot(step, way_of(p)) < 0)) continue;
      along = last.along + static_cast<float>(gap);
    }
    float strength = fade;
    if (law.kind == FireStripKind::jet) {
      const bool oldest = i + 1 == parts.size();
      strength *= oldest ? 0.0f : jet_strength(look, (p.age_s - fed_s) / law.until_s);
    }
    out.points.push_back(
        {{p.at[0], p.at[1], p.at[2]}, std::min(p.size * law.width, law.most), strength, along});
    ++strip.count;
  }
  out.strips.push_back(strip);
  return span;
}

bool joins(const FireJoin& law, const FirePart& newer, const FirePart& older) {
  if (law.reach <= 0 || older.age_s - newer.age_s >= law.born_gap_s) return false;
  if (std::abs(older.size - newer.size) >= law.size_gap) return false;
  if (dot(way_of(older), way_of(newer)) <= law.cosine) return false;
  const double share = law.young + (1 - law.young) * older.burnt;
  return length(vec(older.at) - vec(newer.at)) < share * older.size * law.reach;
}

// Whether the eye sees `at` as good as behind `last`, the billow drawn before it.
bool crowded(const FireLook& look, Vec eye, Vec last, Vec at, float size) {
  const Vec to_last = last - eye, step = at - last;
  const double far = length(to_last), gap = length(step);
  if (far <= 0 || gap <= 0 || size <= 0) return gap <= 0;
  const double beside = 1 - std::abs(dot(to_last, step)) / (far * gap);
  const double seen = gap * far / size * (look.crowd_line + (1 - look.crowd_line) * beside);
  return seen < look.crowd * std::min(1.0, static_cast<double>(size / look.crowd_size));
}

// The billow of `p`, when it has one the eye can see. `covers`: it lies over the eye.
std::optional<FireBillow> billow_of(const FireLook& look, const FirePart& p, const FireEye& eye,
                                    bool& covers) {
  const double depth = dot(vec(p.at) - vec(eye.at), vec(eye.ahead));
  if (depth <= 0) return std::nullopt;
  FireBillow b{};
  std::copy_n(p.at, 3, b.at);
  b.tall = std::max(p.size, look.billow_least);
  covers = depth < look.cover * p.size;
  b.wide = covers ? b.tall : b.tall / look.billow_ratio;
  b.roll = covers ? std::trunc(p.roll / kQuarterTurn) * kQuarterTurn : p.roll;
  b.film = p.burnt;
  if (look.film_s > look.billow_s && !p.resting)
    b.film = (p.age_s - look.billow_s) / (look.film_s - look.billow_s);
  b.film = unit(b.film);
  b.strength =
      look.near_fade > 0 ? unit(static_cast<float>(depth) / (look.near_fade * b.tall)) : 1.0f;
  return b;
}

}  // namespace

std::span<const FireKnob> fire_knobs() {
  using L = FireLook;
  using J = FireJoin;
  static constexpr FireKnob kKnobs[] = {
      {"pilot_s", &L::pilot_s, nullptr, 0, 2},
      {"pilot_width", &L::pilot_width, nullptr, 0, 8},
      {"jet_s", &L::jet_s, nullptr, 0, 5},
      {"jet_width", &L::jet_width, nullptr, 0, 8},
      {"jet_most", &L::jet_most, nullptr, 0, 1000},
      {"jet_rise", &L::jet_rise, nullptr, 0, 1},
      {"jet_fall", &L::jet_fall, nullptr, 0, 1},
      {"let_go_s", &L::let_go_s, nullptr, 0, 2},
      {"billow_s", &L::billow_s, nullptr, 0, 5},
      {"film_s", &L::film_s, nullptr, 0, 60},
      {"billow_least", &L::billow_least, nullptr, 0, 1000},
      {"billow_ratio", &L::billow_ratio, nullptr, 0.1f, 10},
      {"cover", &L::cover, nullptr, 0, 4},
      {"cover_most", &L::cover_most, nullptr, 0, 1000},
      {"near_fade", &L::near_fade, nullptr, 0, 4},
      {"crowd", &L::crowd, nullptr, 0, 100},
      {"crowd_size", &L::crowd_size, nullptr, 0.001f, 1000},
      {"crowd_line", &L::crowd_line, nullptr, 0, 1},
      {"join_reach", nullptr, &J::reach, 0, 4},
      {"join_young", nullptr, &J::young, 0, 1},
      {"join_size_gap", nullptr, &J::size_gap, 0, 1000},
      {"join_born_gap_s", nullptr, &J::born_gap_s, 0, 10},
      {"join_cosine", nullptr, &J::cosine, -1, 1},
  };
  return kKnobs;
}

bool set_fire_knob(FireLook& look, std::string_view name, float value) {
  for (const FireKnob& k : fire_knobs()) {
    if (k.name != name) continue;
    float& field = k.field != nullptr ? look.*k.field : look.join.*k.join;
    field = std::clamp(value, k.lo, k.hi);
    return true;
  }
  return false;
}

void clear_fire(FireDrawn& out) {
  out.billows.clear();
  out.points.clear();
  out.strips.clear();
  out.joined.clear();
  out.covering = out.crowded = 0;
}

void draw_fire(const FireLook& look, std::span<const FirePart> parts, const FireEye& eye,
               double let_go_s, FireDrawn& out) {
  out.joined.clear();
  if (parts.empty()) return;
  const bool feeds = let_go_s < 0;
  // Held, the strips are timed from the newest part, so they start at the nozzle between two.
  const float fed_s = feeds ? parts.front().age_s : 0.0f;
  float fade = 1;
  if (!feeds) fade = look.let_go_s > 0 ? 1 - static_cast<float>(let_go_s) / look.let_go_s : 0.0f;
  size_t in_jet = 0;
  if (fade > 0) {
    lay_strip(look, {FireStripKind::pilot, look.pilot_s, look.pilot_width, 1e9f}, parts, fed_s,
              fade, out);
    in_jet = lay_strip(look, {FireStripKind::jet, look.jet_s, look.jet_width, look.jet_most}, parts,
                       fed_s, fade, out);
  }

  const Vec from = vec(eye.at);
  std::optional<Vec> last;
  for (size_t i = 0; i < parts.size(); ++i) {
    // A part that joins the next is gone: the next stands for both.
    if (i >= in_jet && i + 1 < parts.size() && joins(look.join, parts[i], parts[i + 1])) {
      out.joined.push_back(static_cast<uint32_t>(i));
      continue;
    }
    const FirePart& p = parts[i];
    if (!p.resting && p.age_s < look.billow_s) continue;
    bool covers = false;
    const std::optional<FireBillow> b = billow_of(look, p, eye, covers);
    if (!b) continue;
    if (look.crowd > 0 && last && crowded(look, from, *last, vec(p.at), p.size)) {
      ++out.crowded;
      continue;
    }
    if (covers && static_cast<float>(++out.covering) > look.cover_most) continue;
    last = vec(p.at);
    out.billows.push_back(*b);
  }
}

int fire_hearts(std::span<const FirePart> parts, std::span<FireHeart> hearts) {
  if (parts.empty() || hearts.empty()) return 0;
  const auto runs = static_cast<double>(hearts.size());
  const double newest = parts.front().burnt, oldest = parts.back().burnt;
  const double each = std::max(1e-6, (oldest - newest) / runs);
  int filled = 0;
  size_t i = 0;
  for (size_t run = 0; run < hearts.size() && i < parts.size(); ++run) {
    const bool rest = run + 1 == hearts.size();
    FireHeart h{};
    double weight = 0;
    for (; i < parts.size() &&
           (rest || parts[i].burnt <= newest + each * static_cast<double>(run + 1));
         ++i) {
      const double left = 1 - unit(parts[i].burnt);
      const double w = parts[i].size * (0.05 + left);
      for (int k = 0; k < 3; ++k) h.at[k] += parts[i].at[k] * w;
      weight += w;
      h.sizes += parts[i].size;
      h.heat += parts[i].size * left;
    }
    if (weight <= 0) continue;
    for (double& c : h.at) c /= weight;
    h.heat /= h.sizes;
    hearts[static_cast<size_t>(filled++)] = h;
  }
  return filled;
}

}  // namespace ge::particles
