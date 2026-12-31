// A moment worked out (moment.hpp). Every function here takes the time and keeps nothing.
//
// ge:summary moment_at: places, turns, looks, clips, mouths; the camera's moves, aim and lens
// ge:keywords movie moment_at camera_pose actor_place lens_blur dolly-zoom orbit push handheld
// ge:skill movie
// ge:test tests/movie_moment_test.cpp
#include "movie/moment.hpp"

#include <algorithm>
#include <cmath>
#include <functional>

#include "camera/shake.hpp"
#include "camera/transition.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::movie {
namespace {

namespace libm = core::libm;
using camera::look_forward;

constexpr double kTurnRate = 6.5;          // a body's turn, rad a second at its middle
constexpr double kHeadRate = 9;            // a head's
constexpr double kNeck = 1.2, kNod = 0.7;  // as far as a head turns and nods, rad
constexpr double kChange = 0.15;           // one animation into the next, s
constexpr double kSteady = 0.25;           // a lens' aim is steadied over this either way, s
constexpr double kFollowSteady = 0.5;      // a following camera's place, s
constexpr double kGive = 0.4;              // a wall is seen coming this early, s
constexpr double kGate = 0.015 * 24;       // render/dof.hpp's kDofWidest of the picture, mm

Vec3 add(const Vec3& a, const Vec3& b, double k = 1) {
  return {a.x + b.x * k, a.y + b.y * k, a.z + b.z * k};
}
Vec3 lerp3(const Vec3& a, const Vec3& b, double t) { return add(a, add(b, a, -1), t); }
double size(const Vec3& v) { return core::hypot3(v.x, v.y, v.z); }

// The last of a list by start that has begun; -1 before the first.
template <class T>
int begun(const std::vector<T>& list, double t) {
  const auto it = std::ranges::upper_bound(list, t, {}, &T::from_s);
  return static_cast<int>(it - list.begin()) - 1;
}

double ease(Ease how, double t) {
  t = core::clamp(t, 0, 1);
  if (how == Ease::even) return t;
  if (how == Ease::sudden) {
    const double left = 1 - t;
    return 1 - left * left * left * left;
  }
  return camera::smootherstep(t);
}
double share(double from, double to, double t, Ease how = Ease::gentle) {
  if (t < from) return 0;
  return to > from ? ease(how, (t - from) / (to - from)) : 1;
}

const Move& move_at(const ActorTrack& a, double t) {
  return a.moves[size_t(std::max(0, begun(a.moves, t)))];
}
// A player in a recording, as it was; nobody when the film is not in one, or they were not.
const FootagePlayer* recorded(const Plan& plan, const ActorTrack& a, double t, Taken& taken) {
  const Stretch* s = plan.stretch(t);
  const int who = s ? a.in[size_t(s->footage)] : -1;
  if (who < 0) return nullptr;
  const FootagePlayer& p = plan.footage[size_t(s->footage)].players[size_t(who)];
  taken = taken_at(p, s->at(t));
  return &p;
}
// `s` seconds, but in the same scene's recording as `t`: a mean never reaches over its ends.
double near(const Plan& plan, const ActorTrack& a, double t, double s) {
  if (!a.player) return s;
  const Stretch* st = plan.stretch(t);
  return st ? core::clamp(s, st->from_s, st->to_s - 1e-6) : s;
}
Vec3 place(const Plan& plan, const ActorTrack& a, double t) {
  if (a.player) {
    Taken k;
    return recorded(plan, a, t, k) ? k.pos : Vec3{0, 0, 0};
  }
  const Move& m = move_at(a, t);
  return along(m.way, m.at, travelled(m.at.back(), m.to_s - m.from_s, t - m.from_s));
}

double eyes(const Plan& plan, const ActorTrack& a, double t) {
  if (a.player) {
    Taken k;
    const FootagePlayer* p = recorded(plan, a, t, k);
    return p ? p->eyes : 0;
  }
  return a.figure ? a.figure->eyes : 0;
}

// What an aim is on, one of its things; steadied over `window` when that moves.
Vec3 thing(const Plan& plan, const Aim::At& at, double t, double window) {
  if (at.camera >= 0) return camera_pose(plan, at.camera, t).eye;
  if (at.actor < 0) return at.pos;
  const ActorTrack& a = plan.actors[size_t(at.actor)];
  Vec3 sum{0, eyes(plan, a, t), 0};
  if (window <= 0) return add(sum, place(plan, a, t));
  constexpr int kSamples = 9;
  for (int i = 0; i < kSamples; i++)
    sum = add(sum, place(plan, a, near(plan, a, t, t + window * (2.0 * i / (kSamples - 1) - 1))),
              1.0 / kSamples);
  return sum;
}
Vec3 middle(const Plan& plan, const Aim& aim, double t, double window) {
  Vec3 sum{0, 0, 0};
  for (const Aim::At& at : aim.at)
    sum = add(sum, thing(plan, at, t, window), 1.0 / double(aim.at.size()));
  return sum;
}

// A turn through a list of goals: each reached from the one before along the side it began on.
double turned(const std::vector<Gaze>& goals, double t, double rate,
              const std::function<double(const Gaze&, double)>& goal, int last) {
  if (last < 0) return 0;
  const Gaze& g = goals[size_t(last)];
  const double to = goal(g, t);
  if (last == 0 || t - g.from_s > 1.5) return to;
  const double first =
      core::angle_diff(turned(goals, g.from_s, rate, goal, last - 1), goal(g, g.from_s));
  const double takes = core::clamp(std::fabs(first) / rate, 0.2, 0.9);
  const double w = share(0, takes, t - g.from_s);
  if (w >= 1) return to;
  const double from = turned(goals, t, rate, goal, last - 1);
  const double now = first + core::angle_diff(first, to - from);
  return from + now * w;
}

// Which way a move is going, `t` into the film: over a stretch of it, so corners are leant into.
double heading_along(const Move& m, double t) {
  constexpr double kAhead = 18;
  const double s = travelled(m.at.back(), m.to_s - m.from_s, t - m.from_s);
  const double a = core::clamp(s - kAhead / 3, 0, std::max(0.0, m.at.back() - kAhead));
  const Vec3 from = along(m.way, m.at, a), to = along(m.way, m.at, a + kAhead);
  return libm::atan2(to.x - from.x, to.z - from.z);
}

struct Figured {
  const Plan& plan;
  const ActorTrack& a;

