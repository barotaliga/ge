// The recorded way held against the player's, and the small corrections (controls_follow.hpp).
//
// ge:summary The way between recorded places, the turn back to it, pictures held or doubled
// ge:keywords controls-follow hermite steer lateral-error lag hold-picture skip-picture
// ge:skill input
// ge:test tests/input_controls_follow_test.cpp
#include "input/controls_follow.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace ge::input {
namespace {

constexpr double kDegrees = 180 / std::numbers::pi;
constexpr double kMakeGood = 0.4;   // the seconds an error is made good in
constexpr double kNear = 0.25;      // units beside the way left alone: more, and he sways across it
constexpr double kSumIn = 0.6;      // the seconds a lasting error is summed up in
constexpr double kForget = 8;       // and those the sum is forgotten in
constexpr double kSumFar = 8;       // units: farther off is a push, not a drift
constexpr double kSumMost = 4;      // of the sum: a drift of some 10 units a second
constexpr double kMoving = 60;      // slower than this, he has no way to be turned along
constexpr double kTurnSpeed = 120;  // degrees a second the correction changes at
constexpr int kSlipEvery = 3;       // one picture in so many is held or doubled at most

double turn(double from, double to) { return std::remainder(to - from, 360.0); }
double heading(double x, double y) { return std::atan2(y, x) * kDegrees; }
double speed(const ControlsPlace& p) { return std::hypot(p.velocity[0], p.velocity[1]); }

// A picture that only turns the view, so that it can go together with the next.
bool only_looks(const ControlsFrame& f) {
  return !f.window.any() && f.q.plugged.empty() &&
         std::ranges::all_of(f.q.events,
                             [](const Event& e) { return e.type == EventType::mouse_motion; });
}

}  // namespace

void ControlsFollow::begin(const ControlsFile& file, ControlsPace pace) {
  *this = {};
  file_ = &file;
  pace_ = pace;
  if (const auto& start = file.start.place) spots_.push_back({0, *start});
  // A picture's place is where he was before it: at the end of the one before.
  for (size_t i = 0; i < file.frames.size(); i++) {
    const std::optional<ControlsPlace>& place = file.frames[i].place;
    if (!place) continue;
    const double t = i == 0 ? 0 : static_cast<double>(file.frames[i - 1].t_ns) * 1e-9;
    if (spots_.empty() || t > spots_.back().t) spots_.push_back({t, *place});
  }
}

std::optional<ControlsPlace> ControlsFollow::way(double seconds) const {
  const auto next = std::ranges::upper_bound(spots_, seconds, {}, &Spot::t);
  if (next == spots_.begin()) return std::nullopt;
  const Spot& a = *(next - 1);
  if (next == spots_.end()) return seconds - a.t < 1e-3 ? std::optional(a.place) : std::nullopt;
  const Spot& b = *next;
  const double length = b.t - a.t, k = (seconds - a.t) / length;
  const auto fast = [](const ControlsPlace& p) { return std::hypot(speed(p), p.velocity[2]); };
  if (apart(a.place, b.place) > 1.5 * length * std::max(fast(a.place), fast(b.place)) + 64)
    return std::nullopt;
  const double k2 = k * k, k3 = k2 * k;
  ControlsPlace p;
  for (size_t i = 0; i < 3; i++) {
    p.at[i] = (2 * k3 - 3 * k2 + 1) * a.place.at[i] + (3 * k2 - 2 * k3) * b.place.at[i] +
              length * ((k3 - 2 * k2 + k) * a.place.velocity[i] + (k3 - k2) * b.place.velocity[i]);
    p.velocity[i] = a.place.velocity[i] + k * (b.place.velocity[i] - a.place.velocity[i]);
    p.angles[i] = a.place.angles[i] + k * turn(a.place.angles[i], b.place.angles[i]);
  }
  return p;
}

