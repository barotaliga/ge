// What flies leaves behind (rtcw_trails.hpp).
//
// ge:summary Puffs dropped along a flight by its kind, ribbons' joints and strips, flights' lights
// ge:keywords rtcw rtcw_trails step_rtcw_trails rtcw_ribbon_strip smoke ribbon dye joints lights
// ge:skill render
// ge:test tests/rtcw_trails_test.cpp
#include "shooters_edge/rtcw/client/rtcw_trails.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "gen3/figure.hpp"

namespace shooters_edge::client {

namespace {

namespace core = ge::core;
using Kind = RtcwTrailKind;

constexpr float kPictureLong = 4;        // a ribbon's picture is this many times as long as wide
constexpr float kNear = 64, kFar = 256;  // a ribbon nearer the eye than kFar thins out

int32_t step_of(Kind kind) {
  switch (kind) {
    case Kind::kBurning:
    case Kind::kDye:
      return 30;
    case Kind::kPart:
      return 50;
    case Kind::kRibbon:
      return 15;
    default:
      return 10;
  }
}

float unit(core::Rng& dice) { return static_cast<float>(core::range(dice, 0, 1)); }
float either(core::Rng& dice, float most) {
  return static_cast<float>(core::range(dice, -static_cast<double>(most), most));
}
int32_t whole(float v) { return static_cast<int32_t>(v); }

float length(const float (&v)[3]) {
  return static_cast<float>(
      std::sqrt(static_cast<double>(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])));
}

void make_unit(float (&v)[3]) {
  const float far = length(v);
  if (far > 0)
    for (float& c : v) c /= far;
}

struct Dropping {
  RtcwTrails& trails;
  const RtcwSceneFlight& flight;
  core::Rng& dice;
  int32_t at_ms = 0;  // the moment of the flight; the puff itself starts with the frame
};

void drop(Dropping& d, RtcwPuffKind kind, const float (&at)[3], int32_t lasts, float size,
          float grown) {
  RtcwPuff& p = d.trails.puffs.emplace_back();
  p.kind = kind;
  std::copy_n(at, 3, p.at);
  p.from_ms = d.trails.now_ms;
  p.for_ms = std::max(1, lasts);
  p.size = size;
  p.grown = grown;
  p.turn = either(d.dice, 179);
}

void drop_dye(Dropping& d, const float (&at)[3]) {
  const float some = unit(d.dice);
  RtcwPuff& p = d.trails.puffs.emplace_back();
  p.kind = RtcwPuffKind::kDye;
  for (size_t i = 0; i < 3; ++i) p.at[i] = at[i] + (i < 2 ? either(d.dice, 5) : 0);
  p.drift[0] = unit(d.dice) * 0.25f;
  p.drift[1] = d.trails.wind;
  p.drift[2] = unit(d.dice);
  make_unit(p.drift);
  for (float& c : p.drift) c *= 45;
  p.from_ms = d.at_ms;
  p.for_ms = 4800 + core::int_in(d.dice, 0, 2799);
  p.size = 25 + some * 110;
  p.turn = unit(d.dice) * 360;
  const auto pale = static_cast<uint8_t>((some * 0.5f + 0.5f) * 255);
  p.colour[0] = d.flight.blue ? pale : uint8_t{255};
  p.colour[1] = pale;
  p.colour[2] = d.flight.blue ? uint8_t{255} : pale;
  p.colour[3] = 127;
}

void drop_at(Dropping& d, RtcwTrails::Laid& laid) {
  const RtcwSceneFlight& f = d.flight;
  const ge::shooter::Vec3f on = ge::gen3::path_at(f.path, d.at_ms);
  float at[3] = {on.x, on.y, on.z};
  if (f.weave != 0) {
    const float turned[3] = {f.weave_about[0], f.weave_about[1],
                             f.weave_about[2] + static_cast<float>(d.trails.now_ms % 360)};
    const ge::gen3::FigureAxes axes = ge::gen3::figure_axes(turned);
    for (size_t i = 0; i < 3; ++i) at[i] -= axes[1][i] * f.weave;
  }
  if (f.trail == Kind::kRibbon) return add_rtcw_joint(d.trails, &laid.ribbon, at, {});
  if (f.trail == Kind::kDye) return drop_dye(d, at);
  const float some = unit(d.dice);
  const auto smoke = [&] {
    drop(d, RtcwPuffKind::kBlack, at, 800 + whole(some * 1500), 5,
         static_cast<float>(12 + whole(some * 30)));
  };
  const auto half = [&] { return core::int_in(d.dice, 0, 99) > 50; };
  switch (f.trail) {
    case Kind::kBurning:
    case Kind::kPart:
      if (half())
        drop(d, RtcwPuffKind::kFlame, at, 100 + whole(some * 400), 5,
             static_cast<float>(7 + whole(some * 10)));
      smoke();
      break;
    case Kind::kJet:
      drop(d, RtcwPuffKind::kFlame, f.origin, 100 + whole(some * 100), 5,
           static_cast<float>(5 + whole(some * 10)));
      drop(d, RtcwPuffKind::kBlack, f.origin, 400 + whole(some * 750), 12,
           static_cast<float>(24 + whole(some * 30)));
      break;
    case Kind::kColumn:
    case Kind::kSmokyColumn:
      drop(d, RtcwPuffKind::kFlame, at, (f.lasts_ms != 0 ? f.lasts_ms : 100) + whole(some * 400),
           f.size != 0 ? f.size : 5,
           (f.grown != 0 ? f.grown : 7) + static_cast<float>(whole(some * 10)));
      if (f.trail == Kind::kSmokyColumn && half()) smoke();
      break;
    default:
      smoke();
      break;
  }
}

void add_light(RtcwTrails& trails, const RtcwSceneFlight& f, const RtcwTrails::Laid& laid) {
  RtcwTrailLight light;
  std::copy_n(f.origin, 3, light.at);
  std::copy_n(f.light, 3, light.colour);
  light.reach = f.reach;
  if (f.charge && f.armed_ms >= 0) {
    // It beats faster the longer it has burned.
    const double since = trails.now_ms - f.armed_ms;
    const double beat = core::libm::sin(since * since * (0.004 / 30000));
    light.colour[0] = 1, light.colour[1] = light.colour[2] = 0;
    light.reach = static_cast<float>(200 + 300 * std::abs(beat));
  } else if (f.charge) {
    light.colour[0] = light.colour[1] = 1, light.colour[2] = 0;
    light.reach = 310 - 300 * static_cast<float>(trails.now_ms - laid.first_ms) / 15500;
  }
  if (light.reach > 0 && light.colour[0] + light.colour[1] + light.colour[2] > 0)
    trails.lights.push_back(light);
}

void forget_old(RtcwTrails& trails) {
  const int32_t now = trails.now_ms;
  std::erase_if(trails.puffs, [now](const RtcwPuff& p) { return rtcw_puff_over(p, now); });
  if (trails.puffs.size() > kRtcwMostPuffs)
    trails.puffs.erase(trails.puffs.begin(),
                       trails.puffs.end() - static_cast<std::ptrdiff_t>(kRtcwMostPuffs));
  for (RtcwRibbon& r : trails.ribbons)
    std::erase_if(r.joints,
                  [now](const RtcwRibbon::Joint& j) { return now - j.made_ms >= j.for_ms; });
  std::erase_if(trails.laid, [&](const auto& kept) { return !kept.second.told; });
}

}  // namespace

