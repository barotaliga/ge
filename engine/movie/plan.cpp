// The timeline worked out (plan.hpp): the lines walked in order with a clock, each handed to the
// track it belongs on.
//
// ge:summary make_plan: lines timed, ways rounded and set on the ground, words cut, cues laid
// ge:keywords movie timeline make_plan compile way rounded-corner reading-time cut-words
// ge:skill movie
// ge:test tests/movie_plan_test.cpp
#include "movie/plan.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "camera/pose.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "movie/deaths.hpp"
#include "movie/faces.hpp"
#include "movie/flights.hpp"
#include "movie/hits.hpp"
#include "movie/lens.hpp"
#include "movie/moment.hpp"

namespace ge::movie {
namespace {

constexpr double kStep = 8;          // between two points of a way, units
constexpr double kCorner = 28;       // how early a corner is cut, units
constexpr double kLensMove = 2;      // a camera's move without a time, s
constexpr double kFade = 1;          // a fade without a time, s
constexpr double kTitleFade = 0.35;  // a title's coming and going without times, s
constexpr double kTitleSlide = 0.6;
constexpr double kTyped = 22;             // letters a second
constexpr double kMusicFade = 1.5;        // music that stops without a time, s
constexpr double kAfterWords = 0.25;      // a breath after a spoken line, s
constexpr double kWalk = 90, kRun = 220;  // a figure with no speed of its own, units a second

double plan_length(const Vec3& a, const Vec3& b) { return core::hypot(b.x - a.x, b.z - a.z); }
Vec3 mix(const Vec3& a, const Vec3& b, double t) {
  return {core::lerp(a.x, b.x, t), core::lerp(a.y, b.y, t), core::lerp(a.z, b.z, t)};
}

double tan_half_of(const LensWords& l, double film_tan, const Script& s) {
  double t = film_tan;
  if (l.mm > 0) t = s.sensor / 2 / l.mm;
  if (l.fov > 0) t = core::libm::tan(fov_y_across(s, l.fov) / 2);
  if (l.zoom > 0) t /= l.zoom;
  return t;
}

struct Maker {
  Plan& plan;
  std::vector<Problem>& problems;
  bool ok = true;
  double scene_s = 0;
  double film_tan = 0.5;
  Stretch* stretch = nullptr;  // the scene's
  double music_from = -1;      // the music playing: its cue's start; -1 none
  size_t music = 0;

  void bad(int line, std::string what) {
    problems.push_back({line, std::move(what), false});
    ok = false;
  }
  void warn(int line, std::string what) { problems.push_back({line, std::move(what), true}); }

  const Script& script() const { return plan.script; }
  const Stage& stage() const { return plan.stage; }
  Vec3 engine(const Vec3& v) const { return to_engine(plan.stage.axes, v); }
  Vec3 footing(const Vec3& v) const { return plan.stage.stand ? plan.stage.stand(v) : v; }

  // Where a line begins: `t`, or its own time in the scene or in the recording.
  double begins(const Direction& d, double t) {
    if (d.at >= 0) return scene_s + d.at;
    if (!d.lands.empty()) return lands(d, t);
    if (d.on < 0 || !stretch) return t;
    if (d.on < stretch->start) {
      warn(d.line, "the recording is past that moment when the scene begins");
      return scene_s;
    }
    return stretch->film(d.on);
  }
  static bool placed(const Direction& d) { return d.at >= 0 || d.on >= 0 || !d.lands.empty(); }

  // When something shot is there, or so long before or after by the clock it flies by: what the
  // film then slows does not move it.
  double lands(const Direction& d, double t) {
    const Flight& f = plan.actors[size_t(script().actor(d.lands))].flight;
    if (f.way.empty()) {
      warn(d.line, "\"" + d.lands + "\" is not shot by then: write this under the line that does");
      return t;
    }
    if (f.stretch < 0) return std::max(0.0, plan.after(f.from_s, f.seconds + d.after));
    const Stretch& s = plan.stretches[size_t(f.stretch)];
    const double at = f.start + f.seconds + d.after;
    if (&s != stretch || at < s.start) {
      warn(d.line, "\"" + d.lands + "\" is not there in this scene's piece of the recording");
      return t;
    }
    return s.film(at);
  }

  // The staged world's, as the lines have said it so far; `make_plan` goes through them again with
  // it, since what is slowed takes longer.
  std::vector<Stretch::Pace> said{Stretch::Pace{}};

  double pace(const Direction& d, double t) {
    std::vector<Stretch::Pace>& paces = stretch ? stretch->paces : said;
    if (paces.back().from_s > t) {
      warn(d.line, "a change of speed must be written after the ones before it in time");
      return t;
    }
    const double done = t + std::max(0.0, d.seconds);
    const Stretch so_far{0, 0, 0, 0, paces};
    paces.push_back({t, done, so_far.speed(t), d.amount});
    return t;
  }