  double toward(const Aim& aim, double t, double* pitch = nullptr) const {
    const Vec3 to = middle(plan, aim, t, 0),
               from = add(place(plan, a, t), {0, eyes(plan, a, t), 0});
    const double dx = to.x - from.x, dz = to.z - from.z, flat = core::hypot(dx, dz);
    if (pitch) *pitch = libm::atan2(to.y - from.y, flat);
    return flat > 1e-6 ? libm::atan2(dx, dz) : 0;
  }
  double body(double t) const {
    if (a.player) {
      Taken k;
      return recorded(plan, a, t, k) ? k.yaw : 0;
    }
    const auto goal = [&](const Gaze& g, double at) {
      if (g.to == Gaze::To::aim) return toward(g.aim, at);
      if (g.to == Gaze::To::way) return heading_along(a.moves[size_t(g.move)], at);
      return g.yaw;
    };
    return turned(a.body, t, kTurnRate, goal, std::max(0, begun(a.body, t)));
  }
  void head(double t, double body_yaw, double& yaw, double& pitch) const {
    const int last = begun(a.head, t);
    if (last < 0) {
      yaw = body_yaw, pitch = 0;
      return;
    }
    const auto goal = [&](const Gaze& g, double at) {
      return g.to == Gaze::To::aim ? toward(g.aim, at) : body(at);
    };
    // The first look is turned to from straight ahead.
    const Gaze& g = a.head[size_t(last)];
    const double w = share(0, 0.35, t - g.from_s);
    if (last == 0) {
      const double off = core::angle_diff(body_yaw, goal(g, t));
      yaw = body_yaw + core::clamp(off, -kNeck, kNeck) * w;
    } else {
      const double at = turned(a.head, t, kHeadRate, goal, last);
      yaw = body_yaw + core::clamp(core::angle_diff(body_yaw, at), -kNeck, kNeck);
    }
    const auto nod = [&](const Gaze& to) {
      double p = 0;
      if (to.to == Gaze::To::aim) toward(to.aim, t, &p);
      return core::clamp(p, -kNod, kNod);
    };
    pitch = core::lerp(last > 0 ? nod(a.head[size_t(last - 1)]) : 0, nod(g), w);
  }

