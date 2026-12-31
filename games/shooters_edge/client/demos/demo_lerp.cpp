// A demo drawn between its last two frames (demo_lerp.hpp).
//
// ge:summary A demo drawn between its last two frames: the frames kept, the rules, the state drawn
// ge:keywords lerp_frame lerp_at lerp_fraction lerp_angle lerp_player lerp_entity interpolation
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_lerp_test.cpp
#include "shooters_edge/client/demos/demo_lerp.hpp"

#include "shooters_edge/client/module/client_module.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace shooters_edge::client {

namespace {

float distance2(const sh::Vec3f& a, const sh::Vec3f& b) {
  const float x = b.x - a.x, y = b.y - a.y, z = b.z - a.z;
  return x * x + y * y + z * z;
}

sh::Vec3f lerp3(const sh::Vec3f& a, const sh::Vec3f& b, float f) {
  return {a.x + f * (b.x - a.x), a.y + f * (b.y - a.y), a.z + f * (b.z - a.z)};
}

sh::Vec3f lerp_angles(const sh::Vec3f& a, const sh::Vec3f& b, float f) {
  return {lerp_angle(a.x, b.x, f), lerp_angle(a.y, b.y, f), lerp_angle(a.z, b.z, f)};
}

// `a` to `b` the short way round, degrees (lerp_angle's move).
float turn(float a, float b) { return lerp_angle(a, b, 1) - a; }

// One number from `a` to `b` on the curve: `came` is what it moved over the span before (null:
// none known), `goes` what it moves over the span after (null: none known).
float curved(float a, float move, const float* came, const float* goes, float f,
             const LerpSpans& k) {
  const float leave = came != nullptr ? lerp_knot(*came, move, k.before) : move;
  const float arrive = goes != nullptr ? lerp_knot(move, *goes, k.after) / k.after : move;
  return a + lerp_curve(f, leave, move, arrive);
}

// `a` to `b` on the curve through `before` and `next` (either null: the straight pace that end).
sh::Vec3f curve3(const sh::Vec3f* before, const sh::Vec3f& a, const sh::Vec3f& b,
                 const sh::Vec3f* next, float f, const LerpSpans& k) {
  const auto one = [&](float sh::Vec3f::*m) {
    const float came = before != nullptr ? a.*m - before->*m : 0;
    const float goes = next != nullptr ? next->*m - b.*m : 0;
    return curved(a.*m, b.*m - a.*m, before != nullptr ? &came : nullptr,
                  next != nullptr ? &goes : nullptr, f, k);
  };
  return {one(&sh::Vec3f::x), one(&sh::Vec3f::y), one(&sh::Vec3f::z)};
}

sh::Vec3f curve_angles(const sh::Vec3f* before, const sh::Vec3f& a, const sh::Vec3f& b,
                       const sh::Vec3f* next, float f, const LerpSpans& k) {
  const auto one = [&](float sh::Vec3f::*m) {
    const float came = before != nullptr ? turn(before->*m, a.*m) : 0;
    const float goes = next != nullptr ? turn(b.*m, next->*m) : 0;
    return curved(a.*m, turn(a.*m, b.*m), before != nullptr ? &came : nullptr,
                  next != nullptr ? &goes : nullptr, f, k);
  };
  return {one(&sh::Vec3f::x), one(&sh::Vec3f::y), one(&sh::Vec3f::z)};
}

// Where `e` (now at `to`) is drawn at `time` by its stride, or false when it is not stepping.
bool stride_at(const DemoStride& st, const DemoEntity& to, double time, sh::Vec3f& origin,
               sh::Vec3f& angles) {
  if (!st.stepping) return false;
  const double g = (time - st.at) / st.span;
  if (g >= 1) return false;
  const auto f = static_cast<float>(std::max(g, 0.0));
  origin = lerp3(st.origin, to.origin, f);
  angles = lerp_angles(st.angles, to.angles, f);
  return true;
}

// The first entity number that is not a player's: a single recording's players are its entities
// 1 to `max_clients`; the multiplayer formats keep their players apart.
size_t first_thing(const DemoState& s) {
  return s.format == DemoFormat::single ? static_cast<size_t>(std::max(s.max_clients, 0)) + 1 : 1;
}

}  // namespace

float lerp_angle(float a, float b, float f) {
  float move = b - a;
  // Whole turns off first (a reader may hand angles past 360), then the short way round.
  while (move >= 360) move -= 360;
  while (move <= -360) move += 360;
  if (move >= 180)
    move -= 360;
  else if (move <= -180)
    move += 360;
  return a + f * move;
}