// The turn that takes him back beside the way: towards the direction that makes the error good in
// `kMakeGood`, and past it by as much as he goes another way still.
void ControlsFollow::steer(const ControlsPlace& to, const ControlsPlace& is, double seconds) {
  double want = 0;
  if (speed(to) > kMoving && speed(is) > kMoving) {
    const double x = to.velocity[0] / speed(to), y = to.velocity[1] / speed(to);
    double beside = x * (to.at[1] - is.at[1]) - y * (to.at[0] - is.at[0]);  // the way is that left
    // Kept as a direction on the map: a server that rounds places down drifts him one way there,
    // whichever way he turns.
    for (double& d : drift_) d -= d * std::min(seconds / kForget, 1.0);
    if (std::fabs(beside) < kSumFar) {
      drift_[0] -= y * beside * seconds / kSumIn;
      drift_[1] += x * beside * seconds / kSumIn;
      if (const double n = std::hypot(drift_[0], drift_[1]); n > kSumMost)
        for (double& d : drift_) d *= kSumMost / n;
    }
    beside = std::copysign(std::max(std::fabs(beside) - kNear, 0.0), beside);
    beside += x * drift_[1] - y * drift_[0];
    if (beside != 0) {
      const double back = std::atan2(beside, speed(to) * kMakeGood) * kDegrees;
      const double goes = turn(heading(x, y), heading(is.velocity[0], is.velocity[1]));
      want = std::clamp(2 * back - goes, -kFollowTurn, kFollowTurn);
    }
  }
  const double most = kTurnSpeed * seconds;
  want_ = turned_ + std::clamp(want - turned_, -most, most);
}

// 0 holds the picture, 2 gives two at once.
int ControlsFollow::pictures(const ControlsPlayer& player, const ControlsPlace& to,
                             const ControlsPlace& is, double seconds) {
  since_slip_++;
  if (pace_ == ControlsPace::clock || since_slip_ < kSlipEvery || speed(to) < kMoving) return 1;
  const double behind =
      ((to.at[0] - is.at[0]) * to.velocity[0] + (to.at[1] - is.at[1]) * to.velocity[1]) /
      (speed(to) * speed(to));
  const size_t next = player.next();
  int n = 1;
  if (behind > seconds)
    n = 0;
  else if (behind < -seconds && next + 1 < file_->frames.size() &&
           only_looks(file_->frames[next]) && only_looks(file_->frames[next + 1]))
    n = 2;
  if (n != 1) since_slip_ = 0;
  return n;
}

uint64_t ControlsFollow::frame(ControlsPlayer& player, uint64_t wall_ns, Queue& q,
                               WindowMoment& window, const ControlsSense& sense) {
  const ControlsPlace& is = sense.place;
  double yaw = 0, pitch = 0;  // to his left and down, beside what the recording turns
  if (const auto& start = file_->start.place; start && first_) {
    // It begins looking where the recording did.
    yaw = turn(is.angles[1], start->angles[1]);
    pitch = start->angles[0] - is.angles[0];
  }
  first_ = false;
  int n = 1;
  if (!player.done()) {
    const double now = player.seconds(),
                 seconds = static_cast<double>(file_->frames[player.next()].t_ns) * 1e-9 - now;
    const std::optional<ControlsPlace> to = way(now);
    off_ = to ? apart(*to, is) : 0;
    far_for_ = off_ > kFollowFar ? far_for_ + seconds : 0;
    // Between a teleporter's ends: it sets his view, and he comes out looking where the recording
    // did.
    if (!to && !spots_.empty() && now > spots_.front().t && now < spots_.back().t) turned_ = 0;
    want_ = turned_;
    if (to && off_ <= kFollowFar) {
      steer(*to, is, seconds);
      n = pictures(player, *to, is, seconds);
    }
    yaw += want_ - turned_;
  }
  const uint64_t clock = player.frame(wall_ns, q, window, &is, n);
  const auto [right, down] = sense.degrees_a_count;
  // Whole counts, as a mouse sends them; what they leave out is still wanted at the next.
  const double x = right != 0 ? std::round(-yaw / right) : 0,
               y = down != 0 ? std::round(pitch / down) : 0;
  turned_ = want_ - (yaw + x * right);
  if (x != 0 || y != 0) {
    Event e = motion_event(wall_ns, kTapeDevice + 2, static_cast<float>(x), static_cast<float>(y),
                           0, 0, true);
    q.push(e);
  }
  return clock;
}

}  // namespace ge::input
