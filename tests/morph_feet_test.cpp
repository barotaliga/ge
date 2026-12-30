// A model's feet found from its frames (kits/morph/feet.hpp), on made figures: a person who runs on
// two legs, a beast on four, and things that stand on nothing.
//
// ge:summary Tests finding a model's feet and where each is in a pose
// ge:keywords test morph feet find_feet foot_in lift left right hind lying
// ge:skill morph testing
#include <cmath>
#include <span>
#include <vector>

#include "check.hpp"
#include "morph/feet.hpp"

namespace mo = ge::morph;

namespace {

constexpr int kFrames = 12;

using Frames = std::vector<std::vector<float>>;

std::vector<std::span<const float>> spans(const Frames& f) { return {f.begin(), f.end()}; }

void foot(std::vector<float>& p, float ahead, float side, float up) {
  p.insert(p.end(), {ahead - 3, side, up, ahead + 3, side, up, ahead, side, up + 2});
}

// Legs at `leg_at` (ahead, side), each lifted 8 for half the run, neighbours in turn, under a body
// 50 tall; then `lying` frames on its back.
Frames runner(std::span<const float[2]> leg_at, int lying = 0) {
  Frames out;
  for (int f = 0; f < kFrames; ++f) {
    std::vector<float> p;
    for (size_t leg = 0; leg < leg_at.size(); ++leg) {
      const double turn = 2 * 3.14159265 * (double(f) / kFrames + (leg % 2 == 0 ? 0 : 0.5));
      foot(p, leg_at[leg][0] + float(6 * std::cos(turn)), leg_at[leg][1],
           -24 + float(std::max(0.0, 8 * std::sin(turn))));
    }
    p.insert(p.end(), {0, 0, 26, 2, 5, 10, 2, -5, 10});
    out.push_back(p);
  }
  for (int f = 0; f < lying; ++f) {
    std::vector<float> p = out[0];
    for (size_t v = 0; v < p.size(); v += 3) p[v] = p[v + 2], p[v + 2] = -24 + p[v + 1] * 0.2f;
    out.push_back(p);
  }
  return out;
}

constexpr float kTwo[2][2] = {{0, 6}, {0, -6}};
constexpr float kFour[4][2] = {{20, 6}, {20, -6}, {-20, -6}, {-20, 6}};

}  // namespace

TEST(a_person_has_a_left_and_a_right_foot) {
  const Frames f = runner(kTwo, 4);  // the frames of a death say nothing
  const mo::Feet feet = mo::find_feet(spans(f), mo::kFileAxes);
  CHECK(feet.feet.size() == 2);
  CHECK(std::abs(feet.ground + 24) < 0.5f);
  CHECK(std::abs(feet.height - 50) < 0.5f);
  const mo::FootPose left = mo::foot_in(feet, 0, f[3].data(), nullptr, 0, mo::kFileAxes);
  const mo::FootPose right = mo::foot_in(feet, 1, f[3].data(), nullptr, 0, mo::kFileAxes);
  CHECK(left.at[1] > 5 && right.at[1] < -5);
  CHECK(std::abs(left.lift - 8) < 0.01f && right.lift < 0.01f);
}

TEST(a_foot_between_two_frames_is_between_them) {
  const Frames f = runner(kTwo);
  const mo::Feet feet = mo::find_feet(spans(f), mo::kFileAxes);
  const mo::FootPose half = mo::foot_in(feet, 0, f[0].data(), f[3].data(), 0.5f, mo::kFileAxes);
  CHECK(std::abs(half.lift - 4) < 0.01f);
}

TEST(a_beast_has_four) {
  const Frames f = runner(kFour);
  const mo::Feet feet = mo::find_feet(spans(f), mo::kFileAxes);
  CHECK(feet.feet.size() == 4);
  int hind = 0;
  for (size_t i = 0; i < feet.feet.size(); ++i)
    hind += mo::foot_in(feet, i, f[0].data(), nullptr, 0, mo::kFileAxes).at[0] < 0;
  CHECK(hind == 2);
}

TEST(what_stands_on_nothing_has_none) {
  const Frames one(1, runner(kTwo)[0]);
  CHECK(mo::find_feet(spans(one), mo::kFileAxes).feet.empty());
  Frames line(4);  // no two sides
  for (auto& p : line) foot(p, 0, 0, 0), foot(p, 0, 0, 30);
  CHECK(mo::find_feet(spans(line), mo::kFileAxes).feet.empty());
}