void add_rtcw_joint(RtcwTrails& trails, int32_t* ribbon, const float (&at)[3],
                    const RtcwRibbon::Joint& like, RtcwRibbonLook look) {
  if (*ribbon < 0) {
    const auto free = std::find_if(trails.ribbons.begin(), trails.ribbons.end(),
                                   [](const RtcwRibbon& r) { return r.joints.empty(); });
    *ribbon = static_cast<int32_t>(free - trails.ribbons.begin());
    if (free == trails.ribbons.end()) trails.ribbons.emplace_back();
    trails.ribbons[static_cast<size_t>(*ribbon)].look = look;
  }
  std::vector<RtcwRibbon::Joint>& joints = trails.ribbons[static_cast<size_t>(*ribbon)].joints;
  RtcwRibbon::Joint j = like;
  std::copy_n(at, 3, j.at);
  j.made_ms = trails.now_ms;
  j.clear = joints.empty() && look == RtcwRibbonLook::kSmoke;
  if (!joints.empty()) {
    const RtcwRibbon::Joint& before = joints.back();
    const float way[3] = {at[0] - before.at[0], at[1] - before.at[1], at[2] - before.at[2]};
    j.along = before.along + length(way) / kPictureLong / j.widened;
  }
  joints.push_back(j);
}

