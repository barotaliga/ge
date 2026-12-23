// The fire of rtcw_flames.hpp: what of each jet of flames shows.
//
// ge:summary How flames are joined, left out behind one another and drawn
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_flames flamethrower fire stream jet flame
// ge:skill render
// ge:test tests/rtcw_flames_test.cpp
#include "shooters_edge/rtcw/client/rtcw_flames.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/libm/libm.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

namespace sh = ge::shooter;
using V3 = std::array<float, 3>;

constexpr size_t kPictures = 45;
// How alike two flames are that join: near each other for their size, by the age; and pictures the
// eye may stand in, a frame. The campaign's, a match's.
struct Joining {
  float young, near;
  double within;  // s
  float same_way;
  int32_t most_covering;
};
constexpr Joining kJoining[] = {{0.2f, 0.2f, 0.05, 0.999f, 3}, {0.1f, 0.35f, 0.1, 0.99f, 9}};

float dot(const V3& a, const V3& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
V3 along(const V3& from, const V3& way, float far) {
  return {from[0] + way[0] * far, from[1] + way[1] * far, from[2] + way[2] * far};
}
V3 minus(const V3& a, const V3& b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }
float length(const V3& v) { return std::sqrt(dot(v, v)); }

// A flame as this frame shows it.
struct Lick {
  V3 at{}, way{};
  double lit = 0;   // s
  float lived = 0;  // s
  float size = 0;
  float age = 0;   // 0 .. 1 of its life
  float roll = 0;  // degrees
};

// How a flame is turned to the eye: its own all its life, and no two neighbours alike.
float roll_of(double lit) {
  const auto n = static_cast<uint32_t>(static_cast<int64_t>(lit * 1e5));
  return static_cast<float>((n * 2654435761u >> 8) % 359u) - 179;
}

Lick lick_of(const sh::FlameLaw& law, const sh::Flame& f) {
  const float lived = sh::flame_age(f);
  return {.at = {f.at.x, f.at.y, f.at.z},
          .way = {f.way.x, f.way.y, f.way.z},
          .lit = f.lit,
          .lived = lived,
          .size = sh::flame_width(law, f),
          .age = lived / sh::flame_life(law, f.force),
          .roll = roll_of(f.lit)};
}

// One jet as it is drawn, from the nozzle on.
class Picture {
 public:
  Picture(RtcwFlames& flames, sh::FlameJet& jet, const RtcwGlowEye& eye, int32_t now_ms,
          int32_t& covering)
      : flames_(flames),
        j_(jet),
        eye_(eye),
        now_ms_(now_ms),
        covering_(covering),
        pilot_(gc::rtcw_is_pilot(flames.fire, jet)),
        young_(gc::rtcw_flame_young(jet.law)) {
    for (const sh::Flame& f : jet.flames) licks_.push_back(lick_of(jet.law, f));
  }

  void draw() {
    if (j_.open) {  // the jet always starts at the nozzle
      const sh::FlameNozzle& n = j_.told;
      lay(lick_of(j_.law, sh::light_flame(j_.law, n.at, n.way, n.look, n.force, j_.told_at)),
          false);
    }
    for (size_t n = licks_.size(); n-- > 0;) {
      const float lived = licks_[n].lived;
      const bool jet = j_.open && young_ * 2 > lived && lay(licks_[n], n == 0);
      if (pilot_ || lived * 5 <= young_) continue;
      while (!jet && n > 0 && lie_together(licks_[n], licks_[n - 1])) join(n), --n;
      const Lick& left = licks_[n];
      if (flames_.fire.laws.single && drew_ && hidden(left)) continue;
      const float first = 0.2f * young_;
      put(left, (lived - first) / (j_.law.life - first));
      drew_ = true, last_ = left.at;
    }
    for (RtcwRibbon* r : {&cone_, &jet_})
      if (r->joints.size() > 1) finish(*r);
  }

 private:
  // On the jet and the cone, unless it is too near the last one there or behind it. `end`: the
  // jet's far one.
  bool lay(const Lick& l, bool end) {
    if (laid_ && !end) {
      const V3 off = minus(l.at, laid_at_);
      if (length(off) < l.size / 2 || dot(off, l.way) < 0) return false;
    }
    laid_ = true, laid_at_ = l.at;
    if (young_ > l.lived * 3) add(cone_, l.at, l.size * (pilot_ ? 2.0f : 1.0f), 1);
    if (pilot_) return false;
    // The jet fades in off the nozzle and out as its flames take over.
    const float part = l.lived / 1.3f / young_;
    float strength = part < 0.2f ? part / 0.2f : std::min(1.0f, (1 - part) / 0.05f);
    if (end) strength = 0;
    if (strength <= 0 && strength_ <= 0) return false;
    strength_ = std::max(0.0f, strength);
    const float most = j_.law.widest * sh::weakened(j_.law.widest_weak, j_.told.force);
    add(jet_, l.at, std::min(l.size / 2, most / 4), strength_);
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

  bool lie_together(const Lick& l, const Lick& older) const {
    const Joining& j = kJoining[flames_.fire.laws.single ? 0 : 1];
    return length(minus(l.at, older.at)) < (j.young + (1 - j.young) * l.age) * l.size * j.near &&
           std::fabs(l.size - older.size) < 40 && l.lit - older.lit < j.within &&
           dot(l.way, older.way) > j.same_way;
  }

  // The older one goes on in the newer one's stead.
  void join(size_t newer) {
    const Lick was = licks_[newer];
    Lick& kept = licks_[newer - 1];
    kept.roll = was.roll, kept.at = was.at, kept.age = was.age;
    const auto at = static_cast<std::ptrdiff_t>(newer);
    licks_.erase(licks_.begin() + at);
    j_.flames.erase(j_.flames.begin() + at);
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
    const int32_t most = kJoining[flames_.fire.laws.single ? 0 : 1].most_covering;
    if (covers && covering_++ >= most) return;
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
  sh::FlameJet& j_;
  const RtcwGlowEye& eye_;
  int32_t now_ms_;
  int32_t& covering_;
  bool pilot_;
  float young_;              // s
  std::vector<Lick> licks_;  // `j_`'s flames, one each
  RtcwRibbon cone_, jet_;
  bool laid_ = false, drew_ = false;
  V3 laid_at_{}, last_{};
  float strength_ = 1;
};

// The pilot flame's faint blue light, in the middle of its fire.
void light(RtcwFlames& flames, const sh::FlameJet& jet, int32_t now_ms) {
  constexpr float kLeast = 80, kMost = 500;
  V3 middle{};
  float all = 0;
  for (const sh::Flame& f : jet.flames) {
    const float size = sh::flame_width(jet.law, f);
    middle = along(middle, {f.at.x, f.at.y, f.at.z}, size), all += size;
  }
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
                      const RtcwGlowEye& eye, int32_t now_ms, const RtcwFlameSweep& sweep) {
  flames.shown.clear(), flames.ribbons.clear(), flames.lights.clear();
  gc::rtcw_fire_step(flames.fire, nozzles, now_ms, sweep);
  int32_t covering = 0;
  for (sh::FlameJet& j : flames.fire.jets) {
    Picture(flames, j, eye, now_ms, covering).draw();
    if (gc::rtcw_is_pilot(flames.fire, j)) light(flames, j, now_ms);
  }
}

}  // namespace shooters_edge::client