  // Where a place is at `t`.
  Vec3 where(const Place& p, double t) const {
    if (p.name.empty()) return engine(p.at);
    if (const MarkLine* m = script().mark(p.name)) return engine(m->at);
    if (const int a = script().actor(p.name);
        a >= 0 && (plan.actors[size_t(a)].player || plan.actors[size_t(a)].flies ||
                   !plan.actors[size_t(a)].moves.empty()))
      return actor_place(plan, a, t);
    if (const int c = script().camera(p.name); c >= 0) return plan.cameras[size_t(c)].eye;
    return {};
  }
  Aim aim(const std::vector<Place>& places) const {
    Aim out;
    for (const Place& p : places) {
      Aim::At at;
      at.actor = script().actor(p.name);
      at.camera = at.actor < 0 ? script().camera(p.name) : -1;
      if (at.actor < 0 && at.camera < 0) {
        at.pos = where(p, 0);
        // A mark lies on the floor: look at what would stand on it, not at its feet.
        if (!p.name.empty()) at.pos.y += mark_height();
      }
      out.at.push_back(at);
    }
    return out;
  }
  // A person's height, were a giant in the film too.
  double mark_height() const {
    double most = 0;
    for (const ActorTrack& a : plan.actors)
      if (a.figure) most = std::max(most, a.figure->eyes);
    return std::min(most, 1.7 / plan.stage.unit_m);
  }
  Gaze gaze(const Facing& f, double t) const {
    Gaze g;
    g.from_s = t;
    if (f.kind == Facing::Kind::toward) {
      g.to = Gaze::To::aim;
      g.aim = aim({f.toward});
    } else {
      g.yaw = yaw_of(stage().axes, f.degrees);
    }
    return g;
  }

  // Corners cut, evenly spaced, each point on the ground, the height eased over the stairs.
  void lay(const std::vector<Vec3>& corners, bool feet, std::vector<Vec3>& way,
           std::vector<double>& at) const {
    std::vector<Vec3> fine{corners.front()};
    const auto straight = [&](const Vec3& to) {
      const Vec3 from = fine.back();
      const int n = std::max(1, static_cast<int>(std::ceil(plan_length(from, to) / kStep)));
      for (int i = 1; i <= n; i++) fine.push_back(mix(from, to, double(i) / n));
    };
    for (size_t i = 1; i + 1 < corners.size(); i++) {
      const Vec3 &a = corners[i - 1], &b = corners[i], &c = corners[i + 1];
      const double ab = plan_length(a, b), bc = plan_length(b, c);
      const double cut = std::min({kCorner, ab / 2, bc / 2});
      if (cut < 1) {
        straight(b);
        continue;
      }
      const Vec3 in = mix(b, a, cut / ab), out = mix(b, c, cut / bc);
      straight(in);
      constexpr int kArc = 6;
      for (int k = 1; k <= kArc; k++) {
        const double t = double(k) / kArc;
        fine.push_back(mix(mix(in, b, t), mix(b, out, t), t));
      }
    }
    straight(corners.back());
    if (feet && stage().stand) {
      for (size_t i = 1; i + 1 < fine.size(); i++) fine[i] = stage().stand(fine[i]);
      std::vector<Vec3> eased = fine;
      for (size_t i = 1; i + 1 < fine.size(); i++)
        eased[i].y = (fine[i - 1].y + fine[i].y + fine[i + 1].y) / 3;
      fine = std::move(eased);
    }
    way = std::move(fine);
    at.assign(way.size(), 0);
    for (size_t i = 1; i < way.size(); i++) {
      const Vec3 &a = way[i - 1], &b = way[i];
      at[i] =
          at[i - 1] + (feet ? plan_length(a, b) : core::hypot3(b.x - a.x, b.y - a.y, b.z - a.z));
    }
  }

  int clip(const ActorTrack& a, const std::string& name) const {
    return a.figure ? a.figure->clip(name) : -1;
  }

  // The directions in a run, from `t`; returns when the last is done.
  double in_order(const std::vector<Direction>& ds, double t) {
    for (const Direction& d : ds) {
      const double done = one(d, begins(d, t));
      if (!d.meanwhile && !placed(d)) t = done;
      plan.seconds = std::max(plan.seconds, done);
    }
    return t;
  }

  double one(const Direction& d, double t) {
    plan.seconds = std::max(plan.seconds, t);
    switch (d.verb) {
      case Verb::together: {
        double last = t;
        for (const Direction& in : d.inside) {
          const double done = one(in, begins(in, t));
          plan.seconds = std::max(plan.seconds, done);
          if (!in.meanwhile) last = std::max(last, done);
        }
        return last;
      }
      case Verb::in_order:
        return in_order(d.inside, t);
      case Verb::wait:
        return t + d.seconds;
      case Verb::cut:
        plan.shots.push_back({t, d.eyes ? -1 : script().camera(d.who),
                              d.eyes ? script().actor(d.who) : -1, std::max(0.0, d.seconds),
                              d.line});
        return t;
      case Verb::fade_out:
      case Verb::fade_in: {
        const double done = t + (d.seconds >= 0 ? d.seconds : kFade);
        plan.fades.push_back({t, done, d.verb == Verb::fade_out});
        return done;
      }
      case Verb::block:
        return flat(d, t);
      case Verb::music:
      case Verb::music_stop:
      case Verb::sound:
        return heard(d, t);
      case Verb::speed:
        return pace(d, t);
      case Verb::effect:
      case Verb::trigger:
        return happens(d, t);
      case Verb::shot:
        return found(d, t);
      default:
        break;
    }
    if (const int c = script().camera(d.who); c >= 0) return lens(plan.cameras[size_t(c)], d, t);
    return act(plan.actors[size_t(script().actor(d.who))], d, t);
  }