  // A clip's time `into` it: round and round, or held at its last picture.
  static double clip_time(const Clip& c, bool loops, double into) {
    if (c.seconds <= 0) return 0;
    if (!loops) return core::clamp(into, 0, c.seconds);
    return into - c.seconds * std::floor(into / c.seconds);
  }

  // The legs' own clip: the walk by the ground covered, or standing.
  void gait(double t, int& clip, double& at) const {
    const Figure& f = *a.figure;
    const Move& m = move_at(a, t);
    if (t < m.to_s && m.on != Move::On::carried && m.length > 1) {
      const Gait& g = m.on == Move::On::feet_run ? f.run : f.walk;
      if (const int c = f.clip(g.clip); c >= 0) {
        const Clip& k = f.clips[size_t(c)];
        const double s = travelled(m.length, m.to_s - m.from_s, t - m.from_s);
        clip = c;
        at = clip_time(k, true, g.stride > 0 ? s / g.stride * k.seconds : t - m.from_s);
        return;
      }
    }
    clip = f.clip(f.idle);
    if (clip >= 0) at = clip_time(f.clips[size_t(clip)], true, t);
  }
  // What it does by a direction, over its legs' own; false when nothing.
  bool told(double t, int& clip, double& at) const {
    const int i = begun(a.clips, t);
    if (i < 0) return false;
    const ClipCue& c = a.clips[size_t(i)];
    if (c.to_s <= c.from_s || (t >= c.to_s && !c.stays)) return false;
    clip = c.clip;
    at = clip_time(a.figure->clips[size_t(clip)], c.loops && t < c.to_s, t - c.from_s);
    return true;
  }
  void doing(double t, bool upper, int& clip, double& at) const {
    clip = -1, at = 0;
    const bool walks = a.figure->upper_free && t < move_at(a, t).to_s;
    if ((upper || !walks) && told(t, clip, at)) return;
    gait(t, clip, at);
  }
  Playing playing(double t, bool upper) const {
    Playing p;
    doing(t, upper, p.clip, p.at_s);
    // The last change of clip within reach: what was playing just before it runs on under it.
    double changed = -1;
    const auto edge = [&](double at) {
      if (at > 0 && at <= t && t - at < kChange) changed = std::max(changed, at);
    };
    for (const ClipCue& c : a.clips) edge(c.from_s), edge(c.stays ? -1 : c.to_s);
    for (const Move& m : a.moves) edge(m.from_s), edge(m.to_s);
    if (changed < 0) return p;
    int before = -1;
    double at = 0;
    doing(changed - 1e-6, upper, before, at);
    if (before < 0 || before == p.clip) return p;
    const Clip& k = a.figure->clips[size_t(before)];
    p.last = before;
    p.last_s = k.loops ? clip_time(k, true, at + t - changed) : at;
    p.last_share = 1 - share(changed, changed + kChange, t);
    return p;
  }

