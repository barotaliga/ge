// The fire of rtcw_fire.hpp in flight: licks fed, pushed, slowed, swelled and turned by walls.
//
// ge:summary How licks of fire leave a nozzle, are pushed on, swell and are turned by walls
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_fire flamethrower fire stream jet lick
// ge:skill shooter render
// ge:test tests/rtcw_flames_test.cpp
#include "shooters_edge/rtcw/defs/rtcw_fire.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "gen3/figure.hpp"

namespace ge::classic {

namespace {

using V3 = std::array<float, 3>;
using Lick = RtcwLick;
using Stream = RtcwFireStream;

constexpr float kLeastSpeed = 60;  // units a second, of one still on its way
constexpr float kApart = 4;        // units between two licks as they leave
constexpr float kSwells = 140, kWidest = 200;
constexpr int32_t kPushEvery = 50;

float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 along(const V3& from, const V3& way, float far) {
  return {from[0] + way[0] * far, from[1] + way[1] * far, from[2] + way[2] * far};
}
V3 unit(const V3& v) {
  const float n = std::sqrt(dot(v, v));
  return n > 0 ? along({}, v, 1 / n) : v;
}
V3 between(const V3& a, const V3& b, float part) { return along(along({}, a, 1 - part), b, part); }
float seconds(int32_t ms) { return static_cast<float>(ms) * 0.001f; }
// `part` of a weak nozzle's force, and all of a gun's.
float eased(float least, float force) { return least + (1 - least) * force; }

Lick new_lick(const RtcwFireLaws& laws, const RtcwNozzle& n, const V3& at, const V3& way,
              int32_t born_ms, int32_t now_ms, ge::core::Rng& dice) {
  Lick l;
  l.born_ms = l.moved_ms = l.swelled_ms = born_ms;
  l.gone_ms = born_ms + static_cast<int32_t>(rtcw_lick_life(laws) / eased(0.5f, n.force));
  l.from = l.at = at;
  l.way = way;
  l.facing = n.facing;
  l.speed = laws.leaves * eased(laws.pace_least, n.force) * (n.burns ? 1 : laws.pilot_pace);
  l.size = n.force;
  l.most = std::min(kWidest, kSwells * eased(laws.size_least, n.force));
  const auto young = static_cast<float>(static_cast<int32_t>(laws.jet / laws.leaves * 1000));
  l.young_ms = static_cast<int32_t>(young * (n.burns ? 1 : laws.pilot_jet));
  l.slowed_ms = l.pushed_ms = now_ms;
  l.roll = static_cast<float>(ge::core::range(dice, -179, 179));
  return l;
}

// The licks that left the nozzle since the last frame, each from where it then was.
void feed(RtcwFire& fire, const RtcwNozzle& n, int32_t now_ms, ge::core::Rng& dice,
          const RtcwFlameSweep& sweep) {
  Stream* stream = nullptr;
  for (Stream& s : fire.streams)
    if (s.entity == n.entity && s.fed) stream = &s;
  if (stream != nullptr && (stream->pilot == n.burns || stream->licks.empty())) {
    stream->fed = false;
    stream = nullptr;
  }
  if (stream == nullptr) {
    if (sweep(n.at, n.at, n.entity).stuck) return;
    stream = &fire.streams.emplace_back();
    stream->entity = n.entity;
    stream->pilot = !n.burns;
    stream->licks.push_back(new_lick(fire.laws, n, n.at, n.way, now_ms, now_ms, dice));
  } else if (const int32_t from = stream->licks.back().born_ms; now_ms > from) {
    const auto gap = static_cast<float>(now_ms - from);
    const float every =
        std::max(1000 * (n.burns ? 1.0f : 0.5f) * kApart / (fire.laws.leaves * n.force),
                 gap / static_cast<float>(fire.laws.most_at_once));
    const auto leave = static_cast<int32_t>(gap / every);
    for (int32_t k = 1; k <= leave; ++k) {
      // The last leaves right now, so the jet always starts at the nozzle.
      const float when = k == leave ? gap : every * static_cast<float>(k), part = when / gap;
      const V3 at = between(stream->last.at, n.at, part);
      if (sweep(at, at, n.entity).stuck) {
        stream->fed = false;
        return;
      }
      stream->licks.push_back(new_lick(fire.laws, n, at,
                                       unit(between(stream->last.way, n.way, part)),
                                       from + static_cast<int32_t>(when), now_ms, dice));
    }
  }
  stream->fed = true;
  stream->held = n.burns;
  stream->last = n;
  if (!fire.laws.single) return;
  // The fire behind pushes on what left while its holder looked the same way.
  constexpr float kSame = 0.99f;
  for (Lick& l : stream->licks) {
    if (now_ms - l.pushed_ms <= kPushEvery) continue;
    const float held = seconds(now_ms - std::exchange(l.pushed_ms, now_ms));
    const float same = (dot(n.facing, l.facing) - kSame) / (1 - kSame);
    if (same < 0) continue;
    l.speed =
        std::max(kLeastSpeed, l.speed + 0.5f * held * fire.laws.slows * same * same * same * same);
  }
}

void swell(const RtcwFireLaws& laws, Lick& l, int32_t to_ms) {
  const bool young = l.swelled_ms - l.born_ms < l.young_ms;
  const float life = rtcw_lick_life(laws);
  const float a_ms = young ? kSwells / life : l.most / life / laws.swells_in;
  if (l.size < l.most)
    l.size = std::min(l.most, l.size + a_ms * static_cast<float>(to_ms - l.swelled_ms));
  l.swelled_ms = to_ms;
}

V3 place(const Lick& l, bool rises, int32_t now_ms) {
  V3 at = along(l.from, l.way, l.speed * seconds(now_ms - l.moved_ms));
  constexpr float kRises = 150;
  const float lived = seconds(now_ms - l.born_ms);
  if (rises) at[2] += kRises * lived * lived;
  return at;
}

// False: it was caught inside something and is out.
bool move(const RtcwFireLaws& laws, Lick& l, bool pilot, int32_t entity, int32_t now_ms,
          const RtcwFlameSweep& sweep) {
  const bool rises = pilot && laws.single;
  if (l.speed > 1 && now_ms - l.slowed_ms > kPushEvery) {
    l.speed = std::max(kLeastSpeed, l.speed - laws.slows * seconds(now_ms - l.slowed_ms));
    l.slowed_ms = now_ms;
  }
  while (l.speed > 1 && now_ms - l.moved_ms > laws.moves_ms) {
    const V3 to = place(l, rises, now_ms);
    RtcwFlameMet met = sweep(l.from, to, entity);
    if (met.stuck) {
      // The young of single player's go through what they begin in.
      if (!laws.single) return false;
      if (l.age >= laws.passes) {
        l.speed = 0;
        break;
      }
      met.part = 1;
    }
    if (met.sky) break;
    l.from = between(l.from, to, met.part);
    // Some way on is kept even where nothing was gained, or a corner would hold it for ever.
    l.moved_ms +=
        std::max(1, static_cast<int32_t>(static_cast<float>(now_ms - l.moved_ms) * met.part));
    if (met.part >= 1) break;
    const float into = dot(l.way, met.normal);
    l.way = unit(along(l.way, met.normal, -laws.wall_turn * into));
    l.speed = std::min(laws.wall_most, l.speed * 0.5f * (0.25f + 0.375f * (into + 1)));
    l.facing = l.way;
  }
  l.at = place(l, rises, now_ms);
  l.age = static_cast<float>(l.moved_ms - l.born_ms) / static_cast<float>(l.gone_ms - l.born_ms);
  return true;
}

void move_all(RtcwFire& fire, int32_t now_ms, const RtcwFlameSweep& sweep) {
  for (Stream& s : fire.streams) {
    std::erase_if(s.licks, [&](const Lick& l) {
      return now_ms > l.gone_ms || (s.pilot && now_ms - l.born_ms > l.young_ms);
    });
    size_t out = 0;  // those before it have gone out
    for (size_t n = 0; n < s.licks.size(); ++n) {
      Lick& l = s.licks[n];
      const int32_t grown = l.born_ms + l.young_ms;
      if (l.swelled_ms < grown && now_ms >= grown) swell(fire.laws, l, grown);
      swell(fire.laws, l, now_ms);
      if (!move(fire.laws, l, s.pilot, s.entity, now_ms, sweep)) out = n + 1;
    }
    s.licks.erase(s.licks.begin(), s.licks.begin() + static_cast<std::ptrdiff_t>(out));
  }
  // A pilot flame goes out as the fire starts.
  std::erase_if(fire.streams,
                [](const Stream& s) { return s.licks.empty() || (s.pilot && !s.fed); });
}

}  // namespace

RtcwFireLaws rtcw_fire_laws(RtcwRelease release) {
  if (release == RtcwRelease::kSingle) return {};
  constexpr float kUnbound = 1e9f;
  return {.single = false,
          .range = 2500,
          .leaves = 1200,
          .slows = 2400,
          .jet = 130,
          .pilot_jet = 0.1f,
          .swells_in = 0.3f,
          .wall_turn = 2,
          .wall_most = kUnbound,
          .pace_least = 0.5f,
          .size_least = 0,
          .pilot_pace = 4.5f,
          .most_at_once = 50,
          .moves_ms = 0,
          .passes = 0,
          .meets_water = true};
}

// The range, and a little, at the speed it leaves with.
float rtcw_lick_life(const RtcwFireLaws& laws) {
  constexpr float kPastRange = 50;
  return (laws.range + kPastRange) / laws.leaves * 1000;
}

void rtcw_fire_step(RtcwFire& fire, std::span<const RtcwNozzle> nozzles, int32_t now_ms,
                    ge::core::Rng& dice, const RtcwFlameSweep& sweep) {
  if (now_ms < fire.now_ms) fire.streams.clear();
  fire.now_ms = now_ms;
  for (Stream& s : fire.streams) s.held = false;
  for (const RtcwNozzle& n : nozzles) feed(fire, n, now_ms, dice, sweep);
  move_all(fire, now_ms, sweep);
}

RtcwBreath rtcw_zombie_breath(const RtcwEntityState& zombie, int32_t now_ms) {
  constexpr int32_t kBurnsWithin = 1, kBreathesOut = 0x10000, kTakesIn = 500;
  constexpr int32_t kEvery = 1000, kBurst = 200;
  if (zombie.frame != kBurnsWithin) return {};
  if (zombie.time >= now_ms) {
    const bool burst = (now_ms + zombie.number * 100) % kEvery <= kBurst;
    return {.burns = burst, .force = burst ? 0.4f : 0.1f};
  }
  const bool out =
      (zombie.flags & kBreathesOut) != 0 && now_ms - zombie.effect_times[2] >= kTakesIn;
  return out ? RtcwBreath{.burns = true, .force = 0.3f} : RtcwBreath{};
}

bool rtcw_level_fire(const RtcwEntityState& told, const std::array<float, 3>& angles,
                     RtcwNozzle& out) {
  const bool trap = told.type == kRtcwTypeFireTrap;
  if (trap && (told.flags & kRtcwFlagBurns) == 0) return false;
  out = {.entity = told.number, .burns = true, .force = trap ? 0.6f : 1.0f};
  std::copy_n(trap ? told.origin : told.pos.base, 3, out.at.begin());
  // An emitter hung on a tag is told its turns in the tag's own order.
  const float(&set)[3] = told.apos.base;
  const V3 turned = trap ? V3{set[0], set[1], set[2]} : V3{angles[1], angles[0], angles[2]};
  out.way = out.facing = ge::gen3::figure_axes(turned.data())[0];
  return true;
}

}  // namespace ge::classic
