// The cues laid down and added up (faces.hpp).
//
// ge:summary direct_face lays a line's cues; face_at, limbs_at: every layer eased and added up
// ge:keywords movie face cue layer blink speech eyes ease direct_face face_at limbs_at
// ge:skill movie
// ge:test tests/movie_face_test.cpp
#include "movie/faces.hpp"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <utility>

#include "camera/transition.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::movie {
namespace {

using Kind = FaceWord::Kind;

constexpr double kTakes = 0.3;   // a look of the face, when the line says no time
constexpr double kDarts = 0.12;  // the eyes alone
constexpr double kBends = 0.5;   // a limb
constexpr double kBlink = 0.24;  // lids down and up
constexpr double kWink = 0.5;
constexpr double kEyesTurn = 32 * core::kPi / 180;  // an eye all the way to a side
constexpr double kEyesLift = 24 * core::kPi / 180;
constexpr double kJaw = 0.75;  // how far the loudest word opens it

double eased(Ease how, double t) {
  t = core::clamp(t, 0, 1);
  if (how == Ease::even) return t;
  if (how == Ease::sudden) return 1 - (1 - t) * (1 - t) * (1 - t) * (1 - t);
  return camera::smootherstep(t);
}

template <class Cue>
double share_of(const Plan& plan, const Cue& c, double t) {
  return c.seconds > 0 ? eased(c.ease, plan.since(c.from_s, t) / c.seconds) : 1;
}

// A cue in its place by time. One that ends an earlier `for` on the same thing is dropped when it
// would come later than this, and is not laid at all when another line has come in between.
template <class Cue, class Same>
void lay(std::vector<Cue>& list, Cue c, double began, const Same& same) {
  if (c.back) {
    for (const Cue& o : list)
      if (o.from_s > began && o.from_s <= c.from_s && same(o, c)) return;
  } else {
    std::erase_if(list, [&](const Cue& o) { return o.back && o.from_s > c.from_s && same(o, c); });
  }
  list.insert(std::ranges::upper_bound(list, c.from_s, {}, &Cue::from_s), std::move(c));
}

// Down and up, quicker down, with a moment shut.
double lids(double into, double takes) {
  const double k = into / takes;
  if (k <= 0 || k >= 1) return 0;
  if (k < 0.35) return camera::smootherstep(k / 0.35);
  return k < 0.5 ? 1 : 1 - camera::smootherstep((k - 0.5) / 0.5);
}

bool paired(ragdoll::PartKind part) {
  return part >= ragdoll::PartKind::upper_arm && part <= ragdoll::PartKind::toe;
}

uint32_t mixed(uint32_t v) {
  v = (v ^ (v >> 15)) * 0x2c1b3c6dU;
  v = (v ^ (v >> 12)) * 0x297a2d39U;
  return v ^ (v >> 15);
}

// The blinks nobody directs: one in each four seconds, no two as far apart.
double own_blinks(const ActorTrack& a, double into) {
  constexpr double kEvery = 4;
  const double slot = std::max(0.0, std::floor(into / kEvery));
  uint32_t who = 17;
  for (const char c : a.name) who = mixed(who + static_cast<uint8_t>(c));
  const double at = (mixed(who + static_cast<uint32_t>(slot)) % 1000) / 1000.0;
  return lids(into - slot * kEvery - 0.6 - at * (kEvery - 1.2), kBlink);
}

}  // namespace

void direct_face(const Plan& plan, ActorTrack& a, const Direction& d, const Aim& aim, double t) {
  const auto takes = [&](double own) { return d.seconds >= 0 ? d.seconds : own; };
  const auto same_face = [](const FaceCue& x, const FaceCue& y) {
    return x.word.layer == y.word.layer || y.word.kind == Kind::relax;
  };
  const auto same_limb = [](const LimbCue& x, const LimbCue& y) {
    return y.all || (x.sized == y.sized && x.to.part == y.to.part && x.to.side == y.to.side);
  };
  const auto limb = [&](LimbCue c, double began) {
    // Each side apart, so the left elbow can go back while the right stays.
    for (const int side : {1, -1, 0}) {
      const bool one_of_two = !c.all && paired(c.to.part);
      if (one_of_two ? side == 0 || (c.to.side != 0 && side != c.to.side) : side != 0) continue;
      LimbCue one = c;
      one.to.side = side;
      lay(a.limbs, one, began, same_limb);
    }
  };
  for (const FaceWord& w : d.face) {
    FaceCue c;
    c.from_s = t;
    c.word = w;
    c.aim = aim;
    c.ease = d.ease;
    c.seconds = takes(w.kind == Kind::blink  ? kBlink
                      : w.kind == Kind::wink ? kWink
                      : w.layer == "eyes"    ? kDarts
                                             : kTakes);
    lay(a.face, c, t, same_face);
    if (w.kind == Kind::relax) {
      LimbCue all;
      all.from_s = t, all.seconds = takes(kTakes), all.all = true, all.ease = d.ease;
      if (!a.limbs.empty()) limb(all, t);
    }
    if (d.lasts < 0 || (w.kind != Kind::set && w.kind != Kind::eyes_at)) continue;
    c.back = true;
    c.from_s = plan.after(t, c.seconds + d.lasts);
    c.word.kind = Kind::set, c.word.goal = {};
    lay(a.face, c, t, same_face);
  }
  for (const ragdoll::Bent& b : d.limbs) {
    LimbCue c;
    c.from_s = t, c.seconds = takes(kBends), c.to = b, c.sized = d.sized, c.ease = d.ease;
    limb(c, t);
    if (d.lasts < 0) continue;
    c.back = true;
    c.from_s = plan.after(t, c.seconds + d.lasts);
    c.to.flex = c.to.away = c.to.twist = 0, c.to.size = 1;
    limb(c, t);
  }
}