  // A title, a picture or credits.
  double flat(const Direction& d, double t) {
    const BlockLine& b = d.block;
    size_t letters = 0;
    for (const TextRow& r : b.rows) letters += r.text.size() + r.right.size() + 1;
    double lasts = b.rolls             ? 4 + 0.9 * static_cast<double>(b.rows.size())
                   : b.picture.empty() ? reading_time(std::string(letters, ' ')) + 1
                                       : 3;
    if (d.seconds >= 0) lasts = d.seconds;
    const auto takes = [&](Way way, double asked) {
      if (b.rolls || way == Way::at_once) return 0.0;
      if (asked >= 0) return asked;
      return way == Way::fading   ? kTitleFade
             : way == Way::typing ? static_cast<double>(letters) / kTyped
                                  : kTitleSlide;
    };
    Block out{t, t + lasts, takes(b.comes, b.in_s), takes(b.goes, b.out_s), &b};
    // It is there for as long as it was said to be: what it takes to come and go is within that.
    const double both = out.in_s + out.out_s;
    if (both > lasts) out.in_s *= lasts / both, out.out_s *= lasts / both;
    plan.blocks.push_back(out);
    return out.to_s;
  }

  double length_of(const std::string& file, int line, Loudness* loudness = nullptr) {
    if (!stage().sound_length) return -1;
    const double s = stage().sound_length(file, loudness);
    if (s < 0) warn(line, "the sound \"" + file + "\" is not there or does not read");
    return s;
  }

  void stop_music(double t, double fade) {
    if (music_from < 0) return;
    SoundCue& m = plan.sounds[music];
    m.to_s = std::min(m.to_s, t + fade);
    m.fade_out_s = fade;
    music_from = -1;
  }

  double heard(const Direction& d, double t) {
    if (d.verb == Verb::music_stop) {
      stop_music(t, d.seconds >= 0 ? d.seconds : kMusicFade);
      return t;
    }
    SoundCue c;
    c.from_s = t;
    c.file = d.text;
    c.volume = d.volume;
    c.line = d.line;
    const double length = length_of(d.text, d.line);
    if (d.verb == Verb::music) {
      stop_music(t, std::max(0.05, d.seconds));
      c.kind = SoundCue::Kind::music;
      c.fade_in_s = std::max(0.0, d.seconds);
      c.to_s = 1e9;  // over and over, until it is stopped or the film is
      music_from = t;
      music = plan.sounds.size();
    } else {
      c.to_s = t + std::max(0.0, length);
      if (!d.places.empty()) {
        c.actor = script().actor(d.places[0].name);
        c.placed = c.actor < 0;
        c.at = where(d.places[0], t);
      }
    }
    plan.sounds.push_back(std::move(c));
    return t;
  }

  // A place an effect or a shot is at: a body's middle, or the point named.
  Vec3 middle(const Place& p, double t) const {
    Vec3 v = where(p, t);
    if (const int a = script().actor(p.name); a >= 0 && plan.actors[size_t(a)].figure)
      v.y += plan.actors[size_t(a)].figure->eyes / 2;
    return v;
  }

  // The way of what an effect sends off: straight, thrown, through marks, or after someone.
  Flight flight(const Direction& d, const Vec3& from, double t, double usual, double lasts) {
    const Vec3 to = middle(d.places[1], t);
    std::vector<Vec3> points{from};
    for (const Place& p : d.via) points.push_back(middle(p, t));
    double speed = d.speed > 0 ? d.speed : d.seconds >= 0 ? 0 : usual;
    if (speed <= 0) {  // as long as it was said to take
      std::vector<Vec3> all = points;
      all.push_back(to);
      speed = std::max(1.0, bent(all, 1).seconds / std::max(0.01, lasts));
    }
    Flight f;
    if (d.high >= 0) {
      if (d.homing || points.size() > 1)
        warn(d.line, "what is thrown `high` falls as it must: no via, no homing");
      Move m;
      m.way = {from, to}, m.at = {0, plan_length(from, to)};
      m.on = Move::On::air;
      thrown(m, d);
      f = tossed(m);
    } else if (d.homing) {
      if (script().actor(d.places[1].name) < 0)
        warn(d.line, "homing is for someone who moves, and a mark stands still");
      f = homing(points, speed,
                 [&](double flew) { return middle(d.places[1], plan.after(t, flew)); });
    } else {
      points.push_back(to);
      f = bent(points, speed);
    }
    f.from_s = t;
    return f;
  }

