// A model's feet found and posed (feet.hpp).
//
// ge:summary Finds a model's feet: the standing frames, the points that tread, the sides
// ge:keywords feet find_feet foot_in upright-frames tread sides fore-hind percentile
// ge:skill morph
// ge:test tests/morph_feet_test.cpp
#include "morph/feet.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace ge::morph {

namespace {

constexpr float kStandsShare = 0.75f;  // of the usual height: a frame shorter than this lies down
constexpr float kTreadShare = 0.1f;    // of the height: a point this near the floor treads
constexpr float kOften = 0.3f;         // the share of the standing frames it does so in
constexpr float kPadShare = 0.05f;     // of the height: how deep the part under a foot's middle is
constexpr float kBunchesShare = 0.3f;  // of the height: fore and hind feet lie further apart

struct Span {
  float lo = std::numeric_limits<float>::max(), hi = std::numeric_limits<float>::lowest();
  void take(float v) { lo = std::min(lo, v), hi = std::max(hi, v); }
};

// The value `share` of the way up `v` in order.
float ranked(std::vector<float> v, double share) {
  const auto at = v.begin() + std::ptrdiff_t(share * double(v.size() - 1));
  std::nth_element(v.begin(), at, v.end());
  return *at;
}

struct Tread {
  uint32_t point = 0;
  float ahead = 0, side = 0;  // where it keeps on average
};

// `side`'s points cut at the widest gap along the body when that is wide enough for two feet.
void add_side(std::vector<Tread> side, float gap_wanted, std::vector<Foot>& out) {
  std::ranges::sort(side, {}, &Tread::ahead);
  size_t cut = 0;
  float widest = gap_wanted;
  for (size_t i = 1; i < side.size(); ++i) {
    const float gap = side[i].ahead - side[i - 1].ahead;
    if (gap > widest) widest = gap, cut = i;
  }
  for (const auto& [from, to] : {std::pair{size_t{0}, cut}, std::pair{cut, side.size()}}) {
    if (to <= from) continue;
    Foot foot;
    for (size_t i = from; i < to; ++i) foot.points.push_back(side[i].point);
    out.push_back(std::move(foot));
  }
}

}  // namespace

Feet find_feet(std::span<const std::span<const float>> frames, const FeetAxes& axes) {
  Feet none;
  if (frames.size() < 2 || frames[0].size() < 6) return none;
  const size_t points = frames[0].size() / 3;
  const auto up = size_t(axes.up), side = size_t(axes.side), ahead = size_t(axes.ahead);
  std::vector<float> floors(frames.size()), heights(frames.size());
  for (size_t f = 0; f < frames.size(); ++f) {
    if (frames[f].size() != frames[0].size()) return none;
    Span s;
    for (size_t v = 0; v < points; ++v) s.take(frames[f][size_t(v) * 3 + up]);
    floors[f] = s.lo;
    heights[f] = s.hi - s.lo;
  }
  const float usual = ranked(heights, 0.5);
  if (usual <= 0) return none;
  std::vector<size_t> standing;
  for (size_t f = 0; f < frames.size(); ++f)
    if (heights[f] >= kStandsShare * usual) standing.push_back(f);

  std::vector<Tread> left, right;
  for (size_t v = 0; v < points; ++v) {
    size_t treads = 0;
    Tread t{uint32_t(v), 0, 0};
    for (const size_t f : standing) {
      const float* p = frames[f].data() + v * 3;
      treads += p[up] - floors[f] <= kTreadShare * usual;
      t.ahead += p[ahead];
      t.side += p[side];
    }
    if (float(treads) < kOften * float(standing.size())) continue;
    t.ahead /= float(standing.size());
    t.side /= float(standing.size());
    (t.side > 0 ? left : right).push_back(t);
  }
  if (left.empty() || right.empty()) return none;

  Feet out;
  out.height = usual;
  std::vector<Foot> lefts, rights;
  add_side(std::move(left), kBunchesShare * usual, lefts);
  add_side(std::move(right), kBunchesShare * usual, rights);
  for (size_t i = 0; i < std::max(lefts.size(), rights.size()); ++i) {
    if (i < lefts.size()) out.feet.push_back(std::move(lefts[i]));
    if (i < rights.size()) out.feet.push_back(std::move(rights[i]));
  }
  std::vector<float> low;
  low.reserve(standing.size());
  for (const size_t f : standing) low.push_back(floors[f]);
  out.ground = ranked(low, 0.25);
  for (Foot& foot : out.feet) {
    low.clear();
    for (const size_t f : standing) {
      Span s;
      for (const uint32_t v : foot.points) s.take(frames[f][size_t(v) * 3 + up]);
      low.push_back(s.lo);
    }
    foot.sole = ranked(low, 0.1);
  }
  return out;
}

FootPose foot_in(const Feet& feet, size_t f, const float* a, const float* b, float blend,
                 const FeetAxes& axes) {
  const Foot& foot = feet.feet[f];
  const auto up = size_t(axes.up);
  const auto place = [&](uint32_t v, size_t k) {
    const float from = a[size_t(v) * 3 + k];
    return blend > 0 ? from + (b[size_t(v) * 3 + k] - from) * blend : from;
  };
  float lowest = std::numeric_limits<float>::max();
  for (const uint32_t v : foot.points) lowest = std::min(lowest, place(v, up));
  FootPose out;
  float n = 0;
  for (const uint32_t v : foot.points) {
    if (place(v, up) > lowest + kPadShare * feet.height) continue;
    for (size_t k = 0; k < 3; ++k) out.at[k] += place(v, k);
    ++n;
  }
  for (float& c : out.at) c /= n;
  out.at[up] = lowest;
  out.lift = std::max(0.0f, lowest - foot.sole);
  return out;
}

}  // namespace ge::morph