double mouth_at(const ActorTrack& a, double t, bool& speaking) {
  const auto it = std::ranges::upper_bound(a.speech, t, {}, &Speech::from_s);
  speaking = it != a.speech.begin() && t < (it - 1)->to_s;
  if (!speaking) return 0;
  const Speech& s = *(it - 1);
  const double into = t - s.from_s;
  if (!s.loudness.levels.empty()) {
    const double k = into * s.loudness.per_second;
    const size_t n = s.loudness.levels.size(), at = size_t(std::max(0.0, k));
    if (at >= n) return 0;
    const double a0 = double(s.loudness.levels[at]);
    return core::lerp(a0, double(s.loudness.levels[std::min(at + 1, n - 1)]), k - double(at));
  }
  // No voice: about five syllables a second, no two alike.
  const double beat = std::fabs(core::libm::sin(into * 15.7));
  return beat * (0.65 + 0.35 * core::libm::sin(into * 5.3 + 1)) *
         eased(Ease::gentle, (s.to_s - t) / 0.08);
}

face::Expression face_at(const Plan& plan, const ActorTrack& a, double t, double mouth,
                         const AsideAt& aside) {
  const Death* dead = a.dead(t);
  if (dead) t = dead->from_s;  // as it died
  std::vector<std::pair<std::string_view, face::Expression>> layers;
  double shut[2] = {0, 0};
  double awake = a.face.empty() ? -1 : a.face[0].from_s;  // from when it blinks of itself
  for (const FaceCue& c : a.face) {
    if (c.from_s > t) break;
    const double w = share_of(plan, c, t);
    const auto toward = [&](face::Expression& e, const face::Expression& goal) {
      e = face::add(face::add({}, e, 1 - w), goal, w);
    };
    switch (c.word.kind) {
      case Kind::blink:
      case Kind::wink:
        for (int i = 0; i < 2; i++)
          if (c.word.kind == Kind::blink || c.word.goal.lid[i] > 0)
            shut[i] = std::max(shut[i], lids(plan.since(c.from_s, t), c.seconds));
        awake = c.from_s;
        break;
      case Kind::stare:
        awake = -1;
        break;
      case Kind::relax:
        for (auto& l : layers) toward(l.second, {});
        if (awake < 0) awake = c.from_s;
        break;
      default: {
        face::Expression goal = c.word.goal;
        if (c.word.kind == Kind::eyes_at) {
          const Aside s = aside(c.aim);
          goal.look = core::clamp(s.left / kEyesTurn, -1, 1);
          goal.lift = core::clamp(s.up / kEyesLift, -1, 1);
        }
        const auto is = std::ranges::find(layers, std::string_view(c.word.layer),
                                          &std::pair<std::string_view, face::Expression>::first);
        toward(is == layers.end() ? layers.emplace_back(c.word.layer, face::Expression{}).second
                                  : is->second,
               goal);
      }
    }
  }
  face::Expression e;
  for (const auto& l : layers) e = face::add(e, l.second);
  e.open += kJaw * mouth;
  e = face::held(e);
  if (dead) return e;
  const double own = awake >= 0 ? own_blinks(a, plan.since(awake, t)) : 0;
  for (int i = 0; i < 2; i++) e.lid[i] = core::lerp(e.lid[i], 1, std::max(shut[i], own));
  return e;
}

std::vector<ragdoll::Bent> limbs_at(const Plan& plan, const ActorTrack& a, double t) {
  std::vector<ragdoll::Bent> out;
  if (const Death* d = a.dead(t)) t = d->from_s;
  for (const LimbCue& c : a.limbs) {
    if (c.from_s > t) break;
    const double w = share_of(plan, c, t);
    const auto ease = [&](ragdoll::Bent& b, const ragdoll::Bent& to, bool bend, bool size) {
      if (bend) {
        b.flex = core::lerp(b.flex, to.flex, w);
        b.away = core::lerp(b.away, to.away, w);
        b.twist = core::lerp(b.twist, to.twist, w);
      }
      if (size) b.size = core::lerp(b.size, to.size, w);
    };
    if (c.all) {
      for (ragdoll::Bent& b : out) ease(b, {}, true, true);
      continue;
    }
    auto is = std::ranges::find_if(
        out, [&](const ragdoll::Bent& b) { return b.part == c.to.part && b.side == c.to.side; });
    if (is == out.end()) {
      ragdoll::Bent b;
      b.part = c.to.part, b.side = c.to.side;
      is = out.insert(out.end(), b);
    }
    ease(*is, c.to, !c.sized, c.sized);
  }
  std::erase_if(out, [](const ragdoll::Bent& b) {
    return b.flex == 0 && b.away == 0 && b.twist == 0 && b.size == 1;
  });
  return out;
}

}  // namespace ge::movie