  double mouth(double t, bool& speaking) const {
    const int i = begun(a.speech, t);
    speaking = i >= 0 && t < a.speech[size_t(i)].to_s;
    if (!speaking) return 0;
    const Speech& s = a.speech[size_t(i)];
    const double into = t - s.from_s;
    if (!s.loudness.levels.empty()) {
      const double k = into * s.loudness.per_second;
      const size_t n = s.loudness.levels.size(), at = size_t(std::max(0.0, k));
      if (at >= n) return 0;
      const double a0 = double(s.loudness.levels[at]);
      return core::lerp(a0, double(s.loudness.levels[std::min(at + 1, n - 1)]), k - double(at));
    }
    // No voice: about five syllables a second, no two alike.
    const double beat = std::fabs(libm::sin(into * 15.7));
    return beat * (0.65 + 0.35 * libm::sin(into * 5.3 + 1)) * share(0, 0.08, s.to_s - t);
  }
};

// ---- the camera -------------------------------------------------------------------------------

// The eye's place beside an actor it follows, steadied, with nothing said yet of walls; `head` is
// what it must see.
Vec3 beside_open(const Plan& plan, int actor, double behind, double up, double side, double t,
                 Vec3& head) {
  const ActorTrack& a = plan.actors[size_t(actor)];
  const Figured f{plan, a};
  Vec3 at{0, 0, 0};
  double sx = 0, sz = 0;
  constexpr int kSamples = 11;
  for (int i = 0; i < kSamples; i++) {
    const double s =
        near(plan, a, t, std::max(0.0, t + kFollowSteady * (2.0 * i / (kSamples - 1) - 1)));
    at = add(at, place(plan, a, s), 1.0 / kSamples);
    const double yaw = f.body(s);
    sx += libm::sin(yaw), sz += libm::cos(yaw);
  }
  const double yaw = libm::atan2(sx, sz);
  const Vec3 ahead = look_forward(yaw, 0), right{ahead.z, 0, -ahead.x};
  head = add(at, {0, eyes(plan, a, t), 0});
  Vec3 eye = add(add(head, ahead, -behind), right, side);
  eye.y += up;
  return eye;
}

// The same, this side of a wall. How far it may be is asked for a while before and after: the
// nearest of each stretch, and the mean of those, so it is drawn in before the wall comes and let
// out slowly, and is never past what is open now.
Vec3 beside(const Plan& plan, int actor, double behind, double up, double side, double t) {
  Vec3 head;
  const Vec3 eye = beside_open(plan, actor, behind, up, side, t, head);
  if (!plan.stage.clear) return eye;
  constexpr int kHalf = 6, kAll = kHalf * 4 + 1;  // kGive seconds each side is kHalf of them
  const ActorTrack& a = plan.actors[size_t(actor)];
  double open[kAll];
  for (int i = 0; i < kAll; i++) {
    const double s = near(plan, a, t, std::max(0.0, t + kGive * (i - 2 * kHalf) / kHalf));
    Vec3 h;
    const Vec3 e = beside_open(plan, actor, behind, up, side, s, h);
    const double o = plan.stage.clear(h, e);
    open[i] = o < 1 ? std::max(0.1, o * 0.92) : 1;
  }
  double sum = 0;
  for (int i = kHalf; i <= kAll - 1 - kHalf; i++)
    sum += *std::min_element(open + i - kHalf, open + i + kHalf + 1);
  return lerp3(head, eye, sum / (2 * kHalf + 1));
}

struct Filming {
  const Plan& plan;
  const CameraTrack& c;
  double t;

  double done(const LensMove& m) const { return share(m.from_s, m.to_s, t, m.ease); }

  // What it is aimed at now; false when at nothing. A change of aim is a turn, worked out in
  // `aimed`; for the way in and out the newest aim that is half reached is the one.
  bool subject(Vec3& at) const {
    const Aim* aim = &c.aim;
    for (const LensMove& m : c.moves)
      if (m.verb == Verb::aim && t >= m.from_s && done(m) >= 0.5) aim = &m.aim;
    if (!aim->any()) return false;
    at = middle(plan, *aim, t, kSteady);
    return true;
  }