  // One shot in the recording this scene plays.
  double found(const Direction& d, double t) {
    ActorTrack& a = plan.actors[size_t(script().actor(d.as))];
    const Footage& f = plan.footage[size_t(stretch->footage)];
    const int by =
        d.places.empty()
            ? -1
            : plan.actors[size_t(script().actor(d.places[0].name))].in[size_t(stretch->footage)];
    std::string wrong;
    if (!shot_in(f, d.text, by, d.amount >= 0 ? d.amount : stretch->at(t), a.flight, wrong)) {
      warn(d.line, "\"" + d.as + "\" was not found: " + wrong);
      return t;
    }
    a.flight.stretch = int(stretch - plan.stretches.data());
    a.flight.from_s = stretch->film(std::max(a.flight.start, stretch->start));
    return t;
  }

  double happens(const Direction& d, double t) {
    Happening h;
    h.from_s = h.to_s = t;
    h.name = d.text;
    h.line = d.line;
    if (d.verb == Verb::trigger) {
      h.kind = Happening::Kind::trigger;
      h.to_s = 1e9;
    } else {
      const Effect* e = stage().effect(d.text);
      if (!e) {
        std::vector<std::string> names;
        for (const Effect& k : stage().effects) names.push_back(k.name);
        warn(d.line, "this game has no effect \"" + d.text + "\"" + list(names));
        return t;
      }
      h.from = h.to = middle(d.places[0], t);
      h.flies = d.places.size() > 1;
      double lasts = d.seconds >= 0 ? d.seconds : e->seconds;
      if (h.flies) {
        h.flight = flight(d, h.from, t, e->speed, lasts);
        h.to = h.flight.way.back();
        lasts = h.flight.seconds;
        if (!d.as.empty()) plan.actors[size_t(script().actor(d.as))].flight = h.flight;
      }
      h.to_s = plan.after(t, lasts);
    }
    plan.happenings.push_back(h);
    // What flies is waited for, so what it does where it lands is the next line.
    return h.flies ? h.to_s : t;
  }

  double lens(CameraTrack& c, const Direction& d, double t) {
    LensMove m;
    m.from_s = t;
    m.to_s = t + (d.seconds >= 0 ? d.seconds : d.verb == Verb::shake ? 0.6 : kLensMove);
    m.verb = d.verb;
    m.amount = d.amount;
    m.ease = d.ease;
    m.aim = aim(d.places);
    m.behind = d.behind, m.up = d.up, m.side = d.side, m.lively = d.lively;
    switch (d.verb) {
      case Verb::pan:
      case Verb::tilt:
      case Verb::roll:
      case Verb::orbit:
        m.amount = d.amount * core::kPi / 180;
        break;
      case Verb::zoom:
      case Verb::lens:
      case Verb::fov: {
        LensWords w;
        (d.verb == Verb::zoom ? w.zoom : d.verb == Verb::lens ? w.mm : w.fov) = d.amount;
        m.amount = tan_half_of(w, film_tan, script());
        m.verb = Verb::fov;
        break;
      }
      case Verb::go: {
        std::vector<Vec3> corners{camera_pose(plan, script().camera(d.who), t).eye};
        for (const Place& p : d.via) corners.push_back(where(p, t));
        corners.push_back(where(d.places[0], t));
        lay(corners, false, m.way, m.at);
        if (d.speed > 0 && d.seconds < 0) m.to_s = t + m.at.back() / d.speed;
        break;
      }
      case Verb::dolly_zoom:
        if (!m.aim.any()) m.aim = c.aim;
        if (!m.aim.any())
          warn(d.line, "a dolly zoom keeps someone's size: say whom with `dolly zooms on <actor>`");
        break;
      default:
        break;
    }
    if (!c.moves.empty() && c.moves.back().from_s > t)
      warn(d.line, "this camera move begins before the one written above it");
    c.moves.insert(std::ranges::upper_bound(c.moves, t, {}, &LensMove::from_s), std::move(m));
    return t;
  }