float lerp_knot(float came, float goes, float k) {
  const float p = came * k;     // the span before's move at this span's length
  if (p * goes <= 0) return 0;  // a stop, a start from rest's other side, a turn back: sharp
  const float mean = (k * p + goes) / (k + 1);
  const float cap = 3 * std::min(std::fabs(p), std::fabs(goes));  // never runs back or past
  return std::copysign(std::min(std::fabs(mean), cap), goes);
}

float lerp_curve(float f, float leave, float move, float arrive) {
  const float f2 = f * f, f3 = f2 * f;
  return leave * (f3 - 2 * f2 + f) + move * (3 * f2 - 2 * f3) + arrive * (f3 - f2);
}

namespace {

// Whether `a` to `b` is a move a player is drawn between (the header's rules).
bool player_glides(const DemoEntity& a, const DemoEntity& b) {
  if (!a.present || !b.present) return false;
  if (distance2(a.origin, b.origin) > kPlayerSnapUnits * kPlayerSnapUnits) return false;
  if (a.dead && !b.dead) return false;            // a respawn
  if (b.gib && !(a.dead || a.gib)) return false;  // the first gibbed frame
  return true;
}

bool entity_glides(const DemoEntity& a, const DemoEntity& b) {
  if (!a.present || !b.present || a.model != b.model) return false;
  return distance2(a.origin, b.origin) <= kEntitySnapUnits * kEntitySnapUnits;
}

}  // namespace

bool lerp_player(const DemoEntity& a, const DemoEntity& b, float f, bool angles, DemoEntity& out,
                 const DemoEntity* before, const DemoEntity* next, const LerpSpans& k) {
  out = b;
  if (!player_glides(a, b)) return false;
  if (before != nullptr && !player_glides(*before, a)) before = nullptr;
  if (next != nullptr && !player_glides(b, *next)) next = nullptr;
  if (before == nullptr && next == nullptr) {
    out.origin = lerp3(a.origin, b.origin, f);
    if (angles) out.angles = lerp_angles(a.angles, b.angles, f);
    return true;
  }
  out.origin = curve3(before != nullptr ? &before->origin : nullptr, a.origin, b.origin,
                      next != nullptr ? &next->origin : nullptr, f, k);
  if (angles)
    out.angles = curve_angles(before != nullptr ? &before->angles : nullptr, a.angles, b.angles,
                              next != nullptr ? &next->angles : nullptr, f, k);
  return true;
}

bool lerp_entity(const DemoEntity& a, const DemoEntity& b, float f, DemoEntity& out,
                 const DemoEntity* before, const DemoEntity* next, const LerpSpans& k) {
  out = b;
  if (!entity_glides(a, b)) return false;
  if (before != nullptr && !entity_glides(*before, a)) before = nullptr;
  if (next != nullptr && !entity_glides(b, *next)) next = nullptr;
  if (before == nullptr && next == nullptr) {
    out.origin = lerp3(a.origin, b.origin, f);
    out.angles = lerp_angles(a.angles, b.angles, f);
    return true;
  }
  out.origin = curve3(before != nullptr ? &before->origin : nullptr, a.origin, b.origin,
                      next != nullptr ? &next->origin : nullptr, f, k);
  out.angles = curve_angles(before != nullptr ? &before->angles : nullptr, a.angles, b.angles,
                            next != nullptr ? &next->angles : nullptr, f, k);
  return true;
}