  // The eye, and what the dolly zooms leave of the lens' tangent.
  Vec3 eye(double& tan_half) const {
    Vec3 e = c.follows >= 0 ? beside(plan, c.follows, c.line->behind, c.line->up, c.line->side, t)
                            : c.eye;
    tan_half = c.tan_half;
    for (const LensMove& m : c.moves) {
      if (t < m.from_s) break;
      const double w = done(m);
      Vec3 at;
      switch (m.verb) {
        case Verb::go:
          e = along(m.way, m.at, m.at.back() * w);
          break;
        case Verb::follow:
          e = lerp3(e, beside(plan, m.aim.at[0].actor, m.behind, m.up, m.side, t), w);
          break;
        case Verb::rise:
          e.y += m.amount * w;
          break;
        case Verb::push:
        case Verb::slide: {
          Vec3 ahead = look_forward(c.yaw, c.line->tilt * core::kPi / 180);
          if (subject(at)) {
            const Vec3 d = add(at, e, -1);
            if (const double n = size(d); n > 1e-6) ahead = {d.x / n, d.y / n, d.z / n};
          }
          if (m.verb == Verb::slide) {
            const double n = std::max(1e-6, core::hypot(ahead.x, ahead.z));
            ahead = {ahead.z / n, 0, -ahead.x / n};
          }
          e = add(e, ahead, m.amount * w);
          break;
        }
        case Verb::orbit: {
          if (m.aim.any())
            at = middle(plan, m.aim, t, kSteady);
          else if (!subject(at))
            break;
          const double s = libm::sin(m.amount * w), k = libm::cos(m.amount * w);
          const double x = e.x - at.x, z = e.z - at.z;
          e.x = at.x + x * k + z * s;
          e.z = at.z - x * s + z * k;
          break;
        }
        case Verb::dolly_zoom: {
          if (!m.aim.any()) break;
          at = middle(plan, m.aim, t, kSteady);
          const double near = core::lerp(1, m.amount, w);
          e = lerp3(at, e, near);
          tan_half /= near;  // as much wider as it is nearer: the subject keeps its size
          break;
        }
        // By the focal length, so a zoom runs as a lens barrel turns.
        case Verb::fov:
          tan_half = 1 / core::lerp(1 / tan_half, 1 / m.amount, w);
          break;
        default:
          break;
      }
    }
    return e;
  }

  // `moves` of its moves counted: a turn to someone new goes the way round that was shorter as it
  // began, however the two have moved since, so it asks what it was aimed at then.
  void aimed(const Vec3& e, size_t moves, double& yaw, double& pitch, double& roll) const {
    const auto look = [&](const Aim& aim, double& y, double& p) {
      const Vec3 at = middle(plan, aim, t, kSteady);
      const double dx = at.x - e.x, dz = at.z - e.z;
      y = libm::atan2(dx, dz);
      p = libm::atan2(at.y - e.y, core::hypot(dx, dz));
    };
    yaw = c.yaw, pitch = 0, roll = c.line->roll * core::kPi / 180;
    if (c.aim.any()) look(c.aim, yaw, pitch);
    double pan = 0, tilt = c.line->tilt * core::kPi / 180;
    for (size_t i = 0; i < moves; i++) {
      const LensMove& m = c.moves[i];
      if (t < m.from_s) break;
      const double w = done(m);
      if (m.verb == Verb::aim) {
        double y, p;
        look(m.aim, y, p);
        double turn = core::angle_diff(yaw, y);
        if (w > 0 && w < 1) {
          const Filming then{plan, c, m.from_s};
          double y0, p0, r0, y1, unused;
          const Vec3 e0 = then.eye(unused);
          then.aimed(e0, i, y0, p0, r0);
          const Vec3 at = middle(plan, m.aim, m.from_s, kSteady);
          y1 = libm::atan2(at.x - e0.x, at.z - e0.z);
          const double first = core::angle_diff(y0, y1);
          turn = first + core::angle_diff(first, turn);
        }
        yaw += turn * w;
        pitch = core::lerp(pitch, p, w);
        // Looking at someone new, it looks at them: what it had turned aside is let go.
        pan *= 1 - w;
        tilt *= 1 - w;
      } else if (m.verb == Verb::pan)
        pan += m.amount * w;
      else if (m.verb == Verb::tilt)
        tilt += m.amount * w;
      else if (m.verb == Verb::roll)
        roll += m.amount * w;
    }
    yaw += pan;
    pitch = core::clamp(pitch + tilt, -1.55, 1.55);
  }