  double act(ActorTrack& a, const Direction& d, double t) {
    if (a.dead(t) && d.verb != Verb::appear && d.verb != Verb::leave && d.verb != Verb::shown) {
      warn(d.line, a.name + " is dead by then and does nothing: `" + a.name + " appears` first");
      return t;
    }
    switch (d.verb) {
      case Verb::walk:
      case Verb::run:
      case Verb::move:
      case Verb::jump:
        return go(a, d, t);
      case Verb::appear: {
        if (!d.places.empty()) put(a, d.places[0], d.facing, t);
        a.seen.push_back({t, true});
        if (a.dead(t)) a.deaths.back().to_s = t, a.clips.push_back({t, t, 0, false, false});
        return t;
      }
      case Verb::shown: {
        if (!a.posed.empty()) a.posed.back().to_s = std::min(a.posed.back().to_s, t);
        constexpr double kDegree = core::kPi / 180;
        a.posed.push_back({t, 1e9, d.places[0].at.x, d.places[0].at.y, d.amount,
                           d.facing.degrees * kDegree, d.turning ? d.speed * kDegree : 0});
        return t;
      }
      case Verb::leave:
        a.seen.push_back({t, false});
        return t;
      case Verb::stand: {
        a.clips.push_back({t, t, 0, false, false});
        return t;
      }
      case Verb::look: {
        Gaze g;
        g.from_s = t;
        g.to = d.given    ? Gaze::To::recorded
               : d.angled ? Gaze::To::angles
               : d.ahead  ? Gaze::To::way
                          : Gaze::To::aim;
        g.aim = aim(d.places);
        g.yaw = d.side * core::kPi / 180, g.pitch = d.up * core::kPi / 180;
        constexpr double kNeckTurns = 68;
        if (d.angled && !a.player && std::fabs(d.side) > kNeckTurns)
          warn(d.line,
               "a head turns 68 degrees at most: turn " + a.name + " with `turns to` first");
        a.head.push_back(g);
        if (d.given || (d.places.size() && !a.player && !walking(a, t))) a.body.push_back(g);
        return t;
      }
      case Verb::turn: {
        Gaze g = gaze(d.facing, t);
        if (d.ahead) g.to = Gaze::To::way;
        a.body.push_back(g);
        return t;
      }
      case Verb::hold:
        if (d.text != "nothing" && !stage().things.empty() &&
            std::ranges::find(stage().things, d.text) == stage().things.end())
          warn(d.line,
               "this game has nothing called \"" + d.text + "\" to hold" + list(stage().things));
        a.held.push_back({t, d.text == "nothing" ? std::string() : d.text});
        return t;
      case Verb::play: {
        const int c = clip(a, d.text);
        if (c < 0) {
          std::vector<std::string> names;
          if (a.figure)
            for (const Clip& k : a.figure->clips) names.push_back(k.name);
          warn(d.line, a.name + " has no animation \"" + d.text + "\"" + list(names));
          return t;
        }
        const Clip& k = a.figure->clips[size_t(c)];
        const double lasts = d.seconds >= 0 ? d.seconds : k.seconds;
        const double done = plan.after(t, lasts);
        if (walking(a, t) && !a.figure->upper_free)
          warn(d.line, a.name + " is walking: the feet will slide while this animation plays");
        a.clips.push_back({t, done, c, k.loops || lasts > k.seconds * 1.01, d.stays});
        return done;
      }
      case Verb::face:
      case Verb::bend: {
        const bool face = d.verb == Verb::face;
        if (!a.player && (!a.figure || !(face ? a.figure->face : a.figure->limbs)))
          warn(d.line, a.name + (face ? " has no face that moves: a helmet, or a model whose face "
                                        "the game does not know"
                                      : " has no joints the game knows, so nothing bends"));
        direct_face(plan, a, d, aim(d.places), t);
        return t;
      }
      case Verb::say:
        return say(a, d, t);
      case Verb::die: {
        double yaw = 0;
        const bool thrown_somewhere = d.facing.kind != Facing::Kind::none;
        if (d.facing.kind == Facing::Kind::toward) {
          const Vec3 is = actor_place(plan, index_of(a), t), to = where(d.facing.toward, t);
          yaw = core::libm::atan2(to.x - is.x, to.z - is.z);
          const int shot = script().actor(d.facing.toward.name);
          if (shot >= 0 && plan.actors[size_t(shot)].flies) {  // the way it came
            const Flight& f = plan.actors[size_t(shot)].flight;
            const Vec3 dir = f.heading(flown(plan, f, t));
            yaw = core::libm::atan2(-dir.x, -dir.z);
          }
        } else {
          yaw = thrown_somewhere ? yaw_of(stage().axes, d.facing.degrees)
                                 : actor_yaw(plan, index_of(a), t);
        }
        if (d.away || !thrown_somewhere) yaw += core::kPi;
        std::string wrong;
        const double done = die(plan, a, d, t, yaw, wrong);
        if (!wrong.empty()) warn(d.line, wrong);
        return done;
      }
      case Verb::fire: {
        Happening h;
        h.kind = Happening::Kind::fire;
        h.from_s = t;
        h.to_s = plan.after(t, 1);
        h.actor = int(&a - plan.actors.data());
        h.line = d.line;
        for (const Held& k : a.held)
          if (k.from_s <= t) h.name = k.thing;
        h.aimed = !d.places.empty();
        if (h.aimed) h.to = middle(d.places[0], t);
        plan.happenings.push_back(h);
        return t;
      }
      default:
        return t;
    }
  }

  static std::string list(const std::vector<std::string>& names) {
    if (names.empty()) return "";
    std::string out = "; there is ";
    for (size_t i = 0; i < names.size() && i < 40; i++) out += (i ? ", " : "") + names[i];
    return out;
  }

  int index_of(const ActorTrack& a) const { return int(&a - plan.actors.data()); }

  static bool walking(const ActorTrack& a, double t) {
    return std::ranges::any_of(
        a.moves, [&](const Move& m) { return m.feet() && t >= m.from_s && t < m.to_s; });
  }

  void put(ActorTrack& a, const Place& p, const Facing& facing, double t) {
    Move m;
    m.from_s = m.to_s = t;
    m.way = {a.prop ? where(p, t) : footing(where(p, t))};
    m.at = {0};
    a.moves.push_back(std::move(m));
    const MarkLine* mark = script().mark(p.name);
    const Facing& f = facing.kind != Facing::Kind::none || !mark ? facing : mark->facing;
    if (f.kind != Facing::Kind::none || a.body.empty()) a.body.push_back(gaze(f, t));
  }

