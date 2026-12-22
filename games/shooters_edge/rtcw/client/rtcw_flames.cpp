// The fire of rtcw_flames.hpp: licks fed, moved and swelled, then what of each stream shows.
//
// ge:summary How licks of fire are fed, pushed, turned by walls, joined and drawn
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_flames flamethrower fire stream jet lick
// ge:skill render
// ge:test tests/rtcw_flames_test.cpp
#include "shooters_edge/rtcw/client/rtcw_flames.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/libm/libm.hpp"

namespace shooters_edge::client {

namespace {

using V3 = std::array<float, 3>;
using Lick = RtcwFlames::Lick;
using Stream = RtcwFlames::Stream;

constexpr float kLeaves = 950;     // units a second, at the nozzle
constexpr float kLeastSpeed = 60;  // of one still on its way
constexpr float kOnWall = 20;      // the most along a wall
constexpr float kApart = 4;        // units between two licks as they leave
constexpr int32_t kMostAtOnce = 30;
constexpr float kSwells = 140, kWidest = 200;
constexpr int32_t kYoungMs = 242;  // 230 units at the first speed
constexpr int32_t kPushEvery = 50, kMoveEvery = 20;
constexpr float kPastRange = 50;
constexpr size_t kPictures = 45;
constexpr int32_t kMostCovering = 3;  // pictures the eye stands in, a frame

float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 along(const V3& from, const V3& way, float far) {
  return {from[0] + way[0] * far, from[1] + way[1] * far, from[2] + way[2] * far};
}
V3 minus(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
float length(const V3& v) { return std::sqrt(dot(v, v)); }
V3 unit(const V3& v) {
  const float n = length(v);
  return n > 0 ? along({}, v, 1 / n) : v;
}
V3 between(const V3& a, const V3& b, float part) { return along(along({}, a, 1 - part), b, part); }
float seconds(int32_t ms) { return static_cast<float>(ms) * 0.001f; }

// A gun's lick lives this long: the range, and a little, at the speed it leaves with.
float life_ms(const RtcwFlames& flames) { return (flames.range + kPastRange) / kLeaves * 1000; }

Lick new_lick(const RtcwFlames& flames, const RtcwNozzle& n, const V3& at, const V3& way,
              int32_t born_ms, int32_t now_ms, ge::core::Rng& dice) {
  Lick l;
  l.born_ms = l.moved_ms = l.swelled_ms = born_ms;
  l.gone_ms = born_ms + static_cast<int32_t>(life_ms(flames) / (0.5f + 0.5f * n.force));
  l.from = l.at = at;
  l.way = way;
  l.facing = n.facing;
  const float pace = 0.3f + 0.7f * n.force;
  l.speed = kLeaves * pace;
  l.size = n.force;
  l.most = std::min(kWidest, kSwells * pace);
  l.young_ms = n.burns ? kYoungMs : kYoungMs / 2;
  l.slowed_ms = l.pushed_ms = now_ms;
  l.roll = static_cast<float>(ge::core::range(dice, -179, 179));
  return l;
}

// The licks that left the nozzle since the last frame, each from where it then was.
void feed(RtcwFlames& flames, const RtcwNozzle& n, int32_t now_ms, ge::core::Rng& dice,
          const RtcwFlameSweep& sweep) {
  Stream* stream = nullptr;
  for (Stream& s : flames.streams)
    if (s.entity == n.entity && s.fed) stream = &s;
  if (stream != nullptr && (stream->pilot == n.burns || stream->licks.empty())) {
    stream->fed = false;
    stream = nullptr;
  }
  if (stream == nullptr) {
    if (sweep(n.at, n.at, n.entity).stuck) return;
    stream = &flames.streams.emplace_back();
    stream->entity = n.entity;
    stream->pilot = !n.burns;
    stream->licks.push_back(new_lick(flames, n, n.at, n.way, now_ms, now_ms, dice));
  } else if (const int32_t from = stream->licks.back().born_ms; now_ms > from) {
    const auto gap = static_cast<float>(now_ms - from);
    const float every = std::max(1000 * (n.burns ? 1.0f : 0.5f) * kApart / (kLeaves * n.force),
                                 gap / static_cast<float>(kMostAtOnce));
    const auto leave = static_cast<int32_t>(gap / every);
    for (int32_t k = 1; k <= leave; ++k) {
      // The last leaves right now, so the jet always starts at the nozzle.
      const float when = k == leave ? gap : every * static_cast<float>(k), part = when / gap;
      const V3 at = between(stream->last.at, n.at, part);
      if (sweep(at, at, n.entity).stuck) {
        stream->fed = false;
        return;
      }
      stream->licks.push_back(new_lick(flames, n, at, unit(between(stream->last.way, n.way, part)),
                                       from + static_cast<int32_t>(when), now_ms, dice));
    }
  }
  stream->fed = true;
  stream->held = n.burns;
  stream->last = n;
  // The fire behind pushes on what left while its holder looked the same way.
  constexpr float kSame = 0.99f;
  for (Lick& l : stream->licks) {
    if (now_ms - l.pushed_ms <= kPushEvery) continue;
    const float held = seconds(now_ms - std::exchange(l.pushed_ms, now_ms));
    const float same = (dot(n.facing, l.facing) - kSame) / (1 - kSame);
    if (same < 0) continue;
    l.speed = std::max(kLeastSpeed, l.speed + 0.5f * held * kLeaves * same * same * same * same);
  }
}

void swell(const RtcwFlames& flames, Lick& l, int32_t to_ms) {
  const bool young = l.swelled_ms - l.born_ms < l.young_ms;
  const float a_ms = young ? kSwells / life_ms(flames) : l.most / life_ms(flames) / 0.6f;
  if (l.size < l.most)
    l.size = std::min(l.most, l.size + a_ms * static_cast<float>(to_ms - l.swelled_ms));
  l.swelled_ms = to_ms;
}

V3 place(const Lick& l, bool pilot, int32_t now_ms) {
  V3 at = along(l.from, l.way, l.speed * seconds(now_ms - l.moved_ms));
  constexpr float kRises = 150;
  const float lived = seconds(now_ms - l.born_ms);
  if (pilot) at[2] += kRises * lived * lived;
  return at;
}

void move(Lick& l, bool pilot, int32_t entity, int32_t now_ms, const RtcwFlameSweep& sweep) {
  if (l.speed > 1 && now_ms - l.slowed_ms > kPushEvery) {
    l.speed = std::max(kLeastSpeed, l.speed - kLeaves * seconds(now_ms - l.slowed_ms));
    l.slowed_ms = now_ms;
  }
  constexpr float kPasses = 0.4f;  // the young go through what they begin in
  while (l.speed > 1 && now_ms - l.moved_ms > kMoveEvery) {
    const V3 to = place(l, pilot, now_ms);
    RtcwFlameMet met = sweep(l.from, to, entity);
    if (met.stuck) {
      if (l.age >= kPasses) {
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
    l.way = unit(along(l.way, met.normal, -1.3f * into));
    l.speed = std::min(kOnWall, l.speed * 0.5f * (0.25f + 0.375f * (into + 1)));
    l.facing = l.way;
  }
  l.at = place(l, pilot, now_ms);
  l.age = static_cast<float>(l.moved_ms - l.born_ms) / static_cast<float>(l.gone_ms - l.born_ms);
}

void move_all(RtcwFlames& flames, int32_t now_ms, const RtcwFlameSweep& sweep) {
  for (Stream& s : flames.streams) {
    std::erase_if(s.licks, [&](const Lick& l) {
      return now_ms > l.gone_ms || (s.pilot && now_ms - l.born_ms > l.young_ms);
    });
    for (Lick& l : s.licks) {
      const int32_t grown = l.born_ms + l.young_ms;
      if (l.swelled_ms < grown && now_ms >= grown) swell(flames, l, grown);
      swell(flames, l, now_ms);
      move(l, s.pilot, s.entity, now_ms, sweep);
    }
  }
  // A pilot flame goes out as the fire starts.
  std::erase_if(flames.streams,
                [](const Stream& s) { return s.licks.empty() || (s.pilot && !s.fed); });
}

// One stream as it is drawn, from the nozzle on.
class Picture {
 public:
  Picture(RtcwFlames& flames, Stream& stream, const RtcwGlowEye& eye, int32_t now_ms,
          int32_t& covering)
      : flames_(flames), s_(stream), eye_(eye), now_ms_(now_ms), covering_(covering) {}

  void draw() {
    const int32_t newest = s_.fed && s_.held ? s_.licks.back().born_ms : now_ms_;
    for (size_t n = s_.licks.size(); n-- > 0;) {
      Lick& l = s_.licks[n];
      const int32_t lived = newest - l.born_ms;
      if (!s_.pilot && l.speed < 1) {
        put(l, l.age);
        continue;
      }
      const bool jet = s_.fed && l.young_ms * 2 > lived && lay(n, lived);
      if (s_.pilot || lived * 5 <= l.young_ms) continue;
      while (!jet && n > 0 && lie_together(s_.licks[n], s_.licks[n - 1])) join(n), --n;
      Lick& left = s_.licks[n];
      if (drew_ && hidden(left)) continue;
      const float first = 0.2f * static_cast<float>(left.young_ms);
      put(left, (static_cast<float>(lived) - first) / (life_ms(flames_) - first));
      drew_ = true, last_ = left.at;
    }
    for (RtcwRibbon* r : {&cone_, &jet_})
      if (r->joints.size() > 1) finish(*r);
  }

 private:
  // On the jet and the cone, unless it is too near the last one there or behind it.
  bool lay(size_t n, int32_t lived) {
    const Lick& l = s_.licks[n];
    if (n > 0 && laid_ && n + 1 < s_.licks.size()) {
      const V3 off = minus(l.at, laid_at_);
      if (length(off) < l.size / 2 || dot(off, l.way) < 0) return false;
    }
    laid_ = true, laid_at_ = l.at;
    if (l.young_ms > lived * 3) add(cone_, l.at, l.size * (s_.pilot ? 2.0f : 1.0f), 1);
    if (s_.pilot) return false;
    // The jet fades in off the nozzle and out as its licks take over.
    const float part = static_cast<float>(lived) / 1.3f / static_cast<float>(l.young_ms);
    float strength = part < 0.2f ? part / 0.2f : std::min(1.0f, (1 - part) / 0.05f);
    if (n == 0) strength = 0;
    if (strength <= 0 && strength_ <= 0) return false;
    strength_ = std::max(0.0f, strength);
    add(jet_, l.at, std::min(l.size / 2, l.most / 4), strength_);
    return true;
  }

  void add(RtcwRibbon& ribbon, const V3& at, float wide, float strength) const {
    RtcwRibbon::Joint& j = ribbon.joints.emplace_back();
    std::ranges::copy(at, std::begin(j.at));
    j.made_ms = now_ms_;
    j.wide = j.widened = wide;
    j.strength = j.faded = strength;
  }

  // Pictures along them: the jet's runs on and on, the cone's is drawn out once.
  void finish(RtcwRibbon& r) const {
    const bool jet = &r == &jet_;
    constexpr float kJetLong = 100, kConeFrom = 0.05f;
    r.look = jet ? RtcwRibbonLook::kJet : RtcwRibbonLook::kCone;
    float far = 0;
    for (size_t i = 0; i < r.joints.size(); ++i) {
      if (i > 0) {
        V3 step{};
        for (size_t k = 0; k < 3; ++k) step[k] = r.joints[i].at[k] - r.joints[i - 1].at[k];
        far += length(step);
      }
      r.joints[i].along = far;
    }
    const float start = 3 * (1 - static_cast<float>(now_ms_ % 1000) * 0.001f);
    for (RtcwRibbon::Joint& j : r.joints)
      j.along = jet ? start + j.along / kJetLong
                    : kConeFrom + (1 - kConeFrom) * j.along / std::max(1.0f, far);
    std::ranges::reverse(r.joints);  // a ribbon's oldest joint is its first
    // Two blades of the jet lean apart, so it has a body from any side.
    constexpr float kLean = 0.3f;
    r.lean = jet ? kLean : 0;
    flames_.ribbons.push_back(r);
    if (!jet) return;
    r.lean = -kLean;
    flames_.ribbons.push_back(r);
  }

  static bool lie_together(const Lick& l, const Lick& older) {
    return length(minus(l.at, older.at)) < (0.2f + 0.8f * l.age) * l.size * 0.2f &&
           std::fabs(l.size - older.size) < 40 && l.born_ms - older.born_ms < 50 &&
           dot(l.way, older.way) > 0.999f;
  }

  // The older one goes on in the newer one's stead.
  void join(size_t newer) {
    const Lick was = s_.licks[newer];
    Lick& kept = s_.licks[newer - 1];
    kept.roll = was.roll, kept.at = was.at, kept.age = was.age, kept.facing = was.facing;
    s_.licks.erase(s_.licks.begin() + static_cast<std::ptrdiff_t>(newer));
  }

  // So close to the last one drawn, as the eye sees it, that it would add nothing.
  bool hidden(const Lick& l) const {
    const V3 to_eye = minus({eye_.at[0], eye_.at[1], eye_.at[2]}, last_),
             to_it = minus(l.at, last_);
    const float seen = length(to_eye), off = length(to_it);
    if (off <= 0) return true;
    const float across = 1 - std::fabs(dot(to_eye, to_it)) / std::max(1e-3f, seen * off);
    return seen / l.size * off * (0.1f + 0.9f * across) < 2 * std::min(1.0f, l.size / 30);
  }

  void put(const Lick& l, float part) {
    const float half = std::max(6.0f, l.size / 2);
    float ahead = 0;
    for (size_t i = 0; i < 3; ++i) ahead += (l.at[i] - eye_.at[i]) * eye_.axes[0][i];
    if (ahead <= 0) return;
    const bool covers = ahead < l.size * 0.6f;
    if (covers && covering_++ >= kMostCovering) return;
    constexpr double kDegree = 0.017453292519943295;
    constexpr float kFlat = 1 / 1.481f;
    const int32_t squared = static_cast<int32_t>(l.roll) / 90 * 90;  // to the nearest side
    const double turn =
        static_cast<double>(covers ? static_cast<float>(squared) : l.roll) * kDegree;
    const auto c = static_cast<float>(ge::core::libm::cos(turn));
    const auto s = static_cast<float>(ge::core::libm::sin(turn));
    RtcwFlames::Shown& out = flames_.shown.emplace_back();
    constexpr float kSides[4][2] = {{1, -1}, {-1, -1}, {-1, 1}, {1, 1}};  // left, up
    for (size_t n = 0; n < 4; ++n) {
      const float side = kSides[n][0] * half, rise = kSides[n][1] * half * (covers ? 1 : kFlat);
      const float left = side * c - rise * s, up = side * s + rise * c;
      for (size_t i = 0; i < 3; ++i)
        out.corners[n][i] = l.at[i] + left * eye_.axes[1][i] + up * eye_.axes[2][i];
    }
    out.picture = static_cast<size_t>(std::clamp(part, 0.0f, 0.999f) * kPictures);
  }

  RtcwFlames& flames_;
  Stream& s_;
  const RtcwGlowEye& eye_;
  int32_t now_ms_;
  int32_t& covering_;
  RtcwRibbon cone_, jet_;
  bool laid_ = false, drew_ = false;
  V3 laid_at_{}, last_{};
  float strength_ = 1;
};

// The pilot flame's faint blue light, in the middle of its fire.
void light(RtcwFlames& flames, const Stream& s, int32_t now_ms) {
  constexpr float kLeast = 80, kMost = 500;
  V3 middle{};
  float all = 0;
  for (const Lick& l : s.licks) middle = along(middle, l.at, l.size), all += l.size;
  if (all <= 0) return;
  const double t = static_cast<double>(now_ms);
  const auto waves =
      static_cast<float>(ge::core::libm::sin(t / 50.0) * ge::core::libm::cos(t / 43.0));
  const float size = std::clamp(all, kLeast, kMost) * (1 + 0.2f * waves);
  RtcwTrailLight& out = flames.lights.emplace_back();
  std::ranges::copy(along({}, middle, 1 / all), std::begin(out.at));
  out.colour[2] = 0.5f * std::min(1.0f, size / kMost);
  out.reach = 90 + std::min(kLeast, size);
}

}  // namespace

std::vector<std::string> rtcw_flame_pictures() {
  std::vector<std::string> names;
  names.reserve(kPictures + kRtcwConePictures);
  for (size_t n = 1; n <= kPictures; ++n) names.push_back("flamethrowerFire" + std::to_string(n));
  for (size_t n = 1; n <= kRtcwConePictures; ++n)
    names.push_back("nozzleFlame" + std::to_string(n));
  return names;
}

size_t rtcw_cone_picture(int32_t now_ms) {
  const auto n = static_cast<size_t>(std::max(0, now_ms) / 50);
  return kPictures + (n + n / 2) % kRtcwConePictures;
}

void step_rtcw_flames(RtcwFlames& flames, std::span<const RtcwNozzle> nozzles,
                      const RtcwGlowEye& eye, int32_t now_ms, ge::core::Rng& dice,
                      const RtcwFlameSweep& sweep) {
  flames.shown.clear(), flames.ribbons.clear(), flames.lights.clear();
  if (now_ms < flames.now_ms) flames.streams.clear();
  flames.now_ms = now_ms;
  for (Stream& s : flames.streams) s.held = false;
  for (const RtcwNozzle& n : nozzles) feed(flames, n, now_ms, dice, sweep);
  move_all(flames, now_ms, sweep);
  int32_t covering = 0;
  for (Stream& s : flames.streams) {
    Picture(flames, s, eye, now_ms, covering).draw();
    if (s.pilot) light(flames, s, now_ms);
  }
}

}  // namespace shooters_edge::client
