// Frames a recording is drawn between (blend_frames.hpp): same-body rules, the held frames, the
// steady clock, players' own clocks and things' strides.
//
// ge:summary Frames drawn between: rules, ring, steady clock, own clocks, strides
// ge:keywords replay blend ring steady-clock own-clock stride
// ge:skill replay
// ge:test tests/replay_blend_frames_test.cpp
#include "replay/blend_frames.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace ge::replay {

namespace {

float gap_squared(const Vec3f& a, const Vec3f& b) {
  float sum = 0;
  for (size_t i = 0; i < 3; ++i) sum += (b[i] - a[i]) * (b[i] - a[i]);
  return sum;
}

constexpr float kPlayerReach = 150.0f;
constexpr float kThingReach = 200.0f;

}  // namespace

bool carries_player(const BlendPlayer& a, const BlendPlayer& b) {
  if (!(a.present && b.present)) return false;
  const bool came_back = a.corpse && !(b.corpse || b.gibbed);
  const bool burst = b.gibbed && !(a.corpse || a.gibbed);
  return !(came_back || burst) && gap_squared(a.place, b.place) <= kPlayerReach * kPlayerReach;
}

bool carries_thing(const BlendThing& a, const BlendThing& b) {
  return a.present && b.present && a.model == b.model &&
         gap_squared(a.place, b.place) <= kThingReach * kThingReach;
}

std::optional<double> usable_span(const BlendFrame& earlier, const BlendFrame& later) {
  const double span = later.time - earlier.time;
  if (span > 0 && span <= kLongestSpan) return span;
  return std::nullopt;
}

void FrameRing::push(BlendFrame frame, bool cut) {
  prior_ = std::move(older_);
  older_ = std::move(newer_);
  newer_ = std::move(frame);
  ahead_.reset();
  ahead_ok_ = false;
  ++read_;
  prior_pair_ = pair_;
  pair_ =
      !cut && read_ > 1 && older_ && older_->level == newer_->level && newer_->time > older_->time;
}

void FrameRing::peek(BlendFrame frame, bool level_loaded) {
  ahead_ = std::move(frame);
  ahead_ok_ = level_loaded && newer_ && ahead_->level == newer_->level &&
              usable_span(*newer_, *ahead_).has_value();
}

float FrameRing::fraction_at(double time) const {
  if (!pair_ || !older_.has_value() || !newer_.has_value()) return 1.0f;
  const std::optional<double> span = usable_span(*older_, *newer_);
  if (!span) return 1.0f;
  return static_cast<float>(std::clamp((time - older_->time) / *span, 0.0, 1.0));
}

double EvenTime::feed(double stamp) {
  const bool fresh = !time_ || stamp <= last_stamp_;
  const double gap = stamp - last_stamp_;
  last_stamp_ = stamp;
  if (fresh) {
    time_ = stamp;
    return *time_;
  }
  if (!pace_) pace_ = std::min(gap, 0.05);
  const double due = *time_ + *pace_;
  const double error = stamp - due;
  if (error > 0.05 || error < -0.05) {
    time_ = stamp;  // a stall or a jump
    return *time_;
  }
  pace_ = std::max(*pace_ + 0.02 * error, 0.001);
  time_ = std::max(due + 0.1 * error, *time_ + 1e-6);
  return *time_;
}

namespace {

// How far along its own velocity a player went between two frames, as seconds; nothing when it
// moved too slowly for the answer to mean anything.
std::optional<double> travel_time(const BlendPlayer& was, const BlendPlayer& now, double span) {
  const std::array<double, 2> v{0.5 * (static_cast<double>(was.velocity[0]) + now.velocity[0]),
                                0.5 * (static_cast<double>(was.velocity[1]) + now.velocity[1])};
  const double speed2 = v[0] * v[0] + v[1] * v[1];
  if (speed2 < 50.0 * 50.0) return std::nullopt;
  double along = 0;
  for (size_t axis = 0; axis < v.size(); ++axis) {
    along += (static_cast<double>(now.place[axis]) - was.place[axis]) * v[axis];
  }
  return std::clamp(along / speed2, 0.0, 3.0 * span);
}

double next_offset(const BlendPlayer& was, const BlendPlayer& now, double span) {
  const std::optional<double> took = travel_time(was, now, span);
  const double lead = was.own_clock + (took ? *took - span : 0.0);
  return std::clamp(0.85 * lead, -0.016, 0.016);
}

bool offset_known(const BlendPlayer& was, const BlendPlayer& now) {
  return was.velocity_read && now.velocity_read && carries_player(was, now);
}

}  // namespace

