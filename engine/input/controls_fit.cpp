// The search for the keys of a known path (controls_fit.hpp).
//
// ge:summary The beam search over keys: the game's step tried, scored against the path, kept
// ge:keywords controls-fit beam-search infer-keys score
// ge:skill input
// ge:test tests/input_controls_watch_test.cpp
#include "input/controls_fit.hpp"

#include <algorithm>
#include <utility>

#include "input/controls_watch.hpp"

namespace ge::input {
namespace {

// What a step costs beside its distance squared: the speed's difference, a key that changes (so
// noise in the path does not flutter the keys), and a jump, which a path nearly level never needs.
constexpr double kSpeed = 0.0025, kChange = 0.02, kJump = 0.02;
// Two bodies this alike lead to the same: the cheaper one is kept.
constexpr double kAlike = 0.05, kAlikeSpeed = 2.0;

double speed_apart(const ControlsPlace& a, const ControlsPlace& b) {
  double sum = 0;
  for (size_t i = 0; i < 3; i++) {
    const double d = a.velocity[i] - b.velocity[i];
    sum += d * d;
  }
  return sum;
}

bool alike(const FitBody& a, const FitBody& b) {
  return a.on_ground == b.on_ground && a.own == b.own && apart(a.place, b.place) < kAlike &&
         speed_apart(a.place, b.place) < kAlikeSpeed * kAlikeSpeed;
}

int changes(const FitKeys& a, const FitKeys& b) {
  return (a.forward != b.forward) + (a.side != b.side) +
         ((a.held & kWatchJump) != (b.held & kWatchJump));
}

}  // namespace

void ControlsFit::begin(const FitBody& body, FitStep step) {
  *this = {};
  step_ = std::move(step);
  beam_.push_back({body, {}, 0, -1});
}

void ControlsFit::step(const ControlsPlace& to, double seconds, uint32_t known, bool at_once) {
  tried_.clear();
  for (const Node& n : beam_) {
    FitBody from = n.body;
    from.place.angles = to.angles;
    for (int k = 0; k < 18; k++) {
      Node t;
      t.keys = {static_cast<int8_t>(k % 3 - 1), static_cast<int8_t>(k / 3 % 3 - 1),
                known | (k >= 9 ? kWatchJump : 0u)};
      t.body = step_(from, t.keys, seconds);
      const double off = apart(t.body.place, to);
      t.cost = n.cost + off * off + kSpeed * speed_apart(t.body.place, to) +
               kChange * changes(n.keys, t.keys) + (k >= 9 ? kJump : 0.0);
      t.from = n.from;
      tried_.push_back(t);
    }
  }
  std::ranges::stable_sort(tried_, {}, &Node::cost);
  beam_.clear();
  for (Node& t : tried_) {
    if (std::ranges::any_of(beam_, [&](const Node& b) { return alike(b.body, t.body); })) continue;
    trail_.push_back({t.from, t.keys});
    t.from = static_cast<int32_t>(trail_.size()) - 1;
    beam_.push_back(t);
    if (beam_.size() == kBeam) break;
  }
  Node& best = beam_.front();
  const double off = apart(best.body.place, to);
  if (at_once || off > kShoved) {
    moved_++;
    best.body.place = to;
    best.cost = 0;
    beam_.resize(1);
  } else {
    worst_ = std::max(worst_, off);
  }
}

std::vector<FitKeys> ControlsFit::keys() const {
  std::vector<FitKeys> out;
  if (beam_.empty()) return out;
  for (int32_t i = beam_.front().from; i >= 0; i = trail_[static_cast<size_t>(i)].from)
    out.push_back(trail_[static_cast<size_t>(i)].keys);
  std::ranges::reverse(out);
  return out;
}

}  // namespace ge::input
