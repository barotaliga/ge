// The way search (way.hpp): the queue, the goals, the way read back, what bars it.
//
// ge:summary The way search's queue and goals, breath and hurts counted along it, bars let through
// ge:keywords way search a-star goal touch stand hidden sight breath hurt barred spread restart
// ge:skill shooterbots bots
// ge:test tests/shooterbots_way_test.cpp
#include "shooterbots/way.hpp"

#include <algorithm>
#include <cmath>

namespace ge::shooterbots {

namespace {

// How far a point lies from a box across the ground.
float off_box(Vec3f p, Vec3f lo, Vec3f hi) {
  const float dx = std::max({lo.x - p.x, p.x - hi.x, 0.f});
  const float dy = std::max({lo.y - p.y, p.y - hi.y, 0.f});
  return root_of(dx * dx + dy * dy);
}

WayTouch line(const WayLevel& level, Vec3f a, Vec3f b) {
  return level.sweep(level.ctx, a, b, WayPose::point, level.barred_open);
}

bool upright(WayGait g) {
  return g == WayGait::fall || g == WayGait::climb || g == WayGait::descend || g == WayGait::swim;
}

}  // namespace

WayGoal way_to_spot(Vec3f at, float across, float up) {
  WayGoal g;
  g.aim = WayAim::stand;
  g.lo = at - Vec3f{across, across, up};
  g.hi = at + Vec3f{across, across, up};
  return g;
}

WayGoal way_to_box(Vec3f lo, Vec3f hi) {
  WayGoal g;
  g.lo = lo;
  g.hi = hi;
  return g;
}

WaySearch::Seen& WaySearch::node(int32_t n) {
  const size_t i = static_cast<size_t>(n);
  if (i >= seen_.size()) seen_.resize(std::max(i + 1, seen_.size() * 2));
  Seen& s = seen_[i];
  if (s.stamp != stamp_) {
    s = {};
    s.cost = kWayNever;
    s.stamp = stamp_;
  }
  return s;
}

float WaySearch::left(Vec3f at) const {
  float far = 0;
  switch (goal_.aim) {
    case WayAim::touch: {
      const Vec3f grown{memory_.body().half(), memory_.body().half(), 0};
      far = off_box(at, goal_.lo - grown, goal_.hi + grown);
      break;
    }
    case WayAim::stand:
      far = off_box(at, goal_.lo, goal_.hi);
      break;
    case WayAim::hidden:
      return 0;
    case WayAim::sight:
      far = std::max(0.f, off_box(at, goal_.mark, goal_.mark) - goal_.furthest);
      break;
  }
  // A carry may set him down at the goal itself: no more is left than the way to the nearest one.
  for (const Vec3f& c : carries_) far = std::min(far, off_box(at, c, c));
  return std::max(0.f, far - carry_near_) / memory_.body().run;
}

bool WaySearch::touches(Vec3f at, WayPose pose) const {
  const WayWalker& b = memory_.body();
  if (goal_.aim == WayAim::stand)
    return at.x >= goal_.lo.x && at.y >= goal_.lo.y && at.z >= goal_.lo.z && at.x <= goal_.hi.x &&
           at.y <= goal_.hi.y && at.z <= goal_.hi.z;
  const float top = pose == WayPose::low ? b.low_top : b.maxs.z;
  if (at.x + b.mins.x > goal_.hi.x || at.x + b.maxs.x < goal_.lo.x ||
      at.y + b.mins.y > goal_.hi.y || at.y + b.maxs.y < goal_.lo.y ||
      at.z + b.mins.z > goal_.hi.z || at.z + top < goal_.lo.z)
    return false;
  return goal_.shape == nullptr || goal_.shape(goal_.ctx, at, pose);
}

bool WaySearch::met(const WayLevel& level, int32_t n) {
  const WayPlace& p = place_of(n);
  for (const Vec3f& spent : goal_.in_vain)
    if (length(p.at - spent) < goal_.apart) return false;
  const Vec3f eye = p.at + Vec3f{0, 0, memory_.body().eyes};
  if (goal_.aim == WayAim::hidden) {
    // Neither his middle nor his shoulders: a wall that hides a line does not hide a man.
    for (const Vec3f& from : goal_.eyes) {
      Vec3f side{from.y - eye.y, eye.x - from.x, 0};
      normalize(side);
      const float half = memory_.body().half(), wide = half + goal_.spare;
      for (const float s : {0.f, half, -half, wide, -wide})
        if (line(level, from, mad(eye, s, side)).free()) return false;
    }
    return !p.is(kWayWet | kWaySteep);
  }
  if (goal_.aim == WayAim::sight) {
    const float far = length(goal_.mark - eye);
    return far >= goal_.nearest && far <= goal_.furthest && !p.is(kWaySteep) &&
           line(level, eye, goal_.mark).share > 0.999f;
  }
  const WayPose pose = p.is(kWayLow) ? WayPose::low : WayPose::stand;
  bool there = touches(p.at, pose);
  if (!there && n != 0) {
    const Seen& s = seen_[static_cast<size_t>(n)];
    const WayLeg& l = legs_of(s.from)[static_cast<size_t>(s.leg)];
    if (upright(l.gait)) {
      // Past it on the way down or up.
      const float a = std::min(l.corner.z, p.at.z), b = std::max(l.corner.z, p.at.z);
      for (float z = a; z <= b && !there; z += memory_.body().step)
        there = touches({l.corner.x, l.corner.y, z}, WayPose::stand);
    }
  }
  if (!there || !goal_.seen) return there;
  const WayTouch t = line(level, eye, (goal_.lo + goal_.hi) * 0.5f);
  if (t.free()) return true;
  for (int k = 0; k < 3; k++)
    if (t.at[k] < goal_.lo[k] - 1 || t.at[k] > goal_.hi[k] + 1) return false;
  return !t.inside;
}

void WaySearch::restart(const WayLevel& level) {
  revision_ = memory_.revision();
  stamp_++;
  queue_.clear();
  way_ = {};
  start_ = {};
  short_of_air_ = false;
  carries_.clear();
  carry_near_ = 0;
  for (const WayCarry& c : level.carries) {
    carries_.push_back((c.lo + c.hi) * 0.5f);
    const Vec3f size = c.hi - c.lo;
    carry_near_ = std::max(carry_near_, root_of(size.x * size.x + size.y * size.y) * 0.5f +
                                            memory_.body().half() * 1.5f);
  }
  WayLook look(level, memory_);
  if (goal_.aim == WayAim::stand) look.meet((goal_.lo + goal_.hi) * 0.5f);
  done_ = !look.start(from_, start_);
  if (done_) return;
  node(0).cost = 0;
  if (shut_off()) {
    done_ = true;
    return;
  }
  queue_.push(0, left(start_.at.at));
}

// Whether the last look at everything already says no: he stands among the same places, and none of
// them is near the goal.
bool WaySearch::shut_off() const {
  if (whole_health_ < health_ || whole_revision_ != memory_.revision() ||
      (goal_.aim != WayAim::touch && goal_.aim != WayAim::stand) || start_.legs.empty())
    return false;
  const auto among = [&](int32_t place) {
    return static_cast<size_t>(place) < whole_.size() && whole_[static_cast<size_t>(place)];
  };
  for (const WayLeg& l : start_.legs)
    if (!among(l.to)) return false;
  const float grown = memory_.body().half() * 3 + kWayCell;  // and a leg's upright part beside it
  if (off_box(start_.at.at, goal_.lo, goal_.hi) <= grown) return false;
  const int32_t x0 = way_cell(goal_.lo.x - grown), x1 = way_cell(goal_.hi.x + grown);
  const int32_t y0 = way_cell(goal_.lo.y - grown), y1 = way_cell(goal_.hi.y + grown);
  if (static_cast<double>(x1 - x0) * (y1 - y0) > 4096) return false;
  for (int32_t y = y0; y <= y1; y++)
    for (int32_t x = x0; x <= x1; x++)
      for (int32_t i = memory_.in_column(way_middle(x), way_middle(y)); i >= 0;
           i = memory_.place(i).beside)
        if (among(i)) return false;
  return true;
}

bool WaySearch::shunned(Vec3f at, WayGait gait) const {
  return std::ranges::any_of(goal_.shuns, [&](const WayShun& s) {
    return (!s.leaps || gait == WayGait::leap) && off_box(at, s.at, s.at) < s.across &&
           std::fabs(at.z - s.at.z) < memory_.body().step;
  });
}

void WaySearch::exhausted() {
  if (goal_.most_s < kWayNever || short_of_air_ || !goal_.shuns.empty()) return;
  whole_.assign(memory_.size(), false);
  for (size_t n = 1; n < seen_.size() && n <= whole_.size(); n++)
    whole_[n - 1] = seen_[n].stamp == stamp_ && seen_[n].cost < kWayNever;
  whole_revision_ = memory_.revision();
  whole_health_ = health_;
}

void WaySearch::open(const WayLevel& level, int32_t n) {
  if (n > 0 && !place_of(n).is(kWayLooked)) {
    WayLook look(level, memory_);
    look.look(n - 1);
  }
  const Seen here = node(n);
  const WayPlace& p = place_of(n);
  const std::span<const WayLeg> legs = legs_of(n);
  const float breath = memory_.body().air_s * kBreathShare;
  // A leg may end so far past a goal it touched on the way.
  const float past = (memory_.body().half() + kWayCell) * 2 / memory_.body().run;
  for (size_t k = 0; k < legs.size(); k++) {
    const WayLeg& l = legs[k];
    if (l.harm >= health_) continue;
    const float cost = here.cost + l.seconds + kHurtSeconds * l.harm / health_;
    if (cost > goal_.most_s) continue;
    const WayPlace& to = memory_.place(l.to);
    if (!goal_.shuns.empty() && shunned(to.at, l.gait)) continue;
    const bool dives = to.is(kWayWet) && !to.is(kWayBreath);
    const float under = dives ? here.under + (p.is(kWayWet) ? l.seconds : 0) : 0;
    if (under > breath) {
      short_of_air_ = true;
      continue;
    }
    Seen& s = node(l.to + 1);
    if (cost >= s.cost) continue;
    const float rest = left(to.at);
    if (cost + rest - past > goal_.most_s) continue;
    s.cost = cost;
    s.under = under;
    s.from = n;
    s.leg = static_cast<int32_t>(k);
    queue_.push(l.to + 1, static_cast<double>(cost) + rest);
  }
}

void WaySearch::trace_back(int32_t n) {
  way_.found = true;
  way_.seconds = node(n).cost;
  for (int32_t i = n;; i = seen_[static_cast<size_t>(i)].from) {
    const Seen& s = seen_[static_cast<size_t>(i)];
    WayPace step;
    step.at = place_of(i).at;
    step.marks = place_of(i).marks;
    step.corner = step.at;
    if (i != 0) {
      const WayLeg& l = legs_of(s.from)[static_cast<size_t>(s.leg)];
      step.gait = l.gait;
      step.corner = l.corner;
      step.into_x = l.into_x;
      step.into_y = l.into_y;
      step.seconds = l.seconds;
      step.harm = l.harm;
      step.speed = l.speed;
      step.thing = l.thing;
      step.barred = l.barred;
      way_.harm += l.harm;
    }
    way_.steps.push_back(step);
    if (i == 0) break;
  }
  std::reverse(way_.steps.begin(), way_.steps.end());
}

void WaySearch::begin(const WayLevel& level, Vec3f from, const WayGoal& goal, float health) {
  memory_.watch(level.things);
  from_ = from;
  goal_ = goal;
  health_ = std::max(health, 1.f);
  restart(level);
}

bool WaySearch::work(const WayLevel& level, size_t places) {
  if (done_) return true;
  if (memory_.revision() != revision_) {
    restart(level);
    if (done_) return true;
  }
  for (size_t i = 0; i < places;) {
    if (queue_.empty()) {
      exhausted();
      done_ = true;
      return true;
    }
    double key = 0;
    const int32_t n = queue_.pop(key);
    Seen& s = node(n);
    if (key > static_cast<double>(s.cost) + left(place_of(n).at) + 1e-9) continue;
    way_.opened++;
    i++;
    if (met(level, n)) {
      trace_back(n);
      done_ = true;
      return true;
    }
    open(level, n);
  }
  return false;
}

const Way& WaySearch::find(const WayLevel& level, Vec3f from, const WayGoal& goal, float health) {
  begin(level, from, goal, health);
  while (!work(level, 1u << 20)) {
  }
  return way_;
}

WayBars way_barred(const WayLevel& level, const WayWalker& body, Vec3f from, const WayGoal& goal,
                   float health) {
  // Its own memory: what is known with the bars standing is not true with them let through.
  WayMemory memory(body);
  WaySearch search(memory);
  return way_barred(level, search, from, goal, health, {});
}

WayLevel WayBarAsk::let_through(const WayLevel& level) {
  WayLevel open = level;
  open.barred_open = true;
  zones_.assign(level.zones.begin(), level.zones.end());
  for (WayZone& z : zones_) {
    if (z.kind != WayZoneKind::bar) continue;
    const bool wall = std::ranges::find(walls_, z.thing) != walls_.end();
    z.seconds = wall ? kWayNever : std::max(z.seconds, kBarSeconds);
  }
  open.zones = zones_;
  return open;
}

void WayBarAsk::begin(const WayLevel& level, WaySearch& search, Vec3f from, const WayGoal& goal,
                      float health, std::span<const int32_t> walls) {
  search_ = &search;
  walls_.assign(walls.begin(), walls.end());
  bars_ = {};
  search.begin(let_through(level), from, goal, health);
}

size_t WayBarAsk::opened() const { return search_ != nullptr ? search_->way().opened : 0; }

bool WayBarAsk::work(const WayLevel& level, size_t places) {
  if (search_ == nullptr) return true;
  const WayLevel open = let_through(level);
  if (!search_->work(open, places)) return false;
  const WayWalker& body = search_->body();
  bars_.way = search_->way();
  search_ = nullptr;
  bars_.reached = bars_.way.found;
  std::vector<int32_t>& things = bars_.things;
  for (size_t i = 1; i < bars_.way.steps.size(); i++) {
    const WayPace& s = bars_.way.steps[i];
    if (!s.barred) continue;
    // One leg may go through more than one of them.
    const Vec3f before = bars_.way.steps[i - 1].at;
    const WayPose pose =
        s.gait == WayGait::stoop || (s.marks & kWayLow) != 0 ? WayPose::low : WayPose::stand;
    for (const WayZone& z : zones_)
      if (z.kind == WayZoneKind::bar &&
          (way_crosses(open, body, z, before, s.corner, pose) ||
           way_crosses(open, body, z, s.corner, s.at, pose)) &&
          std::ranges::find(things, z.thing) == things.end())
        things.push_back(z.thing);
  }
  return true;
}

WayBars way_barred(const WayLevel& level, WaySearch& search, Vec3f from, const WayGoal& goal,
                   float health, std::span<const int32_t> walls) {
  WayBarAsk ask;
  ask.begin(level, search, from, goal, health, walls);
  while (!ask.work(level, 1u << 20)) {
  }
  return ask.bars();
}

}  // namespace ge::shooterbots
