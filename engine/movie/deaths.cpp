// A death put on the timeline (deaths.hpp).
//
// ge:summary die: the death a figure can do, its push, its flight stopped by walls and floor
// ge:keywords movie death dies limp gibbed force flight landing wall fallback
// ge:skill movie
// ge:test tests/movie_deaths_test.cpp
#include "movie/deaths.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "movie/moment.hpp"

namespace ge::movie {
namespace {

using How = Death::How;
constexpr double kLimpPush = 200, kGibPush = 300;  // a blow whose force is not said, units a second
constexpr double kLift = 20;                       // and how far up, degrees
constexpr double kLies = 1.5;                      // a limp body has come to lie by about then, s

// What it was doing a moment before, units a second.
Vec3 speed_before(const Plan& plan, int actor, const ActorTrack& a, double t) {
  const auto m = std::ranges::find_if(
      a.moves, [&](const Move& x) { return t > x.from_s + 1e-9 && t < x.to_s - 1e-9; });
  if (m == a.moves.end()) return {0, 0, 0};
  const double was = std::max(m->from_s, t - 1.0 / 60), gap = plan.since(was, t);
  if (gap <= 0) return {0, 0, 0};
  const Vec3 from = actor_place(plan, actor, was), to = actor_place(plan, actor, t);
  return {(to.x - from.x) / gap, (to.y - from.y) / gap, (to.z - from.z) / gap};
}

// Thrown from where it died until it is on a floor; walls end the way, not the time.
Move flight(const Plan& plan, const Death& d) {
  constexpr double kOver = 24;  // a wall is felt for so far over the floor, units
  const Stage& stage = plan.stage;
  const double fall = std::max(1.0, stage.gravity);
  Move m;
  m.from_s = d.from_s;
  Vec3 end = d.pos;
  double lasts = 0;
  // The floor it comes down on says how long it flies, and that where it comes down.
  for (int i = 0; i < 3; i++) {
    end = {d.pos.x + d.vel.x * lasts, d.pos.y, d.pos.z + d.vel.z * lasts};
    if (stage.clear) {
      const double open =
          stage.clear({d.pos.x, d.pos.y + kOver, d.pos.z}, {end.x, end.y + kOver, end.z}, nullptr);
      end.x = core::lerp(d.pos.x, end.x, open), end.z = core::lerp(d.pos.z, end.z, open);
    }
    if (stage.stand) end.y = stage.stand(end).y;
    const double under = d.vel.y * d.vel.y + 2 * fall * (d.pos.y - end.y);
    lasts = std::max(0.0, (d.vel.y + std::sqrt(std::max(0.0, under))) / fall);
  }
  constexpr double kFlies = 0.05;  // shorter, it only stops where it is
  if (lasts < kFlies) {
    m.to_s = m.from_s;
    m.way = {d.pos}, m.at = {0};
    return m;
  }
  m.on = Move::On::air;
  m.way = {d.pos, end};
  m.length = core::hypot(end.x - d.pos.x, end.z - d.pos.z);
  m.at = {0, m.length};
  m.seconds = lasts;
  m.arc = fall * lasts * lasts / 2;
  m.to_s = plan.after(d.from_s, lasts);
  return m;
}

// The animation it dies in, and whether there is one.
int death_clip(const ActorTrack& a, const Direction& d, std::string& wrong) {
  const Figure& f = *a.figure;
  if (!d.text.empty()) {
    if (const int c = f.clip(d.text); c >= 0) return c;
    wrong = a.name + " has no animation \"" + d.text + "\"";
    for (size_t i = 0; i < f.deaths.size(); i++)
      wrong += (i ? ", " : "; it dies in ") + f.deaths[i];
  }
  if (f.deaths.empty()) return -1;
  // Another one each time it dies, the same in every showing.
  return f.clip(f.deaths[a.deaths.size() % f.deaths.size()]);
}

}  // namespace

double die(Plan& plan, ActorTrack& a, const Direction& d, double t, double yaw,
           std::string& wrong) {
  using Dying = Direction::Dying;
  if (!a.figure) {
    wrong = a.name + " is a model of its own and cannot die: give it a `figure`";
    return t;
  }
  const Figure& f = *a.figure;
  Death x;
  x.from_s = t;
  x.line = d.line;
  if (d.away && d.facing.kind == Facing::Kind::toward)
    x.by = plan.script.actor(d.facing.toward.name);
  x.how = d.dying == Dying::gibbed                                ? How::gibbed
          : d.dying == Dying::limp                                ? How::limp
          : d.dying == Dying::own && (f.limp || f.deaths.empty()) ? How::limp
                                                                  : How::clip;
  if (x.how == How::gibbed && !f.gibs) {
    wrong = "this game does not blow " + f.name + " to pieces: " + a.name + " dies whole";
    x.how = f.limp ? How::limp : How::clip;
  }
  if (x.how == How::limp && !f.limp) {
    wrong = "this game has no limp body for " + f.name + ": " + a.name + " dies in an animation";
    x.how = How::clip;
  }
  const int clip = x.how == How::clip ? death_clip(a, d, wrong) : -1;
  if (x.how == How::clip && clip < 0) {
    wrong = a.name + " has no way to die in this game: say one with `dies playing <animation>`";
    return t;
  }

  const int actor = static_cast<int>(&a - plan.actors.data());
  const bool thrown = d.facing.kind != Facing::Kind::none || d.up >= 0;
  const double usual = x.how == How::gibbed ? kGibPush : thrown ? kLimpPush : 0;
  const double force = d.speed > 0 ? d.speed : usual;
  const double lift = (d.up >= 0 ? d.up : kLift) * core::kPi / 180;
  const double flat = force * core::libm::cos(lift);
  x.pos = actor_place(plan, actor, t);
  x.push = {flat * core::libm::sin(yaw), force * core::libm::sin(lift),
            flat * core::libm::cos(yaw)};
  const Vec3 had = speed_before(plan, actor, a, t);
  x.vel = {x.push.x + had.x, x.push.y + had.y, x.push.z + had.z};

  Move m;
  if (x.how == How::gibbed) {  // the pieces go everywhere: whoever films it stays by the place
    m.from_s = m.to_s = t;
    m.way = {x.pos}, m.at = {0};
  } else {
    m = flight(plan, x);
  }
  double done = std::max(m.to_s, plan.after(t, kLies));
  if (clip >= 0) {
    done = std::max(m.to_s, plan.after(t, f.clips[size_t(clip)].seconds));
    a.clips.push_back({t, plan.after(t, f.clips[size_t(clip)].seconds), clip, false, true});
  }
  a.moves.push_back(std::move(m));
  a.deaths.push_back(x);
  return done;
}

}  // namespace ge::movie