  // Thrown from where it is: how high decides how long, or how long how high.
  void thrown(Move& m, const Direction& d) const {
    constexpr double kLow = 45;  // a hop on the spot, units
    const Vec3 &a = m.way.front(), &b = m.way.back();
    const double up = b.y - a.y, far = plan_length(a, b), fall = std::max(1.0, stage().gravity);
    m.seconds = d.seconds >= 0 ? d.seconds : d.speed > 0 ? core::hypot(far, up) / d.speed : -1;
    m.arc = fall * m.seconds * m.seconds / 2;
    if (d.high < 0 && m.seconds >= 0) return;
    // Its top over where it starts; thrown at 45 degrees unless it is said.
    const double high = d.high >= 0 ? d.high : std::max(kLow, far / 4);
    const double top = std::max(0.0, up) + high;
    m.arc = 2 * top - up + 2 * std::sqrt(top * (top - up));
    if (m.seconds < 0) m.seconds = std::sqrt(2 * m.arc / fall);
  }

  double go(ActorTrack& a, const Direction& d, double t) {
    Move m;
    m.from_s = t;
    m.on = d.verb == Verb::walk   ? Move::On::feet_walk
           : d.verb == Verb::run  ? Move::On::feet_run
           : d.verb == Verb::jump ? Move::On::air
                                  : Move::On::carried;
    m.ease = d.ease;
    const bool feet = m.feet(), air = m.on == Move::On::air;
    if (a.moves.back().to_s > t + 1e-9)
      warn(d.line, a.name + " is still on the way somewhere: this begins from there");
    std::vector<Vec3> corners{actor_place(plan, int(&a - plan.actors.data()), t)};
    std::vector<Place> stops = d.via;
    stops.push_back(d.places[0]);
    for (const Place& p : stops) {
      const Vec3 to = feet ? footing(where(p, t)) : where(p, t);
      std::vector<Vec3> found;
      if (feet && stage().way) {
        if (stage().way(corners.back(), to, found) && found.size() > 1)
          corners.insert(corners.end(), found.begin() + 1, found.end());
        else {
          warn(d.line, "no way on foot was found for " + a.name + ": it goes straight");
          corners.push_back(to);
        }
      } else {
        corners.push_back(to);
      }
    }
    if (air)
      m.way = std::move(corners), m.at = {0, plan_length(m.way[0], m.way[1])};
    else
      lay(corners, feet, m.way, m.at);
    m.length = m.at.back();
    const Gait gait = !a.figure ? Gait{} : d.verb == Verb::run ? a.figure->run : a.figure->walk;
    double speed = d.speed > 0           ? d.speed
                   : gait.speed > 0      ? gait.speed
                   : d.verb == Verb::run ? kRun
                                         : kWalk;
    // The start and the stop take what a move at one speed would not.
    const double least = m.length / speed;
    m.seconds = d.seconds >= 0
                    ? d.seconds
                    : least + std::min(kMoveStart, least) * (m.ease == Ease::even     ? 0
                                                             : m.ease == Ease::sudden ? 0.5
                                                                                      : 1);
    if (air) thrown(m, d);
    m.to_s = plan.after(t, m.seconds);
    const int index = static_cast<int>(a.moves.size());
    const double done = m.to_s;
    const bool far = m.length > 1;
    a.moves.push_back(std::move(m));
    const bool looks = !a.head.empty() && a.head.back().to == Gaze::To::aim;
    if (far && (feet || (air && a.figure && !looks))) {
      Gaze g;
      g.from_s = t;
      g.to = Gaze::To::way;
      g.move = index;
      a.body.push_back(g);
    }
    // There, it turns as the line or the mark says, or to whom it looks at.
    const MarkLine* mark = script().mark(d.places[0].name);
    const Facing& f = d.facing.kind != Facing::Kind::none || !mark ? d.facing : mark->facing;
    if (f.kind != Facing::Kind::none)
      a.body.push_back(gaze(f, done));
    else if (feet && looks) {
      Gaze g = a.head.back();
      g.from_s = done;
      a.body.push_back(g);
    }
    return done;
  }

  double say(ActorTrack& a, const Direction& d, double t) {
    Speech s;
    s.from_s = t;
    s.voice = d.voice;
    double length = d.voice.empty() ? -1 : length_of(d.voice, d.line, &s.loudness);
    if (length >= 0) {
      SoundCue c;
      c.kind = SoundCue::Kind::voice;
      c.from_s = t;
      c.to_s = t + length;
      c.file = d.voice;
      c.volume = d.volume;
      c.actor = int(&a - plan.actors.data());
      c.line = d.line;
      plan.sounds.push_back(std::move(c));
    }
    if (d.seconds >= 0) length = d.seconds;
    if (length < 0) length = reading_time(d.text);
    s.to_s = t + length;
    const double done = s.to_s + kAfterWords;
    words(a.name, d.text, t, done);
    if (const int c = a.figure ? clip(a, a.figure->talk) : -1; c >= 0)
      a.clips.push_back({t, s.to_s, c, true, false});
    a.speech.push_back(std::move(s));
    return done;
  }

