// The film gone through for its picture from above (film_map.hpp): everyone's way, map by map.
// film_map_draw.cpp draws them.
//
// ge:summary Samples a film's ways for movie_map: actors, a recording's players, cameras, things
// ge:keywords movie film_map sample ways level_of mark_times things rockets marks
// ge:skill movie debug
// ge:test tests/movie_film_map_test.cpp
#include "movie/film_map.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/math.hpp"

namespace ge::movie {
namespace {

constexpr int kRate = 30;        // dots a second
constexpr double kCut = 0.1;     // the recording jumped farther than this, s: a cut
constexpr double kApart = 64;    // units from everyone: a thing of its own, not part of a body
constexpr double kThrown = 100;  // units a dot: no thing flies that fast, it is another one

double between(const Vec3& a, const Vec3& b) {
  return core::hypot3(a.x - b.x, a.y - b.y, a.z - b.z);
}

Route& way_of(std::vector<Route>& ways, Route::Kind kind, const std::string& name, int shot = -1) {
  const auto at = std::ranges::find_if(
      ways, [&](const Route& w) { return w.kind == kind && w.shot == shot && w.name == name; });
  if (at != ways.end()) return *at;
  ways.push_back({kind, name, shot, {}, {}});
  return ways.back();
}

// A thing is one the film's people do not carry: it went off on its own, and went somewhere.
bool own_way(const Route& thing, const std::vector<Route>& ways) {
  double alone = 0, went = 0;
  for (const Route::Dot& d : thing.dots) {
    went = std::max(went, between(d.at, thing.dots[0].at));
    double nearest = 1e9;
    for (const Route& w : ways) {
      if (w.kind != Route::Kind::cast && w.kind != Route::Kind::other) continue;
      const auto then = std::ranges::lower_bound(w.dots, d.t, {}, &Route::Dot::t);
      if (then != w.dots.end() && then->t < d.t + 1e-6)
        nearest = std::min(nearest, between(then->at, d.at));
    }
    if (nearest < 1e9) alone = std::max(alone, nearest);
    if (nearest >= 1e9) alone = std::max(alone, kApart);
  }
  return alone >= kApart && went >= kApart;
}

}  // namespace

std::vector<double> mark_times(Span span, int most) {
  const double length = span.to_s - span.from_s;
  double step = 600;
  for (const double s : {0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0})
    if (length / s <= most) {
      step = s;
      break;
    }
  std::vector<double> t;
  for (int64_t k = static_cast<int64_t>(std::ceil(span.from_s / step - 1e-9));
       double(k) * step < span.to_s - 1e-9; k++)
    t.push_back(double(k) * step);
  return t;
}

FilmMap::FilmMap(const Plan& plan, Span span, std::string title, DrawnAt drawn, MapFrom above)
    : plan_(plan),
      span_(span),
      title_(std::move(title)),
      drawn_(std::move(drawn)),
      above_(std::move(above)) {
  const double end = plan.seconds - 1e-6;
  span_.from_s = core::clamp(span.from_s, 0, end);
  span_.to_s = core::clamp(span.to_s, span_.from_s, end);
  next_ = static_cast<int64_t>(std::ceil(span_.from_s * kRate - 1e-9));
  // The next scene begins at the span's end: its first picture is not this one's.
  last_ = static_cast<int64_t>(std::ceil(span_.to_s * kRate - 1e-6)) - 1;
}

double FilmMap::time() const {
  if (next_ <= last_) return double(next_) / kRate;
  return drawn_levels_ < levels_.size() ? levels_[drawn_levels_].first_s : span_.to_s;
}

void FilmMap::next() {
  if (next_ <= last_) {
    sample(moment_at(plan_, time()));
    next_++;
    return;
  }
  if (drawn_levels_ >= levels_.size()) return;
  Level& level = levels_[drawn_levels_];
  std::vector<Route> kept;
  for (const Route& w : level.ways)
    if (w.kind != Route::Kind::thing || own_way(w, level.ways)) kept.push_back(w);
  level.ways = std::move(kept);
  draw(level);
  drawn_levels_++;
}

FilmMap::Level& FilmMap::level_of(const Moment& m) {
  const std::string& map = m.source.footage ? m.source.footage->map : plan_.script.map;
  for (Level& l : levels_)
    if (l.map == map) return l;
  Level l;
  l.map = map, l.footage = m.source.footage, l.first_s = m.t;
  levels_.push_back(std::move(l));
  return levels_.back();
}

void FilmMap::sample(const Moment& m) {
  if (m.page) {
    level_ = -1;  // nobody walks through a page
    return;
  }
  Level& level = level_of(m);
  const int n = static_cast<int>(&level - levels_.data());
  const double ran = m.source.at_s - source_.at_s;
  const bool same = level_ == n && m.source.index == source_.index &&
                    std::fabs(ran - m.source.speed * (m.t - sampled_)) < kCut;
  const auto dot = [&](Route& w, Route::Dot d, bool leapt_here) {
    d.t = m.t;
    d.joined = same && !leapt_here && !w.dots.empty() && w.dots.back().t > m.t - 1.5 / kRate;
    w.dots.push_back(d);
  };

  for (const ActorMoment& a : m.actors) {
    const ActorTrack& track = plan_.actors[size_t(a.actor)];
    const bool leapt_here = std::ranges::any_of(
        track.leaps, [&](const Leap& l) { return l.at_s > sampled_ && l.at_s <= m.t; });
    Route& w = way_of(level.ways, Route::Kind::cast, track.name);
    if (track.who) w.wears = track.who->skin + " " + track.who->colours;
    dot(w, {0, a.pos, a.yaw}, leapt_here);
  }
  if (const Footage* f = m.source.footage) {
    for (size_t i = 0; i < f->players.size(); i++) {
      const Taken now = taken_at(f->players[i], m.source.at_s);
      if (!now.there) continue;
      const ActorTrack* cast = nullptr;
      for (const ActorTrack& a : plan_.actors)
        if (a.player && size_t(m.source.index) < a.in.size() &&
            a.in[size_t(m.source.index)] == static_cast<int>(i))
          cast = &a;
      const Taken before = taken_at(f->players[i], source_.at_s);
      dot(way_of(level.ways, cast ? Route::Kind::cast : Route::Kind::other,
                 cast ? cast->name : f->players[i].name),
          {0, now.pos, now.yaw}, same && (!before.there || leapt(before, now)));
    }
    if (const Stretch* s = plan_.stretch(m.t); s && same)
      for (const FootageEvent& e : f->events)
        if (e.at_s > source_.at_s && e.at_s <= m.source.at_s)
          level.events.push_back({s->film(e.at_s), e.what});
  }
  if (drawn_) {
    std::vector<Drawn> things;
    drawn_(m, things);
    for (const Drawn& d : things) {
      if (d.carried) continue;
      Route& w = way_of(level.ways, Route::Kind::thing, d.name);
      const bool other = !w.dots.empty() && between(w.dots.back().at, d.pos) > kThrown;
      dot(w, {0, d.pos, d.yaw}, d.moved || other);
    }
  }
  for (const Under& u : m.under) {
    if (std::ranges::any_of(level.marks, [&](const Mark& k) { return k.what == u.what; })) continue;
    const auto by = std::ranges::find(m.actors, u.what->actor, &ActorMoment::actor);
    if (u.what->kind == Happening::Kind::effect)
      level.marks.push_back({m.t, u.pos, u.what->name, u.what});
    else if (u.what->kind == Happening::Kind::fire && by != m.actors.end())
      level.marks.push_back({m.t, by->pos, "fires", u.what});
  }
  const camera::Pose& p = m.steady;
  const std::string by = m.camera >= 0 ? plan_.cameras[size_t(m.camera)].name
                         : m.eyes >= 0 ? "eyes of " + plan_.actors[size_t(m.eyes)].name
                                       : "";
  // Through someone's eyes the view goes where they do, through a teleporter too.
  Route& lens = way_of(level.ways, Route::Kind::camera, by, m.shot);
  const bool leapt_here =
      !lens.dots.empty() && m.camera < 0 && between(lens.dots.back().at, p.eye) > kThrown;
  dot(lens, {0, p.eye, p.yaw, p.pitch, p.fov_y, m.lens.mm}, leapt_here);

  level_ = n, source_ = m.source, sampled_ = m.t;
}

}  // namespace ge::movie
