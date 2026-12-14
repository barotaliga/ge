// A recording's picture between its frames (blend_picture.hpp).
//
// ge:summary A recording's picture between frames: bodies, strides, the view, the game's scene
// ge:keywords replay blend picture players things view curve own-clock
// ge:skill replay
// ge:test tests/replay_blend_picture_test.cpp
#include "replay/blend_picture.hpp"

#include <algorithm>
#include <optional>

#include "replay/blend_curve.hpp"

namespace ge::replay {

namespace {

// The frames either side of the span, as the curve may use them.
struct Around {
  const BlendFrame* prior = nullptr;
  const BlendFrame* ahead = nullptr;
  float k_before = 1;
  float k_after = 1;
  bool curve = false;
};

Around around_of(const FrameRing& ring, const BlendSettings& settings) {
  Around a;
  const BlendFrame& older = *ring.older();
  const BlendFrame& newer = *ring.newer();
  const double span = newer.time - older.time;
  a.curve = settings.curve && span >= 0.02;
  if (!a.curve) return a;
  if (ring.prior_meets() && ring.prior() != nullptr) {
    if (const auto earlier = usable_span(*ring.prior(), older)) {
      a.prior = ring.prior();
      a.k_before = static_cast<float>(span / *earlier);
    }
  }
  if (ring.ahead_meets()) {
    a.ahead = ring.ahead();
    a.k_after = static_cast<float>((ring.ahead()->time - newer.time) / span);
  }
  return a;
}

// One number from `was` to `now` at `f`, on the curve when the sides are given.
float blend_number(float was, float now, std::optional<float> before, std::optional<float> after,
                   const Around& ar, float f, bool angle) {
  const float move = angle ? turn_between(was, now) : now - was;
  SpanSides sides;
  sides.k_before = ar.k_before;
  sides.k_after = ar.k_after;
  if (before) sides.came = angle ? turn_between(*before, was) : was - *before;
  if (after) sides.goes = angle ? turn_between(now, *after) : *after - now;
  return curve_value(was, move, sides, f);
}

Vec3f blend_vec(const Vec3f& was, const Vec3f& now, const Vec3f* before, const Vec3f* after,
                const Around& ar, float f, bool angle) {
  Vec3f out{};
  for (size_t i = 0; i < 3; ++i) {
    const std::optional<float> b = before ? std::optional<float>((*before)[i]) : std::nullopt;
    const std::optional<float> a = after ? std::optional<float>((*after)[i]) : std::nullopt;
    out[i] = blend_number(was[i], now[i], b, a, ar, f, angle);
  }
  return out;
}

template <typename T>
const T* at_index(const std::vector<T>& list, size_t i) {
  return i < list.size() ? &list[i] : nullptr;
}

// A body's neighbours either side that the rule carries into the span.
template <typename T, typename Rule>
std::pair<const T*, const T*> neighbours(const Around& ar, size_t i, const T& was, const T& now,
                                         const std::vector<T> BlendFrame::*list, Rule carries) {
  const T* before = ar.prior != nullptr ? at_index(ar.prior->*list, i) : nullptr;
  const T* after = ar.ahead != nullptr ? at_index(ar.ahead->*list, i) : nullptr;
  if (before != nullptr && !carries(*before, was)) before = nullptr;
  if (after != nullptr && !carries(now, *after)) after = nullptr;
  return {before, after};
}

double own_time(const BlendFrame& frame, const BlendPlayer& p) { return frame.time + p.own_clock; }

// The pair a player is drawn between on its own clock, and the fraction.
struct OwnPair {
  const BlendPlayer* first;
  const BlendPlayer* second;
  float f;
  bool with_sides;
};

bool moved_between(const BlendFrame& a, const BlendPlayer* pa, const BlendFrame& b,
                   const BlendPlayer* pb) {
  return pa != nullptr && pb != nullptr && pa->velocity_read && pb->velocity_read &&
         carries_player(*pa, *pb) && usable_span(a, b).has_value();
}

float own_fraction(double time, double t1, double t2) {
  const double span = t2 - t1;
  if (span <= 0) return 1.0f;
  return static_cast<float>(std::clamp((time - t1) / span, 0.0, 1.0));
}

OwnPair own_pair(const FrameRing& ring, size_t i, double time) {
  const BlendFrame& older = *ring.older();
  const BlendFrame& newer = *ring.newer();
  const BlendPlayer& a = older.players[i];
  const BlendPlayer& b = newer.players[i];
  const double t_from = own_time(older, a), t_to = own_time(newer, b);
  if (time < t_from && ring.prior_meets() && ring.prior() != nullptr) {
    const BlendPlayer* p = at_index(ring.prior()->players, i);
    if (moved_between(*ring.prior(), p, older, &a))
      return {p, &a, own_fraction(time, own_time(*ring.prior(), *p), t_from), false};
  }
  if (time > t_to && ring.ahead_meets()) {
    const BlendPlayer* n = at_index(ring.ahead()->players, i);
    if (moved_between(newer, &b, *ring.ahead(), n))
      return {&b, n, own_fraction(time, t_to, own_time(*ring.ahead(), *n)), false};
  }
  return {&a, &b, own_fraction(time, t_from, t_to), true};
}

void place_player(const FrameRing& ring, const Around& ar, const BlendSettings& settings, size_t i,
                  double time, float f, BlendPlayer& out, int& snapped) {
  const BlendPlayer& was = ring.older()->players[i];
  const BlendPlayer& now = ring.newer()->players[i];
  if (!carries_player(was, now)) {
    if (now.present) ++snapped;
    return;
  }
  const BlendPlayer* first = &was;
  const BlendPlayer* second = &now;
  bool sides = true;
  if (settings.curve && was.velocity_read && now.velocity_read) {
    const OwnPair own = own_pair(ring, i, time);
    first = own.first;
    second = own.second;
    f = own.f;
    sides = own.with_sides;
  } else if (f >= 1.0f) {
    return;
  }
  const Around none;
  const Around& use = sides ? ar : none;
  const auto [before, after] =
      sides ? neighbours(ar, i, was, now, &BlendFrame::players, carries_player)
            : std::pair<const BlendPlayer*, const BlendPlayer*>{};
  out.place = blend_vec(first->place, second->place, before ? &before->place : nullptr,
                        after ? &after->place : nullptr, use, f, false);
  if (!second->view_set)
    out.angles = blend_vec(first->angles, second->angles, before ? &before->angles : nullptr,
                           after ? &after->angles : nullptr, use, f, true);
}

void place_thing(const FrameRing& ring, const ThingStrides& strides, const Around& ar,
                 const BlendSettings& settings, size_t j, double time, float f, BlendThing& out,
                 int& snapped) {
  const BlendThing* was = at_index(ring.older()->things, j);
  const BlendThing& now = ring.newer()->things[j];
  if (settings.strides) {
    if (const auto pose = strides.pose(j, now, time)) {
      out.place = pose->first;
      out.angles = pose->second;
      return;
    }
  }
  if (f >= 1.0f) return;
  if (was == nullptr || !carries_thing(*was, now)) {
    if (now.present) ++snapped;
    return;
  }
  const auto [before, after] = neighbours(ar, j, *was, now, &BlendFrame::things, carries_thing);
  out.place = blend_vec(was->place, now.place, before ? &before->place : nullptr,
                        after ? &after->place : nullptr, ar, f, false);
  out.angles = blend_vec(was->angles, now.angles, before ? &before->angles : nullptr,
                         after ? &after->angles : nullptr, ar, f, true);
}

bool same_view_run(const BlendFrame& a, const BlendFrame& b) {
  return a.watched == b.watched && a.view_toggle == b.view_toggle;
}

bool view_set_in(const BlendFrame& frame) {
  const BlendPlayer* p =
      frame.watched >= 0 ? at_index(frame.players, static_cast<size_t>(frame.watched)) : nullptr;
  return p != nullptr && p->view_set;
}

bool eyes_near(const BlendFrame& a, const BlendFrame& b) {
  float sum = 0;
  for (size_t i = 0; i < 3; ++i) sum += (b.eye[i] - a.eye[i]) * (b.eye[i] - a.eye[i]);
  return sum <= 150.0f * 150.0f;
}

// The view's own sides: a frame either side only when its view runs on unbroken.
Around view_around(const Around& ar, const BlendFrame& older, const BlendFrame& newer) {
  Around v = ar;
  const auto keeps = [](const BlendFrame& early, const BlendFrame& late) {
    return !early.intermission && !late.intermission && same_view_run(early, late) &&
           !view_set_in(late) && eyes_near(early, late);
  };
  if (v.prior != nullptr && !keeps(*v.prior, older)) v.prior = nullptr;
  if (v.ahead != nullptr && !keeps(newer, *v.ahead)) v.ahead = nullptr;
  return v;
}

void place_view(const FrameRing& ring, const Around& ar, const BlendSettings& settings, float f,
                BlendFrame& out) {
  const BlendFrame& older = *ring.older();
  const BlendFrame& newer = *ring.newer();
  if (older.intermission || newer.intermission || !same_view_run(older, newer)) return;
  if (older.fov > 0 && newer.fov > 0) out.fov = older.fov + f * (newer.fov - older.fov);
  const Around v = view_around(ar, older, newer);
  const auto w = static_cast<size_t>(std::max(newer.watched, 0));
  bool moved = false;
  bool lift = true;  // the eye is the body's place plus the view height
  if (settings.own_view && newer.watched >= 0 && w < newer.things.size() &&
      w < older.things.size() && carries_thing(older.things[w], newer.things[w])) {
    out.eye = out.things[w].place;
    moved = true;
  } else if (!settings.own_view && newer.watched >= 0 && w < newer.players.size() &&
             w < older.players.size()) {
    if (carries_player(older.players[w], newer.players[w])) {
      out.eye = out.players[w].place;
      moved = true;
    }
  } else if (eyes_near(older, newer)) {
    out.eye = blend_vec(older.eye, newer.eye, v.prior ? &v.prior->eye : nullptr,
                        v.ahead ? &v.ahead->eye : nullptr, v, f, false);
    moved = true;
    lift = false;
  }
  if (!moved) return;
  if (lift) out.eye[2] += newer.view_height;
  if (!view_set_in(newer))
    out.view_angles =
        blend_vec(older.view_angles, newer.view_angles, v.prior ? &v.prior->view_angles : nullptr,
                  v.ahead ? &v.ahead->view_angles : nullptr, v, f, true);
  if (older.view_velocity_read && newer.view_velocity_read) {
    for (size_t i = 0; i < 3; ++i)
      out.view_velocity[i] =
          older.view_velocity[i] + f * (newer.view_velocity[i] - older.view_velocity[i]);
  }
}

void place_scene(const FrameRing& ring, const Around& ar, const SceneHooks& hooks, double time,
                 float f, BlendFrame& out) {
  const BlendFrame& older = *ring.older();
  const BlendFrame& newer = *ring.newer();
  if (f < 1.0f && older.extra && newer.extra && hooks.between) {
    const SceneSpan span{ar.prior, &older, &newer, ar.ahead, ar.k_before, ar.k_after};
    hooks.between(span, f, out.extra);
  } else if (f >= 1.0f && ring.pair_meets() && time > newer.time && hooks.carry) {
    hooks.carry(newer, time - newer.time, out.extra);
  }
}

}  // namespace

BlendFrame picture_at(const FrameRing& ring, const ThingStrides& strides, double time,
                      const BlendSettings& settings, const SceneHooks& hooks, BlendCounts* counts) {
  BlendFrame out = *ring.newer();
  BlendCounts tally;
  tally.fraction = ring.fraction_at(time);
  if (ring.older() == nullptr || !ring.pair_meets()) {
    if (counts != nullptr) *counts = tally;
    return out;
  }
  const Around ar = around_of(ring, settings);
  const float f = tally.fraction;
  const size_t players = std::min(out.players.size(), ring.older()->players.size());
  for (size_t i = 0; i < players; ++i)
    place_player(ring, ar, settings, i, time, f, out.players[i], tally.players_snapped);
  for (size_t j = 0; j < out.things.size(); ++j)
    place_thing(ring, strides, ar, settings, j, time, f, out.things[j], tally.things_snapped);
  if (f < 1.0f) place_view(ring, ar, settings, f, out);
  place_scene(ring, ar, hooks, time, f, out);
  if (counts != nullptr) *counts = tally;
  return out;
}

}  // namespace ge::replay