  void unsteady(camera::Pose& pose) const {
    double hand = c.line->handheld, shake = 0;
    for (const LensMove& m : c.moves) {
      if (t < m.from_s) break;
      if (m.verb == Verb::handheld) hand = core::lerp(hand, m.amount, done(m));
      if (m.verb == Verb::shake && t < m.to_s) {
        const double left = 1 - (t - m.from_s) / (m.to_s - m.from_s);
        shake = std::max(shake, m.amount * left * left);
      }
    }
    const double unit = 1 / plan.stage.unit_m;
    const uint32_t seed = static_cast<uint32_t>(&c - plan.cameras.data()) + 1;
    const auto add_waves = [&](camera::ShakeRow row, double k, uint32_t s) {
      row.offset_m *= unit;
      camera::place_shake(camera::waves_at(row, camera::make_waves(s), t, k), pose);
    };
    if (hand > 0) add_waves({0, 1, 0.012, 0.010, 0.006, 0.02, 0.9}, hand, seed * 2);
    if (shake > 0) add_waves({}, shake, seed * 2 + 1);
  }

  void glass(const camera::Pose& pose, Lens& lens) const {
    const auto distance = [&](const Aim& aim) {
      const Vec3 d = add(middle(plan, aim, t, kSteady), pose.eye, -1);
      const Vec3 f = look_forward(pose.yaw, pose.pitch);
      return std::max(1.0, d.x * f.x + d.y * f.y + d.z * f.z);
    };
    Vec3 at;
    double focus = 0;
    if (c.focus.any())
      focus = distance(c.focus);
    else if (c.line->focus_at > 0)
      focus = c.line->focus_at;
    else if (subject(at)) {
      Aim on;
      on.at.push_back({-1, -1, at});
      focus = distance(on);
    }
    double aperture = c.aperture;
    for (const LensMove& m : c.moves) {
      if (t < m.from_s) break;
      const double w = done(m);
      if (m.verb == Verb::focus) {
        const double to = m.aim.any() ? distance(m.aim) : m.amount;
        // By one over the distance, as a focus ring turns.
        focus = focus > 0 ? 1 / core::lerp(1 / focus, 1 / to, w) : to;
      } else if (m.verb == Verb::aperture) {
        const double from = aperture > 0 ? 1 / aperture : 0;
        const double open = core::lerp(from, m.amount > 0 ? 1 / m.amount : 0, w);
        aperture = open > 1e-4 ? 1 / open : 0;
      }
    }
    lens.focus = focus;
    lens.aperture = focus > 0 ? aperture : 0;
    lens.mm = plan.script.sensor / 2 / libm::tan(pose.fov_y / 2);
  }
};

}  // namespace

Vec3 actor_place(const Plan& plan, int actor, double t) {
  return place(plan, plan.actors[size_t(actor)], t);
}

camera::Pose camera_pose(const Plan& plan, int camera, double t, Lens* lens) {
  const Filming f{plan, plan.cameras[size_t(camera)], t};
  camera::Pose p;
  double tan_half = 0.5;
  p.eye = f.eye(tan_half);
  p.fov_y = 2 * libm::atan(core::clamp(tan_half, 0.005, 6));
  f.aimed(p.eye, f.c.moves.size(), p.yaw, p.pitch, p.roll);
  if (lens) f.glass(p, *lens);
  f.unsteady(p);
  return p;
}

double lens_blur(const Lens& lens, double unit_m, double sensor_mm) {
  if (lens.aperture <= 0 || lens.focus <= 0) return 0;
  const double focus = std::max(lens.focus * unit_m * 1000, lens.mm * 1.5);
  const double circle = lens.mm * lens.mm / lens.aperture / (focus - lens.mm);
  return std::min(circle / (kGate * sensor_mm / 24), 4.0);
}