void settle_player_offsets(const BlendFrame& older, BlendFrame& newer) {
  const std::optional<double> span = usable_span(older, newer);
  for (size_t i = 0; i < newer.players.size(); ++i) {
    BlendPlayer& now = newer.players[i];
    const bool paired = span && i < older.players.size() && offset_known(older.players[i], now);
    now.own_clock = paired ? next_offset(older.players[i], now, *span) : 0.0;
  }
}

namespace {

// What one slot does when a new frame lands: dropped, left as it is, or a stride begun or ended.
enum class StrideTurn : uint8_t { drop, keep, begin, end };

struct SlotView {
  const BlendThing* was{};
  const BlendThing* now{};
};

SlotView slot_of(const BlendFrame* older, const BlendFrame& newer, size_t j) {
  if (older == nullptr || j >= older->things.size() || j >= newer.things.size()) return {};
  return {&older->things[j], &newer.things[j]};
}

StrideTurn turn_for(const SlotView& v, bool open, double last_move, double older_time) {
  if (!open || v.was == nullptr || !carries_thing(*v.was, *v.now)) return StrideTurn::drop;
  if (v.was->place == v.now->place && v.was->angles == v.now->angles) return StrideTurn::keep;
  return last_move < older_time ? StrideTurn::begin : StrideTurn::end;
}

}  // namespace

void ThingStrides::advance(const FrameRing& ring, bool enabled, int first) {
  const BlendFrame* newer = ring.newer();
  if (newer == nullptr) return;
  const BlendFrame* older = ring.older();
  strides_.resize(std::max(strides_.size(), newer->things.size()));
  const bool gate = enabled && ring.pair_meets();
  for (size_t j = 0; j < strides_.size(); ++j) {
    ThingStride& s = strides_[j];
    const SlotView v = slot_of(older, *newer, j);
    const bool open = gate && j >= static_cast<size_t>(std::max(first, 0));
    const StrideTurn turn = turn_for(v, open, s.last_move, older ? older->time : 0.0);
    if (turn == StrideTurn::keep) continue;
    if (turn == StrideTurn::begin) {
      const auto drawn = pose(j, *v.was, older->time);
      s.place = drawn.has_value() ? drawn->first : v.was->place;
      s.angles = drawn.has_value() ? drawn->second : v.was->angles;
      s.start = older->time;
      if (const double gap = newer->time - s.last_move; gap >= 0.02 && gap <= 0.15) s.length = gap;
    }
    s.stepping = turn == StrideTurn::begin;
    s.last_move = newer->time;
  }
}

std::optional<std::pair<Vec3f, Vec3f>> ThingStrides::pose(size_t index, const BlendThing& target,
                                                          double time) const {
  if (index >= strides_.size() || !strides_[index].stepping) return std::nullopt;
  const ThingStride& s = strides_[index];
  const double g = (time - s.start) / s.length;
  if (g >= 1) return std::nullopt;
  const float f = static_cast<float>(std::max(g, 0.0));
  std::pair<Vec3f, Vec3f> out;
  for (size_t i = 0; i < 3; ++i) {
    out.first[i] = s.place[i] + f * (target.place[i] - s.place[i]);
    out.second[i] = s.angles[i] + f * (target.angles[i] - s.angles[i]);
  }
  return out;
}

}  // namespace ge::replay
