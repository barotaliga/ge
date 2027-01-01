// A moment worked out (moment.hpp). Every function here takes the time and keeps nothing.
//
// ge:summary moment_at: places, turns, looks, clips, mouths; the camera's moves, aim and lens
// ge:keywords movie moment_at camera_pose actor_place lens_blur dolly-zoom orbit push handheld
// ge:skill movie
// ge:test tests/movie_moment_test.cpp
#include "movie/moment.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

#include "camera/shake.hpp"
#include "camera/transition.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "movie/faces.hpp"
#include "movie/flights.hpp"
#include "movie/page.hpp"

namespace ge::movie {
namespace {

namespace libm = core::libm;
using camera::look_forward;

constexpr double kTurnRate = 6.5;          // a body's turn, rad a second at its middle
constexpr double kHeadRate = 9;            // a head's
constexpr double kNeck = 1.2, kNod = 0.7;  // as far as a head turns and nods, rad
constexpr double kChange = 0.15;           // one animation into the next, s
constexpr double kTick = 1.0 / 40;         // what steadies a camera is asked for at these times, s
constexpr double kSteady = 0.3;            // a lens' aim is steadied over this either way, s
constexpr double kFollowSteady = 0.5;      // a following camera's place, s
constexpr double kTurnSteady = 0.9;        // and the way it looks from, s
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
Vec3 place(const Plan& plan, const ActorTrack& a, double t) {
  if (a.flies) return a.flight.at(flown(plan, a.flight, t));
  if (a.player) {
    Taken k;
    return recorded(plan, a, t, k) ? k.pos : Vec3{0, 0, 0};
  }
  const Move& m = move_at(a, t);
  return moved(m, plan.since(m.from_s, t));
}

double eyes(const Plan& plan, const ActorTrack& a, double t) {
  if (a.player) {
    Taken k;
    const FootagePlayer* p = recorded(plan, a, t, k);
    return p ? p->eyes : 0;
  }
  return a.figure ? a.figure->eyes : 0;
}

// STEADY. A camera must never shake, so what steadies it is asked for at fixed times, whole ticks
// of the film's clock, each weighed by how far it is from now: the weights are what changes from
// picture to picture, and they change smoothly whatever one tick finds. Asked for at times that
// slide along with the picture, one post in the way for a moment is found now and missed in the
// next. The weights sum to 1 for a `half` of whole ticks.
template <class F>
void ticks(double t, double half, F&& each) {
  const int first = static_cast<int>(std::ceil((t - half) / kTick)),
            last = static_cast<int>(std::floor((t + half) / kTick));
  for (int k = first; k <= last; k++) {
    const double off = (k * kTick - t) / half;
    if (std::fabs(off) < 1) each(k, (1 + libm::cos(core::kPi * off)) / 2 * kTick / half);
  }
}

// The shot a camera is asked about: it stays with one life of whoever it films.
struct Take {
  double from_s = 0, to_s = 1e9;
};

// How long somebody's way holds together around `t`: the scene's recording, and no leap in it. A
// leap near the end of a shot is not followed, the shot stays where it began; one soon after its
// beginning is waited for at the other end; a leap in the middle is a cut.
struct Life {
  double from_s = 0, to_s = 1e9;
  double held(double t) const { return core::clamp(t, from_s, to_s); }
};
Life life_of(const Plan& plan, const ActorTrack& a, const Take& take, double t) {
  constexpr double kJustBefore = 1e-6, kStays = 2.5, kStaysAtGate = 0.6;
  Life l;
  const Stretch* st = a.player ? plan.stretch(t) : nullptr;
  if (st) l = {st->from_s, st->to_s - kJustBefore};
  // How long the shot goes on, or has, by the recording's clock: slowed down, it stays longer.
  const auto lasts = [&](double from, double to) {
    return st ? st->at(std::min(to, st->to_s)) - st->at(std::max(from, st->from_s)) : to - from;
  };
  for (const Leap& leap : a.leaps) {
    bool over = leap.at_s <= t;
    if (leap.at_s > take.from_s && leap.at_s < take.to_s) {
      const double before = lasts(take.from_s, leap.at_s), after = lasts(leap.at_s, take.to_s);
      const double stays = leap.reborn ? kStays : kStaysAtGate;
      if (after <= before && after <= stays)
        over = false;
      else if (before <= stays)
        over = true;
    }
    if (over)
      l.from_s = std::max(l.from_s, leap.at_s);
    else
      l.to_s = std::min(l.to_s, leap.at_s - kJustBefore);
  }
  return l;
}

Vec3 steady_place(const Plan& plan, const ActorTrack& a, const Take& take, double t, double half) {
  const Life life = life_of(plan, a, take, t);
  Vec3 sum{0, 0, 0};
  ticks(t, half, [&](int k, double w) { sum = add(sum, place(plan, a, life.held(k * kTick)), w); });
  return sum;
}

// What an aim is on, for a body or a head: as it is now.
Vec3 middle(const Plan& plan, const Aim& aim, double t) {
  Vec3 sum{0, 0, 0};
  for (const Aim::At& at : aim.at) {
    Vec3 one = at.pos;
    if (at.camera >= 0)
      one = camera_pose(plan, at.camera, t).eye;
    else if (at.actor >= 0) {
      const ActorTrack& a = plan.actors[size_t(at.actor)];
      one = add(place(plan, a, t), {0, eyes(plan, a, t), 0});
    }
    sum = add(sum, one, 1.0 / double(aim.at.size()));
  }
  return sum;
}

// A turn through a list of goals: each reached from the one before along the side it began on; one
// that stands since `scene` began is there at once.
double turned(const Plan& plan, const std::vector<Gaze>& goals, double t, double rate,
              const std::function<double(const Gaze&, double)>& goal, int last, double scene = -1) {
  if (last < 0) return 0;
  const Gaze& g = goals[size_t(last)];
  const double to = goal(g, t);
  const double into = plan.since(g.from_s, t);
  if (last == 0 || into > 1.5 || g.from_s <= scene) return to;
  const double first = core::angle_diff(turned(plan, goals, g.from_s, rate, goal, last - 1, scene),
                                        goal(g, g.from_s));
  const double takes = core::clamp(std::fabs(first) / rate, 0.2, 0.9);
  const double w = share(0, takes, into);
  if (w >= 1) return to;
  const double from = turned(plan, goals, t, rate, goal, last - 1, scene);
  const double now = first + core::angle_diff(first, to - from);
  return from + now * w;
}

// Which way a move is going, `t` into it: over a stretch of it, so corners are leant into.
double heading_along(const Move& m, double t) {
  constexpr double kAhead = 18;
  const double s = travelled(m.at.back(), m.seconds, t, m.ease);
  const double a = core::clamp(s - kAhead / 3, 0, std::max(0.0, m.at.back() - kAhead));
  const Vec3 from = along(m.way, m.at, a), to = along(m.way, m.at, a + kAhead);
  return libm::atan2(to.x - from.x, to.z - from.z);
}

struct Figured {
  const Plan& plan;
  const ActorTrack& a;