namespace {

// What `s`'s frame left that moves, into `p`.
void pose_of(const DemoState& s, DemoPose& p, double time) {
  p.time = time < 0 ? s.time : time;
  p.player_velocity = s.player_velocity;
  p.player_velocity_read = s.format == DemoFormat::client ? s.player_velocity_read : 0;
  p.levels = s.levels;
  p.player = s.player;
  p.intermission = s.intermission;
  p.set_angles = s.set_angles;
  p.eye = s.eye;
  p.angles = s.angles;
  p.velocity = s.velocity;
  p.velocity_read = s.velocity_read;
  p.fov = s.fov;
  p.teleport_bit = s.teleport_bit;
  p.entities.assign(s.entities.begin(), s.entities.end());
  p.players.assign(s.players.begin(), s.players.end());
  p.view = s.module_view;
}

// A PLAYER'S OWN CLOCK: the server moves a player when his own commands come and sends where he
// stood after the last one, so between two frames he has moved for one command, two or none,
// whatever the time between the frames. Where the recording carries his velocity (a client's), how
// long he moved is the way he went along his velocity over its speed. Each frame's place then has
// its own time, the frame's plus `own`: the moved time over the frame's, summed, eased back to
// none (`kOwnEase`) and held under `kOwnMost` so it stays within the four frames held. A player
// slower than `kOwnLeastSpeed` eases back to the frames' clock.
//
// Each player's own clock at `b`, the frame after `a`; none when `b` is not drawn from `a`.
void own_clocks(const DemoPose& a, DemoPose& b, bool between) {
  b.own.fill(0);
  const auto span = static_cast<float>(b.time - a.time);
  if (!between || !(span > 0) || span > kMostLerpGap) return;
  const size_t players = std::min({a.players.size(), b.players.size(), b.own.size()});
  for (size_t k = 0; k < players; k++) {
    if ((a.player_velocity_read & b.player_velocity_read & (1u << k)) == 0) continue;
    const DemoEntity& from = a.players[k];
    const DemoEntity& to = b.players[k];
    if (!player_glides(from, to)) continue;
    const float x = to.origin.x - from.origin.x, y = to.origin.y - from.origin.y;
    // The velocity over the move: the mean of the two ends', level (a step up or a fall's speed
    // says nothing of the time).
    const float vx = 0.5f * (a.player_velocity[k].x + b.player_velocity[k].x);
    const float vy = 0.5f * (a.player_velocity[k].y + b.player_velocity[k].y);
    const float speed2 = vx * vx + vy * vy;
    float lead = a.own[k];
    if (speed2 >= kOwnLeastSpeed * kOwnLeastSpeed) {
      const float moved = std::clamp((x * vx + y * vy) / speed2, 0.0f, 3 * span);
      lead += moved - span;
    }
    b.own[k] = std::clamp(lead * kOwnEase, -kOwnMost, kOwnMost);
  }
}

}  // namespace

// A STEADY CLOCK: a client's recording stamps each frame with the time its packet came, kept in
// 32 bits: hours into a server's day that is a grid of 4 ms, on top of the network's own
// unevenness, so frames 13 ms apart read as 12 and 16 by turns and everything drawn between them
// changes speed at each. Each frame's time here is the last one's plus the pace, both pulled a
// little towards the stamp; a stamp more than `kSteadyMost` off (a stall, a seek) is taken as read.
double steady_step(SteadyClock& c, double read) {
  const double last = c.read;
  c.read = read;
  if (c.time < 0 || !(read > last)) return c.time = read;  // the first frame, a seek back
  if (!(c.pace > 0)) c.pace = std::min(read - last, kSteadyMost);
  const double due = c.time + c.pace;
  const double off = read - due;
  if (std::fabs(off) > kSteadyMost) return c.time = read;  // a stall, a jump: as read
  c.pace = std::max(c.pace + kSteadyPace * off, 0.001);
  return c.time = std::max(due + kSteadyPull * off, c.time + 1e-6);
}

void lerp_ahead(DemoLerp& l, const DemoState& s, double time) {
  pose_of(s, l.next, time);
  const double span = l.next.time - l.to.time;
  l.ahead = !s.map.empty() && l.next.levels == l.to.levels && span > 0 && span <= kMostLerpGap;
  own_clocks(l.to, l.next, l.ahead);
}

void lerp_frame(DemoLerp& l, const DemoState& s, bool cut, double time) {
  std::swap(l.before, l.from);  // the oldest's vectors are filled again below, as `to`
  std::swap(l.from, l.to);
  l.before_between = l.between;
  DemoPose& p = l.to;
  pose_of(s, p, time);
  l.ahead = false;
  l.between = !cut && s.frames > 1 && l.from.levels == p.levels && p.time > l.from.time;
  own_clocks(l.from, p, l.between && l.curve);
  // The strides: a thing still through the frame before that moves now steps from where it was
  // drawn when the frame before stood, over the time since its last move.
  const DemoPose& a = l.from;
  l.stride.resize(p.entities.size());
  for (size_t n = 0; n < p.entities.size(); n++) {
    DemoStride& st = l.stride[n];
    const DemoEntity& to = p.entities[n];
    const bool kept =
        l.strides && l.between && n >= first_thing(s) && n < a.entities.size() &&
        a.entities[n].present && to.present && a.entities[n].model == to.model &&
        distance2(a.entities[n].origin, to.origin) <= kEntitySnapUnits * kEntitySnapUnits;
    const DemoEntity& was = n < a.entities.size() ? a.entities[n] : to;
    if (!kept) {
      st = DemoStride{};
      st.moved = p.time;
      continue;
    }
    const bool moved = distance2(was.origin, to.origin) > 0 || was.angles.x != to.angles.x ||
                       was.angles.y != to.angles.y || was.angles.z != to.angles.z;
    if (!moved) continue;
    if (st.moved < a.time) {  // still through the frame before: a stride
      sh::Vec3f origin = was.origin, angles = was.angles;
      stride_at(st, was, a.time, origin, angles);
      st.span = frame_pace(p.time - st.moved, st.span);
      st.origin = origin;
      st.angles = angles;
      st.at = a.time;
      st.stepping = true;
    } else {
      st.stepping = false;
    }
    st.moved = p.time;
  }
}