void add_rtcw_bubbles(RtcwTrails& trails, const float (&from)[3], const float (&to)[3], float half,
                      core::Rng& dice) {
  constexpr int32_t kApart = 8;
  constexpr float kRises = 20, kStrays = 3;
  float way[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const float far = length(way);
  make_unit(way);
  for (int32_t on = core::int_in(dice, 0, kApart - 1); static_cast<float>(on) < far;
       on += kApart) {
    RtcwPuff& p = trails.puffs.emplace_back();
    p.kind = RtcwPuffKind::kBubble;
    for (size_t i = 0; i < 3; ++i) {
      p.at[i] = from[i] + way[i] * static_cast<float>(on);
      p.drift[i] = either(dice, i == 2 ? 5 : kStrays);
    }
    p.drift[2] += kRises;
    p.from_ms = trails.now_ms;
    p.for_ms = 1000 + core::int_in(dice, 0, 250);
    p.size = p.grown = half;
  }
}

void step_rtcw_trails(RtcwTrails& trails, std::span<const RtcwSceneFlight> flights, int32_t now_ms,
                      core::Rng& dice, const std::function<bool(const float (&)[3])>& in_water) {
  if (now_ms < trails.now_ms) trails = {};  // another moment altogether: nothing is under way
  trails.now_ms = now_ms;
  if (trails.wind > 1) trails.wind = either(dice, 1);
  trails.lights.clear();
  for (auto& [entity, laid] : trails.laid) laid.told = false;
  for (const RtcwSceneFlight& f : flights) {
    const auto [at, fresh] = trails.laid.try_emplace(f.entity);
    RtcwTrails::Laid& laid = at->second;
    if (fresh) laid.first_ms = laid.until_ms = now_ms;
    laid.told = true;
    add_light(trails, f, laid);
    const bool lies = f.path.kind == ge::gen3::PathKind::still && f.trail != Kind::kJet;
    if (f.trail != Kind::kNone && (f.trail == Kind::kDye || (!lies && !in_water(f.origin)))) {
      const int32_t step = step_of(f.trail);
      Dropping d{.trails = trails, .flight = f, .dice = dice};
      for (d.at_ms = step * (laid.until_ms / step + 1); d.at_ms <= now_ms; d.at_ms += step)
        drop_at(d, laid);
    }
    if (f.bubble > 0 && !lies && laid.until_ms < now_ms) {
      const ge::shooter::Vec3f was = ge::gen3::path_at(f.path, laid.until_ms);
      const float before[3] = {was.x, was.y, was.z};
      if (in_water(before) && in_water(f.origin))
        add_rtcw_bubbles(trails, before, f.origin, f.bubble, dice);
    }
    laid.until_ms = now_ms;
  }
  forget_old(trails);
}

void rtcw_ribbon_strip(const RtcwRibbon& ribbon, const RtcwGlowEye& eye, int32_t now_ms,
                       std::vector<RtcwRibbonPiece>* out) {
  const std::vector<RtcwRibbon::Joint>& joints = ribbon.joints;
  const size_t first = out->size();
  struct End {
    float wide = 0, strength = 0;
  };
  const auto end_of = [now_ms](const RtcwRibbon::Joint& j) {
    const float part = std::clamp(
        static_cast<float>(now_ms - j.made_ms) / static_cast<float>(j.for_ms), 0.0f, 1.0f);
    return End{j.wide + (j.widened - j.wide) * part,
               j.clear ? 0 : j.strength + (j.faded - j.strength) * part};
  };
  const bool smoke = ribbon.look == RtcwRibbonLook::kSmoke;
  const bool stretched = ribbon.look == RtcwRibbonLook::kSpark ||
                         ribbon.look == RtcwRibbonLook::kBlood ||
                         ribbon.look == RtcwRibbonLook::kSpirit;
  float most = 1;  // the last length's thinning holds for the joint it shares with the next
  for (size_t n = joints.size(); n-- > 1;) {
    const RtcwRibbon::Joint &a = joints[n], &b = joints[n - 1];
    End from = end_of(a), to = end_of(b);
    float side_a[3], side_b[3], along[3];
    for (size_t i = 0; i < 3; ++i) {
      side_a[i] = eye.at[i] - a.at[i];
      side_b[i] = eye.at[i] - b.at[i];
      along[i] = b.at[i] - a.at[i];
    }
    make_unit(along);
    const float on = side_a[0] * along[0] + side_a[1] * along[1] + side_a[2] * along[2];
    const float off[3] = {side_a[0] - along[0] * on, side_a[1] - along[1] * on,
                          side_a[2] - along[2] * on};
    const float away = length(off);
    const float here = away >= kFar || !smoke ? 1 : std::max(0.0f, away - kNear) / kFar;
    from.strength = std::min({from.strength, most, here});
    to.strength = std::min(to.strength, here);
    most = here;
    make_unit(side_a);
    make_unit(side_b);
    float up[3] = {side_a[1] * side_b[2] - side_a[2] * side_b[1],
                   side_a[2] * side_b[0] - side_a[0] * side_b[2],
                   side_a[0] * side_b[1] - side_a[1] * side_b[0]};
    make_unit(up);
    if (ribbon.lean != 0 && away > 0) {
      for (size_t i = 0; i < 3; ++i) up[i] += ribbon.lean * off[i] / away;
      make_unit(up);
    }
    RtcwRibbonPiece& piece = out->emplace_back();
    for (size_t i = 0; i < 3; ++i) {
      piece.corners[0][i] = a.at[i] + 0.5f * from.wide * up[i];
      piece.corners[1][i] = a.at[i] - 0.5f * from.wide * up[i];
      piece.corners[2][i] = b.at[i] - 0.5f * to.wide * up[i];
      piece.corners[3][i] = b.at[i] + 0.5f * to.wide * up[i];
    }
    piece.along[0] = a.along, piece.along[1] = b.along;
    piece.look = ribbon.look;
    if (stretched) {
      const auto all = static_cast<float>(joints.size() - 1);
      piece.along[0] = static_cast<float>(n) / all;
      piece.along[1] = static_cast<float>(n - 1) / all;
    }
    const bool newest = n + 1 == joints.size() && smoke;
    piece.strength[0] = newest ? uint8_t{0} : static_cast<uint8_t>(from.strength * 255);
    piece.strength[1] = static_cast<uint8_t>(to.strength * 255);
    // Where two lengths meet, they meet halfway.
    if (out->size() - first < 2) continue;
    RtcwRibbonPiece& before = (*out)[out->size() - 2];
    for (size_t i = 0; i < 3; ++i) {
      piece.corners[0][i] = before.corners[3][i] =
          0.5f * (piece.corners[0][i] + before.corners[3][i]);
      piece.corners[1][i] = before.corners[2][i] =
          0.5f * (piece.corners[1][i] + before.corners[2][i]);
    }
  }
}

}  // namespace shooters_edge::client