  // Long words cut into lines that fit, each up for its share.
  void words(const std::string& who, const std::string& text, double from, double to) {
    std::vector<std::string> parts = subtitle_lines(text);
    double total = 0, t = from;
    for (const std::string& p : parts) total += double(p.size());
    for (std::string& p : parts) {
      while (!p.empty() && p.back() == ' ') p.pop_back();
      const double end = &p == &parts.back() ? to : t + (to - from) * double(p.size()) / total;
      plan.subtitles.push_back({t, end, who, p});
      t = end;
    }
  }

  void footage() {
    for (const DemoLine& line : script().demos) {
      Footage f;
      std::string error = "this game plays no recordings in films";
      if (!stage().footage || !stage().footage(line.file, f, error))
        bad(line.line, "the demo \"" + line.file + "\" does not read: " + error);
      f.name = line.name;
      f.file = line.file;
      for (FootagePlayer& p : f.players) find_ways(p);
      plan.footage.push_back(std::move(f));
    }
  }
  void play_part(ActorTrack& a, const ActorLine& line) {
    a.player = true;
    std::vector<std::string> names;
    bool found = false;
    for (const Footage& f : plan.footage) {
      a.in.push_back(f.player(line.player));
      found |= a.in.back() >= 0;
      for (const FootagePlayer& p : f.players)
        if (std::ranges::find(names, p.name) == names.end()) names.push_back(p.name);
    }
    if (!found)
      bad(line.line, "nobody called \"" + line.player + "\" is in the demos" + list(names));
    plan.actors.push_back(std::move(a));
  }

  // What a scene is filmed by until it cuts: a page as it lies; after one, what filmed the scene
  // before it.
  void first_shot(const SceneLines& s, double t) {
    if (s.page) {
      plan.shots.push_back({t, -1, -1, 0, s.line});
      return;
    }
    if (plan.pages.empty() || plan.pages.back().to_s < t) return;
    Shot shot;
    bool found = false;
    for (size_t i = plan.shots.size(); !found && i-- > 0;)
      if (const Shot& x = plan.shots[i]; !plan.page(x.from_s) && (x.camera >= 0 || x.eyes >= 0))
        shot = x, found = true;
    if (!found) {
      if (plan.cameras.empty() && plan.actors.empty())
        return bad(s.line, "nothing films this: name a camera, or a player to see through");
      shot.camera = plan.cameras.empty() ? -1 : 0;
      shot.eyes = plan.cameras.empty() ? 0 : -1;
    }
    shot.from_s = t;
    shot.blend_s = 0;
    plan.shots.push_back(shot);
  }

  // A scene that plays a recording lasts as its stretch does.
  void scene(const SceneLines& s, double& t) {
    scene_s = t;
    if (said.back().to != 1 && said.back().from_s <= t) said.push_back({t, t, 1, 1});
    first_shot(s, t);
    plan.scenes.push_back({t, s.name});
    if (s.with.turn != Turn::cut) {
      if (t > 0)
        plan.joins.push_back({t, s.with.turn, s.with.seconds});
      else
        warn(s.line, "the film begins here: there is nothing to come from `with` a transition");
    }
    if (s.page) {
      plan.pages.push_back({t, 1e9, &*s.page});
      in_order(s.directions, t);
      t = plan.pages.back().to_s = plan.seconds;
      for (ActorTrack& a : plan.actors)
        for (Posed& p : a.posed) p.to_s = std::min(p.to_s, t);
      if (t - scene_s < 1e-3)
        bad(s.line, "nothing on this page takes any time: give it a title, or `wait 3`");
      return;
    }
    if (s.demo.empty()) {
      in_order(s.directions, t);
      t = plan.seconds;  // whatever still runs is let finish
      return;
    }
    Stretch st;
    st.footage = script().demo(s.demo);
    st.from_s = t;
    st.to_s = 1e9;
    st.start = s.from;
    st.paces = {{t, t, s.speed, s.speed}};
    const double length = plan.footage[size_t(st.footage)].seconds;
    if (s.from >= length) {
      bad(s.line, "the demo is over by then: it is " + std::to_string(int(length)) + " s long");
      return;
    }
    plan.stretches.push_back(std::move(st));
    // Where a film had its players look is over with its scene.
    Gaze given;
    given.from_s = t;
    given.to = Gaze::To::recorded;
    for (ActorTrack& a : plan.actors)
      if (a.player) a.body.push_back(given), a.head.push_back(given);
    stretch = &plan.stretches.back();
    in_order(s.directions, t);
    const double to = s.to >= 0 ? std::min(s.to, length) : length;
    const double end = s.to >= 0 ? stretch->film(to) : std::min(plan.seconds, stretch->film(to));
    std::erase_if(plan.shots, [&](const Shot& x) { return x.from_s >= end - 1e-9; });
    t = plan.seconds = stretch->to_s = end;
    stretch = nullptr;
  }