namespace {

// Player `k` drawn on his own clock at `time` (A PLAYER'S OWN CLOCK): between the two frames of
// the four held whose own times `time` lies between. False when he has none (drawn by the frames'
// clock). `was`, `will` and `spans` are the curve's, for the middle two.
bool on_own_clock(const DemoLerp& l, size_t k, double time, bool turn, const DemoEntity* was,
                  const DemoEntity* will, const LerpSpans& spans, DemoEntity& out) {
  const DemoPose* a = &l.from;
  const DemoPose* b = &l.to;
  if (!l.curve || k >= a->own.size() ||
      (a->player_velocity_read & b->player_velocity_read & (1u << k)) == 0 ||
      !player_glides(a->players[k], b->players[k]))
    return false;
  const auto at = [k](const DemoPose& p) { return p.time + static_cast<double>(p.own[k]); };
  const auto has = [k](const DemoPose& p, const DemoPose& q) {  // `p` then `q`, his move between
    const double span = q.time - p.time;
    return k < p.players.size() && k < q.players.size() && span > 0 && span <= kMostLerpGap &&
           (p.player_velocity_read & (1u << k)) != 0 && player_glides(p.players[k], q.players[k]);
  };
  if (time < at(*a) && l.before_between && has(l.before, *a)) {
    b = a;
    a = &l.before;
    was = will = nullptr;
  } else if (time > at(*b) && l.ahead && has(*b, l.next)) {
    a = b;
    b = &l.next;
    was = will = nullptr;
  }
  const double span = at(*b) - at(*a);
  const auto f = static_cast<float>(span > 0 ? std::clamp((time - at(*a)) / span, 0.0, 1.0) : 1.0);
  DemoEntity moved;
  lerp_player(a->players[k], b->players[k], f, true, moved, was, will, spans);
  out.origin = moved.origin;
  if (turn) out.angles = moved.angles;
  return true;
}

}  // namespace

double lerp_fraction(const DemoLerp& l, double time) {
  if (!l.between) return 1;
  const double span = l.to.time - l.from.time;
  if (!(span > 0) || span > kMostLerpGap) return 1;
  return std::clamp((time - l.from.time) / span, 0.0, 1.0);
}