  double toward(const Aim& aim, double t, double* pitch = nullptr) const {
    const Vec3 to = middle(plan, aim, t), from = add(place(plan, a, t), {0, eyes(plan, a, t), 0});
    const double dx = to.x - from.x, dz = to.z - from.z, flat = core::hypot(dx, dz);
    if (pitch) *pitch = libm::atan2(to.y - from.y, flat);
    return flat > 1e-6 ? libm::atan2(dx, dz) : 0;
  }
  double body(double t) const {
    if (const Death* d = a.dead(t)) t = d->from_s;  // the dead turn to nobody
    if (a.flies) {
      const Vec3 dir = a.flight.heading(flown(plan, a.flight, t));
      return libm::atan2(dir.x, dir.z);
    }
    const auto goal = [&](const Gaze& g, double at) {
      if (g.to == Gaze::To::aim) return toward(g.aim, at);
      if (g.to == Gaze::To::yaw) return g.yaw;
      if (a.player) {
        Taken k;
        if (!recorded(plan, a, at, k)) return 0.0;
        return g.to == Gaze::To::way ? k.way : k.yaw;
      }
      const Move& m = g.move >= 0 ? a.moves[size_t(g.move)] : on_the_way(at);
      if (m.at.back() <= 0) return 0.0;
      return heading_along(m, core::clamp(plan.since(m.from_s, at), 0, m.seconds));
    };
    return turned(plan, a.body, t, kTurnRate, goal, std::max(0, begun(a.body, t)), scene_of(t));
  }
  // The move that says which way somebody goes at `t`, or last went.
  const Move& on_the_way(double t) const {
    int i = std::max(0, begun(a.moves, t));
    while (i > 0 && a.moves[size_t(i)].at.back() <= 0) i--;
    return a.moves[size_t(i)];
  }
  // A recording's scene begins with everyone turned as its first lines say.
  double scene_of(double t) const {
    const Stretch* s = a.player ? plan.stretch(t) : nullptr;
    return s ? s->from_s : -1;
  }
  // Whether the film turns this player now, and where: the whole figure with the weapon, no neck
  // holding it back.
  bool faced(double t, double& yaw, double& pitch) const {
    Taken k;
    const FootagePlayer* p = recorded(plan, a, t, k);
    if (!p) return false;
    yaw = k.yaw, pitch = k.pitch;
    const auto told = [&](const std::vector<Gaze>& list) {
      const int i = begun(list, t);
      if (i < 0) return false;
      return list[size_t(i)].to != Gaze::To::recorded ||
             (i > 0 && list[size_t(i)].from_s > scene_of(t) && t < list[size_t(i)].from_s + 1.5);
    };
    if (!told(a.body) && !told(a.head)) return p->guessed;
    const auto goal = [&](const Gaze& g, double at) {
      return g.to == Gaze::To::aim ? toward(g.aim, at)
                                   : body(at) + (g.to == Gaze::To::angles ? g.yaw : 0);
    };
    const auto nod = [&](const Gaze& g) {
      double up = g.to == Gaze::To::recorded ? k.pitch : g.pitch;
      if (g.to == Gaze::To::aim) toward(g.aim, t, &up);
      return up;
    };
    const int i = std::max(0, begun(a.head, t));
    yaw = turned(plan, a.head, t, kHeadRate, goal, i, scene_of(t));
    const Gaze& g = a.head[size_t(i)];
    const double w =
        i == 0 || g.from_s <= scene_of(t) ? 1 : share(0, 0.35, plan.since(g.from_s, t));
    pitch = w < 1 ? core::lerp(nod(a.head[size_t(i - 1)]), nod(g), w) : nod(g);
    return true;
  }
  void head(double t, double body_yaw, double& yaw, double& pitch) const {
    if (const Death* d = a.dead(t)) t = d->from_s;
    const int last = begun(a.head, t);
    if (last < 0) {
      yaw = body_yaw, pitch = 0;
      return;
    }
    const auto goal = [&](const Gaze& g, double at) {
      return g.to == Gaze::To::aim ? toward(g.aim, at)
                                   : body(at) + (g.to == Gaze::To::angles ? g.yaw : 0);
    };
    // The first look is turned to from straight ahead.
    const Gaze& g = a.head[size_t(last)];
    const double w = share(0, 0.35, plan.since(g.from_s, t));
    if (last == 0) {
      const double off = core::angle_diff(body_yaw, goal(g, t));
      yaw = body_yaw + core::clamp(off, -kNeck, kNeck) * w;
    } else {
      const double at = turned(plan, a.head, t, kHeadRate, goal, last);
      yaw = body_yaw + core::clamp(core::angle_diff(body_yaw, at), -kNeck, kNeck);
    }
    const auto nod = [&](const Gaze& to) {
      if (to.to == Gaze::To::angles) return to.pitch;  // as far as it was told to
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
    const double into = plan.since(m.from_s, t);
    if (t < m.to_s && m.feet() && m.length > 1) {
      const Gait& g = m.on == Move::On::feet_run ? f.run : f.walk;
      if (const int c = f.clip(g.clip); c >= 0) {
        const Clip& k = f.clips[size_t(c)];
        const double s = travelled(m.length, m.seconds, into, m.ease);
        clip = c;
        at = clip_time(k, true, g.stride > 0 ? s / g.stride * k.seconds : into);
        return;
      }
    }
    if (t < m.to_s && m.on == Move::On::air) {
      if (const int c = f.clip(f.air); c >= 0) {
        clip = c;
        at = clip_time(f.clips[size_t(c)], f.clips[size_t(c)].loops, into);
        return;
      }
    }
    clip = f.clip(f.idle);
    if (clip >= 0) at = clip_time(f.clips[size_t(clip)], true, plan.clock.at(t));
  }
  // What it does by a direction, over its legs' own; false when nothing.
  bool told(double t, int& clip, double& at) const {
    const int i = begun(a.clips, t);
    if (i < 0) return false;
    const ClipCue& c = a.clips[size_t(i)];
    if (c.to_s <= c.from_s || (t >= c.to_s && !c.stays)) return false;
    clip = c.clip;
    at = clip_time(a.figure->clips[size_t(clip)], c.loops && t < c.to_s, plan.since(c.from_s, t));
    return true;
  }
  void doing(double t, bool upper, int& clip, double& at) const {
    clip = -1, at = 0;
    const Move& m = move_at(a, t);
    const bool walks = a.figure->upper_free && m.feet() && t < m.to_s;
    if ((upper || !walks) && told(t, clip, at)) return;
    gait(t, clip, at);
  }
  Playing playing(double t, bool upper) const {
    Playing p;
    doing(t, upper, p.clip, p.at_s);
    // The last change of clip within reach: what was playing just before it runs on under it.
    double changed = -1;
    const auto edge = [&](double at) {
      if (at > 0 && at <= t && plan.since(at, t) < kChange) changed = std::max(changed, at);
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
    const double ago = plan.since(changed, t);
    p.last_s = k.loops ? clip_time(k, true, at + ago) : at;
    p.last_share = 1 - share(0, kChange, ago);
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

// Somebody a camera follows, tick by tick around now: where they are and the way they face, that
// unwound, so half a turn in a flick is a turn and never the other way round.
class Trail {
 public:
  Trail(const Plan& plan, int actor, const Take& take, double t) : actor_(actor) {
    const ActorTrack& a = plan.actors[size_t(actor)];
    if (a.flies) {
      shot(plan, a.flight, t);
      return;
    }
    const Figured f{plan, a};
    const Life life = life_of(plan, a, take, t);
    first_ = static_cast<int>(std::floor((t - kReach) / kTick));
    for (int i = 0; i < kAll; i++) {
      const double s = life.held((first_ + i) * kTick), yaw = f.body(s);
      pos_[size_t(i)] = place(plan, a, s);
      yaw_[size_t(i)] = i ? yaw_[size_t(i - 1)] + core::angle_diff(yaw_[size_t(i - 1)], yaw) : yaw;
    }
    eyes_ = eyes(plan, a, life.held(t));
  }
  int actor() const { return actor_; }
  // What a camera is aimed at: of something just shot, a little ahead of it, or a camera that sets
  // out from the muzzle would look down on it.
  Vec3 head(double t) const {
    return flies_ ? add(middle(t), ahead(t), 110 * libm::exp(-run(t) / 70)) : middle(t);
  }
  Vec3 middle(double t) const {
    Vec3 at{0, eyes_, 0};
    ticks(t, flies_ ? kShotSteady : kFollowSteady,
          [&](int k, double w) { at = add(at, pos_[size_t(k - first_)], w); });
    return at;
  }
  Vec3 beside(double t, double behind, double up, double side) const {
    if (flies_) {
      // It sets out from the muzzle and falls back to its distance as what it follows pulls away.
      const double near = std::min(behind, 16.0), rest = behind - near;
      if (rest > 0) behind = near + rest * (1 - libm::exp(-run(t) / rest));
      const Vec3 on = ahead(t);
      const double flat = core::hypot(on.x, on.z);
      const Vec3 right = flat > 1e-3 ? Vec3{on.z / flat, 0, -on.x / flat} : Vec3{1, 0, 0};
      Vec3 eye = add(add(middle(t), on, -behind), right, side);
      eye.y += up;
      return eye;
    }
    double yaw = 0;
    ticks(t, kTurnSteady, [&](int k, double w) { yaw += yaw_[size_t(k - first_)] * w; });
    const Vec3 ahead = look_forward(yaw, 0), right{ahead.z, 0, -ahead.x};
    Vec3 eye = add(add(middle(t), ahead, -behind), right, side);
    eye.y += up;
    return eye;
  }

 private:
  static constexpr double kShotSteady = 0.1, kShotTurn = 0.3;  // of something shot, s
  static constexpr double kReach = kGive * 2 + kTurnSteady + kTick;
  static constexpr int kAll = static_cast<int>(kReach * 2 / kTick) + 3;
  int actor_, first_ = 0;
  std::array<Vec3, kAll> pos_;
  std::array<double, kAll> yaw_{};
  double eyes_ = 0;
  // Something shot: the way it goes at each tick, and how far it has come.
  bool flies_ = false;
  std::array<Vec3, kAll> ahead_;
  std::array<double, kAll> run_{};

  // A camera does not stop as a shot does: it slows down over the last of the way.
  void shot(const Plan& plan, const Flight& f, double t) {
    flies_ = true;
    const double d = f.seconds, soft = std::min(0.12, d / 3), length = f.length();
    first_ = static_cast<int>(std::floor((t - kReach) / kTick));
    for (int i = 0; i < kAll; i++) {
      double s = std::max(0.0, flown(plan, f, (first_ + i) * kTick));
      if (soft > 0 && s > d - soft) {
        const double left = std::max(0.0, d + soft - s);
        s = d - left * left / soft / 4;
      }
      pos_[size_t(i)] = f.at(s);
      ahead_[size_t(i)] = f.heading(s);
      run_[size_t(i)] = d > 0 ? length * s / d : 0;
    }
  }
  Vec3 ahead(double t) const {
    Vec3 sum{0, 0, 0};
    ticks(t, kShotTurn, [&](int k, double w) { sum = add(sum, ahead_[size_t(k - first_)], w); });
    const double n = size(sum);
    return n > 1e-6 ? Vec3{sum.x / n, sum.y / n, sum.z / n} : Vec3{0, 0, 1};
  }
  double run(double t) const {
    double sum = 0;
    ticks(t, kShotSteady, [&](int k, double w) { sum += run_[size_t(k - first_)] * w; });
    return sum;
  }
};

struct Filming {
  const Plan& plan;
  const CameraTrack& c;
  double t;
  Take take;
  std::vector<Trail> trails;  // of those it follows, sooner or later

  Filming(const Plan& p, const CameraTrack& camera, double at, const Take& shot)
      : plan(p), c(camera), t(at), take(shot) {
    if (c.follows >= 0) trails.emplace_back(p, c.follows, shot, at);
    for (const LensMove& m : c.moves)
      if (m.verb == Verb::follow && !trail(m.aim.at[0].actor))
        trails.emplace_back(p, m.aim.at[0].actor, shot, at);
  }
  const Trail* trail(int actor) const {
    for (const Trail& k : trails)
      if (k.actor() == actor) return &k;
    return nullptr;
  }

  // What an aim is on, steadied. Whoever the camera follows is steadied as its own place is: close
  // to them, the two would else pass each other.
  Vec3 on(const Aim& aim, double at_s) const {
    Vec3 sum{0, 0, 0};
    for (const Aim::At& at : aim.at) {
      Vec3 one = at.pos;
      if (at.camera >= 0)
        one = camera_pose(plan, at.camera, at_s).eye;
      else if (const Trail* k = trail(at.actor))
        one = k->head(at_s);
      else if (at.actor >= 0) {
        const ActorTrack& a = plan.actors[size_t(at.actor)];
        const double seen = life_of(plan, a, take, at_s).held(at_s);
        one = add(steady_place(plan, a, take, at_s, kSteady), {0, eyes(plan, a, seen), 0});
      }
      sum = add(sum, one, 1.0 / double(aim.at.size()));
    }
    return sum;
  }

  double done(const LensMove& m) const { return done(m, t); }
  static double done(const LensMove& m, double at) { return share(m.from_s, m.to_s, at, m.ease); }

  // What it is aimed at now; false when at nothing. A change of aim is a turn, worked out in
  // `aimed`; for the way in and out it is somewhere between the two, never one and then the other.
  bool subject(Vec3& at) const { return subject(at, t); }
  bool subject(Vec3& at, double when) const {
    bool any = c.aim.any();
    if (any) at = on(c.aim, when);
    for (const LensMove& m : c.moves) {
      if (when < m.from_s) break;
      if (m.verb != Verb::aim || !m.aim.any()) continue;
      const Vec3 to = on(m.aim, when);
      at = any ? lerp3(at, to, done(m, when)) : to;
      any = true;
    }
    return any;
  }

  // The eye with nothing said yet of walls, and what the dolly zooms leave of the lens' tangent.
  // `head` is what it must see, as far as it is `bound` to it: 1 following, 0 on its own.
  struct Open {
    Vec3 eye, head{0, 0, 0};
    double bound = 0, tan_half = 0.5;
    double lean = 0;  // a lively camera's
  };
  Open open(double when) const {
    Open o;
    o.eye = c.eye;
    if (c.follows >= 0) {
      const Trail& k = *trail(c.follows);
      o = {k.beside(when, c.line->behind, c.line->up, c.line->side), k.middle(when), 1};
    }
    Vec3& e = o.eye;
    double& tan_half = o.tan_half;
    tan_half = c.tan_half;
    double lively = c.line->lively;
    for (const LensMove& m : c.moves) {
      if (when < m.from_s) break;
      const double w = done(m, when);
      Vec3 at{0, 0, 0};
      switch (m.verb) {
        case Verb::go:
          // From where it is, were that not quite where the way begins.
          e = add(along(m.way, m.at, m.at.back() * w), add(e, m.way[0], -1), 1 - w);
          o.bound *= 1 - w;
          break;
        case Verb::follow: {
          const Trail& k = *trail(m.aim.at[0].actor);
          e = lerp3(e, k.beside(when, m.behind, m.up, m.side), w);
          o.head = o.bound > 0 ? lerp3(o.head, k.middle(when), w) : k.middle(when);
          o.bound = core::lerp(o.bound, 1, w);
          if (m.lively >= 0) lively = core::lerp(lively, m.lively, w);
          break;
        }
        case Verb::lively:
          lively = core::lerp(lively, m.amount, w);
          break;
        case Verb::rise:
          e.y += m.amount * w;
          break;
        case Verb::push:
        case Verb::slide: {
          Vec3 ahead = look_forward(c.yaw, c.line->tilt * core::kPi / 180);
          if (subject(at, when)) {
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
            at = on(m.aim, when);
          else if (!subject(at, when))
            break;
          const double s = libm::sin(m.amount * w), k = libm::cos(m.amount * w);
          const double x = e.x - at.x, z = e.z - at.z;
          e.x = at.x + x * k + z * s;
          e.z = at.z - x * s + z * k;
          break;
        }
        case Verb::dolly_zoom: {
          if (!m.aim.any()) break;
          at = on(m.aim, when);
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
    if (lively > 0 && o.bound > 0) swing(o, when, lively * o.bound);
    return o;
  }

  // Round what it follows and up and down, as someone who flies after it would.
  void swing(Open& o, double when, double lively) const {
    const Swing by = swing_at(when - std::min(take.from_s, when), lively,
                              static_cast<int>(&c - plan.cameras.data()));
    const Vec3 off = add(o.eye, o.head, -1);
    const double flat = core::hypot(off.x, off.z), far = size(off) * by.far;
    const double yaw = libm::atan2(off.x, off.z) + by.round;
    const double up = core::clamp(libm::atan2(off.y, flat) + by.lift, -1.4, 1.4);
    o.eye = add(o.head, look_forward(yaw, up), far);
    o.lean = by.lean;
  }

  // The same, this side of a wall. How far it may be is asked for at every tick around: the
  // nearest of each stretch of them, and those weighed, so it is drawn in before the wall comes and
  // let out slowly, and is never past what is open now.
  Vec3 eye(double& tan_half, double* open_share = nullptr) const {
    const Open now = open(t);
    tan_half = now.tan_half;
    if (open_share) *open_share = 1;
    if (!plan.stage.clear || trails.empty()) return now.eye;
    constexpr int kHalf = static_cast<int>(kGive / (kTick * 0.999)), kAll = kHalf * 4 + 3;
    const int first = static_cast<int>(std::floor(t / kTick)) - kHalf * 2;
    // Never into the next scene: it may be another map.
    const Stretch* st = plan.stretch(std::min(t, plan.seconds - 1e-6));
    const Footage* walls = st ? &plan.footage[size_t(st->footage)] : nullptr;
    std::array<double, kAll> clear;
    for (int i = 0; i < kAll; i++) {
      const double when = std::max(0.0, (first + i) * kTick);
      const Open o = open(st ? core::clamp(when, st->from_s, st->to_s - 1e-6) : when);
      const double c1 = o.bound > 0 ? plan.stage.clear(o.head, o.eye, walls) : 1;
      clear[size_t(i)] = c1 < 1 ? core::lerp(1, std::max(0.1, c1 * 0.92), o.bound) : 1;
    }
    double sum = 0;
    ticks(t, kGive, [&](int k, double w) {
      const auto mid = clear.begin() + (k - first);
      sum += w * *std::min_element(mid - std::min(kHalf, k - first),
                                   mid + std::min(kHalf + 1, kAll - (k - first)));
    });
    if (open_share) *open_share = sum;
    return sum < 1 ? lerp3(now.head, now.eye, sum) : now.eye;
  }

  // `moves` of its moves counted: a turn to someone new goes the way round that was shorter as it
  // began, however the two have moved since, so it asks what it was aimed at then.
  void aimed(const Vec3& e, size_t moves, double& yaw, double& pitch, double& roll) const {
    const auto look = [&](const Aim& aim, double& y, double& p) {
      const Vec3 at = on(aim, t);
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
          const Filming then(plan, c, m.from_s, take);
          double y0, p0, r0, y1, unused;
          const Vec3 e0 = then.eye(unused);
          then.aimed(e0, i, y0, p0, r0);
          const Vec3 at = then.on(m.aim, m.from_s);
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
      const Vec3 d = add(on(aim, t), pose.eye, -1);
      const Vec3 f = look_forward(pose.yaw, pose.pitch);
      return std::max(1.0, d.x * f.x + d.y * f.y + d.z * f.z);
    };
    Vec3 at{0, 0, 0};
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

double actor_yaw(const Plan& plan, int actor, double t) {
  return Figured{plan, plan.actors[size_t(actor)]}.body(t);
}

Vec3 actor_place(const Plan& plan, int actor, double t) {
  return place(plan, plan.actors[size_t(actor)], t);
}

namespace {

// The shot this camera is in at `t`, or was last; the way in to the next one is its own still.
Take take_of(const Plan& plan, int camera, double t) {
  Take take;
  for (size_t i = 0; i < plan.shots.size() && plan.shots[i].from_s <= t; i++) {
    if (plan.shots[i].camera != camera) continue;
    const bool last = i + 1 == plan.shots.size();
    take = {plan.shots[i].from_s,
            last ? plan.seconds : plan.shots[i + 1].from_s + plan.shots[i + 1].blend_s};
  }
  return take;
}

}  // namespace

camera::Pose camera_pose(const Plan& plan, int camera, double t, Lens* lens, camera::Pose* steady) {
  const Filming f(plan, plan.cameras[size_t(camera)], t, take_of(plan, camera, t));
  camera::Pose p;
  double tan_half = 0.5;
  p.eye = f.eye(tan_half, lens ? &lens->open : nullptr);
  p.fov_y = 2 * libm::atan(core::clamp(tan_half, 0.005, 6));
  f.aimed(p.eye, f.c.moves.size(), p.yaw, p.pitch, p.roll);
  p.roll += f.open(t).lean;
  if (lens) f.glass(p, *lens);
  if (steady) *steady = p;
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

camera::Pose shot_pose(const Plan& plan, const Shot& shot, double t, Lens& lens,
                       camera::Pose& steady) {
  if (shot.camera < 0 && shot.eyes < 0) {
    const camera::Pose p = steady = page_pose();
    lens = {plan.script.sensor / 2 / libm::tan(p.fov_y / 2), 0, 0};
    return p;
  }
  if (shot.eyes < 0) return camera_pose(plan, shot.camera, t, &lens, &steady);
  const ActorTrack& a = plan.actors[size_t(shot.eyes)];
  const Figured f{plan, a};
  camera::Pose p;
  p.eye = add(place(plan, a, t), {0, eyes(plan, a, t), 0});
  if (a.player) {
    f.faced(t, p.yaw, p.pitch);
  } else {
    f.head(t, f.body(t), p.yaw, p.pitch);
  }
  p.fov_y = camera::fov_y_of(std::min(plan.script.fov, 170.0) * core::kPi / 180);
  lens.mm = plan.script.sensor / 2 / libm::tan(p.fov_y / 2);
  steady = p;
  return p;
}

}  // namespace

Moment moment_at(const Plan& plan, double t) {
  Moment m;
  m.t = t = core::clamp(t, 0, plan.seconds);
  m.picture = plan.script.picture;
  m.page = plan.page(std::min(t, plan.seconds - 1e-6));
  for (size_t i = 0; i < plan.actors.size(); i++) {
    const ActorTrack& a = plan.actors[i];
    if (a.player || a.flies) continue;  // the recording itself shows them, `under` what is shot
    const Posed* posed = nullptr;
    if (m.page) {
      for (const Posed& p : a.posed)
        if (t >= p.from_s && t < p.to_s) posed = &p;
      if (!posed) continue;
    }
    if (!m.page && !a.seen[size_t(std::max(0, begun(a.seen, t)))].there) continue;
    const Figured f{plan, a};
    ActorMoment x;
    x.actor = static_cast<int>(i);
    x.pos = place(plan, a, t);
    const Move& mv = move_at(a, t);
    x.moving = t < mv.to_s && (mv.at.back() > 0 || mv.arc > 0);
    if (x.moving) {
      constexpr double kD = 1.0 / 120;
      // Of this move alone: the next may begin somewhere else.
      const double into = plan.since(mv.from_s, t);
      const double t0 = std::max(0.0, into - kD), t1 = std::min(mv.seconds, into + kD);
      if (t1 > t0) x.vel = add({0, 0, 0}, add(moved(mv, t1), moved(mv, t0), -1), 1 / (t1 - t0));
    }
    x.yaw = f.body(t);
    f.head(t, x.yaw, x.look_yaw, x.look_pitch);
    if (!posed) x.dead = a.dead(t);
    if (x.dead) x.dead_s = plan.since(x.dead->from_s, t);
    if (a.figure) {
      const double at = x.dead && x.dead->how != Death::How::clip ? x.dead->from_s - 1e-6 : t;
      x.legs = f.playing(at, false);
      x.upper = a.figure->upper_free ? f.playing(at, true) : x.legs;
    }
    if (posed) {
      x.pos = page_place(plan, a, *posed);
      x.vel = {0, 0, 0};
      x.moving = false;
      x.yaw = x.look_yaw = core::kPi - posed->turned - posed->turning * (t - posed->from_s);
      x.look_pitch = 0;
    }
    x.mouth = core::clamp(f.mouth(t, x.speaking), 0, 1);
    const AsideAt aside = [&](const Aim& on) {
      Aside s;
      const double yaw = f.toward(on, t, &s.up);
      s.left = -core::angle_diff(x.look_yaw, yaw), s.up -= x.look_pitch;
      return s;
    };
    x.face = face_at(plan, a, t, x.mouth, aside);
    x.limbs = limbs_at(plan, a, t);
    x.holds = &a.held[size_t(std::max(0, begun(a.held, t)))].thing;
    m.actors.push_back(x);
  }

  if (const Stretch* st = plan.stretch(std::min(t, plan.seconds - 1e-6)))
    m.source = {&plan.footage[size_t(st->footage)], st->footage, st->at(t), st->speed(t)};

  if (m.source.footage) {
    const std::vector<FootagePlayer>& all = m.source.footage->players;
    for (size_t i = 0; i < all.size(); i++) {
      Faced x{static_cast<int>(i), 0, 0};
      bool is = all[i].guessed;
      if (is) x.yaw = taken_at(all[i], m.source.at_s).yaw;
      for (const ActorTrack& a : plan.actors)
        if (a.player && a.in[size_t(m.source.index)] == x.player)
          is |= Figured{plan, a}.faced(std::min(t, plan.seconds - 1e-6), x.yaw, x.pitch);
      if (is) m.faced.push_back(x);
      for (const ActorTrack& a : plan.actors) {
        if (!a.player || a.in[size_t(m.source.index)] != x.player) continue;
        if (a.face.empty() && a.limbs.empty()) continue;
        if (!is) {
          const Taken k = taken_at(all[i], m.source.at_s);
          x.yaw = k.yaw, x.pitch = k.pitch;
        }
        const Figured f{plan, a};
        const AsideAt aside = [&](const Aim& on) {
          Aside s;
          const double yaw = f.toward(on, t, &s.up);
          s.left = -core::angle_diff(x.yaw, yaw), s.up -= x.pitch;
          return s;
        };
        m.made.push_back({x.player, face_at(plan, a, t, 0, aside), limbs_at(plan, a, t)});
      }
    }
  }

  m.world_s = plan.clock.at(t), m.pace = plan.clock.speed(t);
  for (const Stretch& s : plan.stretches)
    if (s.from_s > t && s.footage != m.source.index) {
      m.next = {&plan.footage[size_t(s.footage)], s.footage, s.start, s.speed(s.from_s)};
      m.next_in_s = s.from_s - t;
      break;
    }

  m.shot = std::max(0, begun(plan.shots, t));
  const Shot& shot = plan.shots[size_t(m.shot)];
  m.camera = shot.camera;
  m.eyes = shot.eyes;
  m.pose = shot_pose(plan, shot, t, m.lens, m.steady);
  m.blur = lens_blur(m.lens, plan.stage.unit_m, plan.script.sensor);
  if (m.shot > 0 && t < shot.from_s + shot.blend_s) {
    const double w = share(shot.from_s, shot.from_s + shot.blend_s, t);
    Lens before;
    camera::Pose steady;
    const camera::Pose p = shot_pose(plan, plan.shots[size_t(m.shot - 1)], t, before, steady);
    m.steady = camera::blend_pose(steady, m.steady, w);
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

  join_at(plan, t, m);
  for (const Block& b : plan.blocks) {
    if (b.from_s > t) break;
    if (t < b.to_s) m.flats.push_back(flat_at(b, t));
  }

  for (const Happening& h : plan.happenings) {
    if (h.from_s > t) break;
    if (t >= h.to_s) continue;
    Under u{&h, plan.since(h.from_s, t), h.from};
    if (h.flies) u.pos = h.flight.at(u.age_s), u.vel = h.flight.vel(u.age_s);
    m.under.push_back(u);
  }
  for (const Subtitle& s : plan.subtitles) {
    if (s.from_s > t) break;
    if (t < s.to_s) m.words.push_back(&s);
  }
  return m;
}

}  // namespace ge::movie