  void cast() {
    for (const ActorLine& line : script().actors) {
      ActorTrack a;
      a.name = line.name;
      a.line = line.line;
      a.prop = line.prop;
      a.who = &line;
      a.flies = line.flies;
      if (!line.player.empty()) {
        play_part(a, line);
        continue;
      }
      if (a.flies) {
        plan.actors.push_back(std::move(a));
        continue;
      }
      if (!line.figure.empty()) {
        a.figure = stage().figure(line.figure);
        if (!a.figure) {
          std::vector<std::string> names;
          for (const Figure& f : stage().figures) names.push_back(f.name);
          bad(line.line, "this game has no figure \"" + line.figure + "\"" + list(names));
        }
      }
      a.held.push_back({0, line.holds});
      a.seen.push_back({0, !line.hidden});
      plan.actors.push_back(std::move(a));
    }
    for (const CameraLine& line : script().cameras) {
      CameraTrack c;
      c.name = line.name;
      c.line = &line;
      plan.cameras.push_back(std::move(c));
    }
    // Places first, since a facing and a camera may name any of them.
    for (size_t i = 0; i < plan.actors.size(); i++)
      if (!plan.actors[i].player && !plan.actors[i].flies)
        put(plan.actors[i], script().actors[i].at, script().actors[i].facing, 0);
    for (CameraTrack& c : plan.cameras) {
      if (c.line->at.given) c.eye = where(c.line->at, 0);
      c.follows = script().actor(c.line->follows);
      c.tan_half = tan_half_of(c.line->lens, film_tan, script());
      c.aperture = std::max(0.0, c.line->lens.aperture);
    }
    for (CameraTrack& c : plan.cameras) {
      c.aim = aim(c.line->looks_at);
      if (c.line->facing.kind == Facing::Kind::toward) c.aim = aim({c.line->facing.toward});
      c.yaw = yaw_of(stage().axes, c.line->facing.degrees);
      if (c.follows >= 0 && !c.aim.any()) c.aim.at.push_back({c.follows, -1, {}});
      c.focus = aim(c.line->focus_on);
    }
  }

  void make() {
    film_tan = tan_half_of({-1, script().fov, -1, -1}, 0.5, script());
    if (plan.footage.empty()) footage();
    cast();
    if (!ok) return;
    double t = 0;
    for (const SceneLines& s : script().scenes) {
      scene(s, t);
      if (!ok) return;
    }
    if (music_from >= 0) {
      SoundCue& m = plan.sounds[music];
      m.to_s = plan.seconds;
      m.fade_out_s = std::max(m.fade_out_s, 0.5);
    }
    const auto by_time = [](auto& list) {
      std::ranges::stable_sort(list, {}, [](const auto& x) { return x.from_s; });
    };
    by_time(plan.shots);
    by_time(plan.fades);
    by_time(plan.subtitles);
    by_time(plan.blocks);
    by_time(plan.sounds);
    by_time(plan.happenings);
    for (ActorTrack& a : plan.actors)
      by_time(a.body), by_time(a.head), by_time(a.clips), by_time(a.held), by_time(a.seen),
          by_time(a.speech), find_leaps(plan, a);
    if (plan.shots.empty() || plan.shots[0].from_s > 0) {
      const bool camera = !plan.cameras.empty(), someone = !plan.actors.empty();
      if (!camera && !someone)
        return bad(script().scenes[0].line,
                   "nothing films this: name a camera, or a player to see through");
      if (plan.shots.empty())
        warn(script().scenes[0].line, camera ? "nothing is cut to: the first camera films it all"
                                             : "nothing is cut to: the first player's eyes are it");
      plan.shots.insert(plan.shots.begin(), {0, camera ? 0 : -1, camera ? -1 : 0, 0, 0});
    }
  }
};

// Of all but the recordings, which are read once, and the world's clock.
void empty(Plan& plan) {
  plan.seconds = 0;
  plan.actors.clear();
  plan.cameras.clear();
  plan.shots.clear();
  plan.fades.clear();
  plan.subtitles.clear();
  plan.sounds.clear();
  plan.happenings.clear();
  plan.scenes.clear();
  plan.blocks.clear();
  plan.pages.clear();
  plan.joins.clear();
  plan.stretches.clear();
}

}  // namespace

bool make_plan(Script script, Stage stage, Plan& plan, std::vector<Problem>& problems) {
  plan.script = std::move(script);
  plan.stage = std::move(stage);
  plan.footage.clear();
  plan.clock.paces = {Stretch::Pace{}};
  const size_t before = problems.size();
  bool ok = false;
  // Where the world is slowed, what ends after that is later. When a change of speed begins hangs
  // only on the ones before it, so each time through sets one more of them right.
  for (size_t known = 1;; known++) {
    problems.resize(before);
    empty(plan);
    Maker m{plan, problems};
    m.make();
    ok = m.ok;
    if (!ok || known >= m.said.size()) break;
    m.said.resize(known + 1);
    plan.clock.paces = std::move(m.said);
  }
  if (ok)
    for (const Miss& x : misses(plan)) problems.push_back({x.line, x.who + " " + x.says, true});
  std::ranges::stable_sort(problems, {}, &Problem::line);
  return ok;
}

}  // namespace ge::movie