namespace {

camera::Pose shot_pose(const Plan& plan, const Shot& shot, double t, Lens& lens) {
  if (shot.eyes < 0) return camera_pose(plan, shot.camera, t, &lens);
  const ActorTrack& a = plan.actors[size_t(shot.eyes)];
  const Figured f{plan, a};
  camera::Pose p;
  p.eye = add(place(plan, a, t), {0, eyes(plan, a, t), 0});
  Taken k;
  if (a.player) {
    if (recorded(plan, a, t, k)) p.yaw = k.yaw, p.pitch = k.pitch;
  } else {
    f.head(t, f.body(t), p.yaw, p.pitch);
  }
  p.fov_y = camera::fov_y_of(std::min(plan.script.fov, 170.0) * core::kPi / 180);
  lens.mm = plan.script.sensor / 2 / libm::tan(p.fov_y / 2);
  return p;
}

}  // namespace

Moment moment_at(const Plan& plan, double t) {
  Moment m;
  m.t = t = core::clamp(t, 0, plan.seconds);
  m.picture = plan.script.picture;
  for (size_t i = 0; i < plan.actors.size(); i++) {
    const ActorTrack& a = plan.actors[i];
    if (a.player) continue;  // the recording itself shows them
    if (!a.seen[size_t(std::max(0, begun(a.seen, t)))].there) continue;
    const Figured f{plan, a};
    ActorMoment x;
    x.actor = static_cast<int>(i);
    x.pos = place(plan, a, t);
    const Move& mv = move_at(a, t);
    x.moving = t < mv.to_s && mv.at.back() > 0;
    if (x.moving) {
      constexpr double kD = 1.0 / 120;
      const double t0 = std::max(mv.from_s, t - kD), t1 = std::min(mv.to_s, t + kD);
      x.vel = add({0, 0, 0}, add(place(plan, a, t1), place(plan, a, t0), -1), 1 / (t1 - t0));
    }
    x.yaw = f.body(t);
    f.head(t, x.yaw, x.look_yaw, x.look_pitch);
    if (a.figure) {
      x.legs = f.playing(t, false);
      x.upper = a.figure->upper_free ? f.playing(t, true) : x.legs;
    }
    x.mouth = core::clamp(f.mouth(t, x.speaking), 0, 1);
    x.holds = &a.held[size_t(std::max(0, begun(a.held, t)))].thing;
    m.actors.push_back(x);
  }

  if (const Stretch* st = plan.stretch(std::min(t, plan.seconds - 1e-6)))
    m.source = {&plan.footage[size_t(st->footage)], st->footage, st->at(t), st->speed(t)};

  m.shot = std::max(0, begun(plan.shots, t));
  const Shot& shot = plan.shots[size_t(m.shot)];
  m.camera = shot.camera;
  m.eyes = shot.eyes;
  m.pose = shot_pose(plan, shot, t, m.lens);
  m.blur = lens_blur(m.lens, plan.stage.unit_m, plan.script.sensor);
  if (m.shot > 0 && t < shot.from_s + shot.blend_s) {
    const double w = share(shot.from_s, shot.from_s + shot.blend_s, t);
    Lens before;
    const camera::Pose p = shot_pose(plan, plan.shots[size_t(m.shot - 1)], t, before);
    m.pose = camera::blend_pose(p, m.pose, w);
    m.blur = core::lerp(lens_blur(before, plan.stage.unit_m, plan.script.sensor), m.blur, w);
    m.lens.focus = core::lerp(before.focus, m.lens.focus, w);
  }

  if (const int i = begun(plan.fades, t); i >= 0) {
    const Fade& f = plan.fades[size_t(i)];
    const double w = share(f.from_s, f.to_s, t);
    m.fade = f.out ? w : 1 - w;
  } else if (!plan.fades.empty() && !plan.fades[0].out) {
    m.fade = 1;  // a film that fades in first is black until it does
  }

  for (const Happening& h : plan.happenings) {
    if (h.from_s > t) break;
    if (t >= h.to_s) continue;
    Under u{&h, t - h.from_s, h.from};
    if (h.flies) u.pos = lerp3(h.from, h.to, (t - h.from_s) / (h.to_s - h.from_s));
    m.under.push_back(u);
  }
  for (const Subtitle& s : plan.subtitles) {
    if (s.from_s > t) break;
    if (t < s.to_s) m.words.push_back(&s);
  }
  return m;
}

}  // namespace ge::movie