const DemoState& lerp_at(DemoLerp& l, const DemoState& s, double time) {
  DemoState& d = l.drawn;
  d = s;
  l.f = lerp_fraction(l, time);
  l.snapped = 0;
  // A stride drawn over its time, whatever the two frames' fraction.
  const size_t strides =
      std::min(l.stride.size(), std::min(l.to.entities.size(), d.entities.size()));
  for (size_t n = 0; n < strides && l.between; n++)
    if (l.to.entities[n].present)
      stride_at(l.stride[n], l.to.entities[n], time, d.entities[n].origin, d.entities[n].angles);
  // Past the newest frame with the next not in: the module's view carried on by itself.
  if (l.f >= 1 && l.between && time > l.to.time && s.module != nullptr &&
      s.module->view_late != nullptr && s.module_view) {
    s.module->view_late(*s.module_view, static_cast<float>(time - l.to.time), l.view_drawn);
    d.module_view = l.view_drawn;
  }
  if (l.f >= 1) return d;
  const float f = static_cast<float>(l.f);
  const DemoPose& a = l.from;
  const DemoPose& b = l.to;
  // The frames round the two, when the curve runs through them (THE CURVE).
  const DemoPose* before = nullptr;
  const DemoPose* next = nullptr;
  LerpSpans spans;
  if (const double span = b.time - a.time; l.curve && span >= kLeastCurveSpan) {
    const double span_before = a.time - l.before.time;
    if (l.before_between && span_before > 0 && span_before <= kMostLerpGap) {
      before = &l.before;
      spans.before = static_cast<float>(span / span_before);
    }
    if (l.ahead) {
      next = &l.next;
      spans.after = static_cast<float>((l.next.time - b.time) / span);
    }
  }
  if (s.module != nullptr && s.module->view_between != nullptr && a.view && b.view) {
    s.module->view_between(*a.view, *b.view, f, l.view_drawn,
                           DemoViewAround{before != nullptr ? before->view.get() : nullptr,
                                          next != nullptr ? next->view.get() : nullptr, spans});
    d.module_view = l.view_drawn;
  }
  const bool teleported = a.teleport_bit != b.teleport_bit;  // the view as `to` has it
  if (a.fov > 0 && b.fov > 0 && !teleported) d.fov = a.fov + (b.fov - a.fov) * f;
  const size_t players = std::min(a.players.size(), b.players.size());
  for (size_t k = 0; k < players; k++) {
    if (!b.players[k].present) continue;
    const bool turn = (b.set_angles >> (k & 31u) & 1u) == 0;
    const DemoEntity* was =
        before != nullptr && k < before->players.size() ? &before->players[k] : nullptr;
    const DemoEntity* will =
        next != nullptr && k < next->players.size() ? &next->players[k] : nullptr;
    if (!on_own_clock(l, k, time, turn, was, will, spans, d.players[k]) &&
        !lerp_player(a.players[k], b.players[k], f, turn, d.players[k], was, will, spans))
      l.snapped++;
  }
  const size_t entities = std::min(a.entities.size(), b.entities.size());
  for (size_t n = 0; n < entities; n++) {
    if (!b.entities[n].present ||
        (n < l.stride.size() && l.stride[n].stepping &&
         stride_at(l.stride[n], b.entities[n], time, d.entities[n].origin, d.entities[n].angles)))
      continue;
    const DemoEntity* was =
        before != nullptr && n < before->entities.size() ? &before->entities[n] : nullptr;
    const DemoEntity* will =
        next != nullptr && n < next->entities.size() ? &next->entities[n] : nullptr;
    if (!lerp_entity(a.entities[n], b.entities[n], f, d.entities[n], was, will, spans)) l.snapped++;
  }
  if (s.intermission || a.intermission || a.player != b.player || teleported) return d;
  // The eye rides the tracked one's drawn origin, as the reader puts it on his read one.
  bool moved = false;
  // The view's own curve: the same view through the frames round the two, not placed in them.
  const auto same_view = [&](const DemoPose& x, const DemoPose& y) {  // `x` then `y`
    return !x.intermission && !y.intermission && x.player == y.player &&
           x.teleport_bit == y.teleport_bit &&
           !(y.player >= 0 && y.player < 32 && (y.set_angles >> y.player & 1u) != 0) &&
           distance2(x.eye, y.eye) <= kPlayerSnapUnits * kPlayerSnapUnits;
  };
  const DemoPose* view_before = before != nullptr && same_view(*before, a) ? before : nullptr;
  const DemoPose* view_next = next != nullptr && same_view(b, *next) ? next : nullptr;
  if (s.format == DemoFormat::single) {
    const size_t v = static_cast<size_t>(s.view_entity);
    if (s.view_entity >= 0 && v < entities && b.entities[v].present) {
      moved = a.entities[v].present &&
              distance2(a.entities[v].origin, b.entities[v].origin) <=
                  kEntitySnapUnits * kEntitySnapUnits &&
              a.entities[v].model == b.entities[v].model;
      d.eye = d.entities[v].origin;
      d.eye.z += s.view_height;
    }
  } else if (s.player >= 0 && static_cast<size_t>(s.player) < players &&
             b.players[static_cast<size_t>(s.player)].present) {
    const DemoEntity& from = a.players[static_cast<size_t>(s.player)];
    const DemoEntity& to = b.players[static_cast<size_t>(s.player)];
    DemoEntity scratch;
    moved = lerp_player(from, to, f, true, scratch);
    d.eye = d.players[static_cast<size_t>(s.player)].origin;
    d.eye.z += s.view_height;
  } else if (distance2(a.eye, b.eye) <= kPlayerSnapUnits * kPlayerSnapUnits) {
    // No player of the frame's list is the view's (a format whose module keeps its own scene):
    // the eye itself between the two frames'.
    moved = true;
    d.eye = curve3(view_before != nullptr ? &view_before->eye : nullptr, a.eye, b.eye,
                   view_next != nullptr ? &view_next->eye : nullptr, f, spans);
  }
  const bool set = s.player >= 0 && s.player < 32 && (b.set_angles >> s.player & 1u) != 0;
  if (moved && !set)
    d.angles =
        curve_angles(view_before != nullptr ? &view_before->angles : nullptr, a.angles, b.angles,
                     view_next != nullptr ? &view_next->angles : nullptr, f, spans);
  // The velocity between the frames too: the bob and the strafe roll ride it, and stepped at the
  // recording's rate they twitch.
  if (moved && a.velocity_read && b.velocity_read) d.velocity = lerp3(a.velocity, b.velocity, f);
  return d;
}

}  // namespace shooters_edge::client
