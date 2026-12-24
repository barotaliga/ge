// The solo player's step and his legs (solo_player.hpp).
//
// ge:summary The solo player's turn: the plan's step, the way to what he is after, doors, lifts
// ge:keywords solo player turn step way walk press door lift wait held-up view keys
// ge:skill shooterbots bots
// ge:test tests/shooterbots_solo_player_test.cpp
#include "shooterbots/solo_player.hpp"
#include "core/libm/libm.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include "shooterbots/solo_sense.hpp"

namespace ge::shooterbots {

namespace {

constexpr float kMidLift = 12;  // units off the middle of a floor that carries him
constexpr float kAgainst =
    16;  // so near a solid thing and he walks on till he is against it, units
constexpr float kShootsFrom = 1100;             // the furthest he shoots at a thing from
constexpr float kFightsFrom = 640;              // and goes up to a foe that hides
constexpr double kOpens = 2.5, kOpensOn = 1.2;  // s at a door in vain, and then on against it
constexpr float kPressed = 1.4f;  // s, his body against it with nothing to show for it
constexpr float kWaysAgain = 0.3f, kWaysAgainMost = 8;  // s, between two looks for a way
constexpr float kWaysMoved = 1;   // s, and when the level has stirred between them
constexpr float kGoalMoved = 72;  // a goal that has gone so far wants another way, units
constexpr float kBreaksAt = 320;  // what stands in his way is shot from here on
constexpr double kDryFor = 2;     // s a place has not hurt him, and it is dry
constexpr double kDryMost = 15;   // s, on his way to it
constexpr double kStands = 6;     // s, before he does anything about it
constexpr float kPushed = 40;     // units of floor it asks
constexpr double kPushes = 0.6;   // s, at one side of what hems him in
constexpr double kCarries = 30;   // s, what he is to ride has not moved, and it will not
constexpr float kNamesake = 48;   // what a thing tried before weighs against its place, units
// Another place to do it from: so far from the last (his hand, his gun), within so long a way (s),
// and so many of them before he begins with the first again.
constexpr float kBesideHand = 28, kBesideShot = 72, kNearBy = 8;
constexpr size_t kPlaces = 5;
// Missed so often a place is left out of his ways, for so long; a miss is kept in mind so long (s).
constexpr int kMisses = 2;
constexpr double kMissFor = 90, kMissKept = 60;
// units: the same place, and what is left out of it, or of one that killed him
constexpr float kMissNear = 24, kMissShuns = 12, kMissDeadly = 40;
constexpr float kMissAbove = 12;  // units over him: a place to climb to
// Leaps over one gap have marks all along its far side: so far apart they are one leap to him.
// And so far round it are all left out, once he has missed three anywhere about.
constexpr float kMissLeap = 72, kMissGap = 512;
constexpr int kMissesAll = 3;
// s: what he fetched or worked so lately may be what undid him; how long such a prize is left
constexpr double kFetchedLately = 20, kWorkedLately = 12, kLeftFor = 300;

}  // namespace

void SoloPlayer::begin(const SoloPlan* plan, size_t step) {
  *this = SoloPlayer(habits_);
  plan_ = plan;
  step_ = step;
}

void SoloPlayer::begin_again(double now, uint32_t turn) {
  // Steps of the golden section round a circle never meet: each wait is its own.
  const double round = static_cast<double>(turn) * 0.6180339887498949;
  wait_until_ = now + 0.3 + 3.9 * (round - std::floor(round));
  salt_ = turn;
  legs_.stale = true;
  question_ = 0;
}

solo_mind::Undoing SoloPlayer::undoing(const SoloView& v, bool cut_off) const {
  solo_mind::Undoing u;
  u.at = v.me.at;
  const auto next = feet_.next();
  u.cut_off = cut_off;
  if (cut_off) {
    u.leap = has_leapt_;
    if (u.leap) u.at = leapt_;
  } else if (legs_.found && next < legs_.way.steps.size() &&
             legs_.way.steps[next].gait == WayGait::leap) {
    u.leap = true;
    u.at = legs_.way.steps[next].at;
  }
  if (!cut_off && v.now - worked_.until < kWorkedLately) u.worked = worked_.thing;
  if (v.now - fetched_.until < kFetchedLately) u.fetched = fetched_.thing;
  return u;
}

void SoloPlayer::heed(double now, const std::vector<solo_mind::Undoing>& undoings) {
  std::erase_if(misses_, [](const solo_mind::Miss& m) { return m.learnt; });
  for (const solo_mind::Undoing& u : undoings) {
    if (u.times < kMisses) continue;
    misses_.push_back({u.at, u.leap, true, u.cut_off, u.times, now + kMissFor});
    if (u.worked != kSoloNobody) tried_.push_back({u.worked, now + kMissFor});
    if (u.fetched != kSoloNobody) left_.push_back({u.fetched, now + kLeftFor});
  }
}

void SoloPlayer::next_step(double now) {
  step_++;
  at_.began = now;
  at_.arrived = -1;
  at_.thing = kSoloNobody;
  at_.sleeps = at_.moved = -1;
  at_.seen = at_.ready = at_.rode = false;
  aims_.clear();
  std::erase_if(misses_, [](const solo_mind::Miss& m) { return !m.learnt; });
  legs_.stale = true;
  legs_.again = 0;
  shut_since_ = -1;
}

void SoloPlayer::settle_steps(const SoloView& v) {
  while (doing() != nullptr && step_done(v)) next_step(v.now);
}

// The thing the step is about: the one he is at already while it is still there, else the best of
// those that go by its name: awake before asleep, near its spot (or near him) before far.
const SoloThing* SoloPlayer::step_thing(const SoloView& v) {
  const SoloStep& s = *doing();
  const auto fits = [&](const SoloThing& t) {
    if (s.what == SoloDo::leave && t.kind != SoloKind::exit) return false;
    return (s.what == SoloDo::leave && s.who.empty()) || s.means(t);
  };
  const SoloThing* now = v.find(at_.thing);
  if (now != nullptr && now->here() && fits(*now)) return now;
  const Vec3f about = s.has_spot && s.what != SoloDo::ride ? s.spot : v.me.at;
  // Where the step says which place it means, that says more than what he tried there before.
  const float tried = s.has_spot && s.what != SoloDo::ride ? kNamesake : 1e5f;
  const SoloThing* best = nullptr;
  float nearest = 0;
  for (const SoloThing& t : v.things) {
    if (t.state == SoloState::gone || !fits(t)) continue;
    // One he has made nothing of (a way out behind a wall) comes after the others.
    const bool idle =
        s.what == SoloDo::work && t.work == SoloWork::none;  // the door, not its switch
    const float far = length(t.middle() - about) + (t.here() ? 0.f : 1e6f) + (idle ? 1e7f : 0.f) +
                      (noted(tried_, t.id, v.now) ? tried : 0.f);
    if (best != nullptr && far >= nearest) continue;
    best = &t;
    nearest = far;
  }
  at_.thing = best != nullptr ? best->id : kSoloNobody;
  return best;
}

bool SoloPlayer::step_done(const SoloView& v) {
  const SoloStep& s = *doing();
  const SoloSelf& me = v.me;
  if (s.what == SoloDo::mood) {
    mood_ = s.mood;
    return true;
  }
  if (s.what == SoloDo::leave) return false;
  if (s.what == SoloDo::stand) {
    const Vec3f off = s.spot - me.at;
    const bool there = length(Vec3f{off.x, off.y, 0}) < 28 && std::fabs(off.z) < 40;
    if (!there) at_.arrived = -1;
    if (there && at_.arrived < 0) at_.arrived = v.now;
    return there && v.now - at_.arrived >= static_cast<double>(s.stay);
  }
  if (s.what == SoloDo::clear && s.who.empty())
    return std::ranges::none_of(v.things, [](const SoloThing& t) {
      return t.kind == SoloKind::foe && t.here() && t.health > 0;
    });
  const int32_t was = at_.thing;
  const SoloThing* t = step_thing(v);
  if (t != nullptr && s.what == SoloDo::ride) {
    at_.rode = at_.rode || me.on == t->id;
    const Vec3f off = s.spot - me.at;
    return at_.rode && length(Vec3f{off.x, off.y, 0}) < 160 && std::fabs(off.z) < 12;
  }
  if (t != nullptr && s.what == SoloDo::slay) {
    at_.seen = true;
    return t->health <= 0;
  }
  if (t != nullptr && s.what == SoloDo::clear)
    return t->state == SoloState::done || t->state == SoloState::going;
  if (t == nullptr) return at_.seen;
  // Gone as he stepped in: that was his touch, even if the name now finds its neighbour.
  if (at_.seen && was != kSoloNobody && was != t->id && v.find(was) == nullptr) return true;
  at_.seen = true;
  if (t->state == SoloState::done) return true;
  if (s.what == SoloDo::touch && t->here() && t->kind != SoloKind::door &&
      solo_touches(v, t->lo, t->hi, 1))
    return true;
  if (t->state == SoloState::ready) at_.ready = true;
  // Only a start he was there to see counts as his.
  return at_.ready && t->state == SoloState::going;
}

bool SoloPlayer::climbs() const {
  if (!legs_.found || feet_.next() >= legs_.way.steps.size()) return false;
  const WayGait g = legs_.way.steps[feet_.next()].gait;
  return g == WayGait::climb || g == WayGait::descend || g == WayGait::leap;
}

WayGoal SoloPlayer::goal_of(const SoloView& v, const SoloAim& aim) const {
  const SoloThing* t = v.find(aim.thing);
  // What came to nothing from the place he was told is tried from others too.
  const bool elsewhere = !legs_.in_vain.empty();
  if (t == nullptr || aim.how == SoloAim::How::spot || (aim.here && !elsewhere))
    return way_to_spot(aim.spot, aim.slack, 40);
  Vec3f lo = t->lo, hi = t->hi;
  const bool solid = t->kind == SoloKind::lever || t->kind == SoloKind::door ||
                     t->kind == SoloKind::wall || t->kind == SoloKind::foe;
  float grow = solid ? kAgainst : 0;
  if (aim.how == SoloAim::How::hand) grow = habits_.hand_reach * 0.6f;
  // Up to the foe himself, with a blade or when he was not to be seen from where he should be.
  const bool strikes =
      aim.how == SoloAim::How::fight && (elsewhere || best_gun(v, 400, t->blast_only) == nullptr);
  if (aim.how == SoloAim::How::shot || (aim.how == SoloAim::How::fight && !strikes)) {
    WayGoal g;
    g.aim = WayAim::sight;
    g.mark = t->mark;
    g.furthest = aim.how == SoloAim::How::shot ? kShootsFrom : kFightsFrom;
    return g;
  }
  Vec3f by{grow, grow, grow};
  // A plate thinner than his places are apart: near it is enough, he walks on from there.
  if (!solid)
    for (int k = 0; k < 2; k++) by[k] = std::max(by[k], (kAgainst - (hi[k] - lo[k])) * 0.5f);
  WayGoal g = way_to_box(lo - by, hi + by);
  g.seen = aim.how == SoloAim::How::hand;
  return g;
}

// The places he keeps from by now.
std::vector<WayShun> SoloPlayer::shunned() const {
  int fell = 0;
  for (const solo_mind::Miss& m : misses_) fell += m.leap && !m.learnt ? m.times : 0;
  std::vector<WayShun> shuns;
  for (const solo_mind::Miss& m : misses_) {
    if (m.leap && (m.dead_end || (!m.learnt && fell >= kMissesAll)))
      shuns.push_back({m.at, kMissGap, true});
    else if (m.times >= kMisses)
      shuns.push_back({m.at, m.leap ? kMissLeap : m.learnt ? kMissDeadly : kMissShuns, m.leap});
  }
  return shuns;
}

// A way to the aim looked for. `keep`: when there is none, the one he has stays his.
bool SoloPlayer::ask(Now& now, const SoloAim& aim, float most_s, bool keep) {
  const SoloView& v = now.v;
  SoloGround& g = now.g;
  if (aim.thing != legs_.goal.thing || aim.how != legs_.goal.how) legs_.in_vain.clear();
  std::vector<WayShun> shuns = shunned();
  const auto look = [&]() -> const Way& {
    WayGoal goal = goal_of(v, aim);
    goal.most_s = most_s;
    if (!legs_.in_vain.empty()) {
      goal.most_s = std::min(most_s, kNearBy);
      if (aim.how != SoloAim::How::fight) goal.in_vain = legs_.in_vain;
      goal.apart = aim.how == SoloAim::How::shot ? kBesideShot : kBesideHand;
    }
    goal.shuns = shuns;
    g.asked++;
    return g.search.find(v.way, v.me.at, goal, v.me.health);
  };
  const Way* looked = &look();
  if (!looked->found && !legs_.in_vain.empty()) {
    // No other place near by: the first again.
    legs_.in_vain.clear();
    looked = &look();
  }
  if (!looked->found && !shuns.empty()) {
    // No way round: what he missed is tried after all, but not a leap there is no coming back from.
    const auto mere = [](const solo_mind::Miss& m) { return !m.dead_end; };
    if (std::erase_if(misses_, mere) > 0) shuns = shunned();
    looked = &look();
  }
  const Way& way = *looked;
  if (!way.found && keep) return false;
  legs_.found = way.found;
  legs_.way = way;
  legs_.goal = aim;
  if (const SoloThing* t = v.find(aim.thing)) legs_.goal.spot = t->middle();
  legs_.asked = v.now;
  legs_.stale = false;
  legs_.press = -1;
  if (way.found) feet_.set(way, v.body);
  return way.found;
}

void SoloPlayer::look_at(const SoloView& v, Vec3f at, float near) {
  aim_angles(v.me.eye(), at, eyes_.yaw, eyes_.pitch);
  eyes_.near = near;
  eyes_.taken = true;
}

// At the end of his way: what is done there.
void SoloPlayer::at_the_end(Now& now, const SoloAim& aim) {
  const SoloView& v = now.v;
  SoloKeys& keys = now.keys;
  if (legs_.press < 0) legs_.press = v.now;
  const double pressed = v.now - legs_.press;
  const SoloThing* t = v.find(aim.thing);
  if (t == nullptr || aim.how == SoloAim::How::spot) {
    const Vec3f off = aim.spot - v.me.at;
    const float far = length(Vec3f{off.x, off.y, 0});
    float unused = 0;
    if (far > 6) aim_angles({}, Vec3f{off.x, off.y, 0}, keys.yaw, unused);
    keys.ahead = far > 6 ? std::min(far / 60, 0.5f) : 0;
    if (far > aim.slack * 1.5f) legs_.stale = true;
    return;
  }
  switch (aim.how) {
    case SoloAim::How::body: {
      // Against it, and at what lies over his head with a hop.
      const Vec3f off = t->middle() - v.me.at;
      float unused = 0;
      if (off.x != 0 || off.y != 0) aim_angles({}, Vec3f{off.x, off.y, 0}, keys.yaw, unused);
      keys.ahead = 1;
      keys.jump = t->lo.z > v.me.at.z + v.body.maxs.z - 2 && v.me.ground;
      break;
    }
    case SoloAim::How::hand:
      look_at(v, t->mark, 5);
      eyes_.uses = true;
      break;
    case SoloAim::How::shot:
      look_at(v, t->mark, 2);
      eyes_.fires = t->state == SoloState::ready;
      if (const SoloGun* g = best_gun(v, length(t->mark - v.me.eye()), false))
        keys.gun = g->row->number;
      break;
    default:
      break;
  }
  if (pressed < static_cast<double>(kPressed) * (aim.how == SoloAim::How::shot ? 4 : 1)) return;
  // Nothing came of it: another place to do it from, and after a few of those it is let be.
  legs_.stale = true;
  const bool hidden = aim.how == SoloAim::How::fight && !him_.clear;
  if (hidden || aim.how == SoloAim::How::hand || aim.how == SoloAim::How::shot) {
    if (legs_.in_vain.size() >= kPlaces) legs_.in_vain.clear();
    legs_.in_vain.push_back(v.me.at);
  }
  if (aims_.size() > 1 && aside_.thing == kSoloNobody && legs_.pressed++ >= 4) {
    tried_.push_back({aim.thing, v.now + 60});
    aims_.resize(1);
    legs_.pressed = 0;
  }
}

// On a floor that is under way he stands.
bool SoloPlayer::lifted(Now& now) const {
  const SoloView& v = now.v;
  SoloKeys& keys = now.keys;
  const SoloThing* on = v.find(v.me.on);
  if (on == nullptr || on->kind != SoloKind::lift || on->state != SoloState::going) return false;
  // In the middle of it, where a shaft or a hole above is widest.
  Vec3f off = on->middle() - v.me.at;
  off.z = 0;
  float unused = 0;
  if (length(off) > kMidLift) aim_angles({}, off, keys.yaw, unused);
  keys.ahead = length(off) > kMidLift ? std::min(length(off) / 60, 0.5f) : 0;
  keys.side = 0;
  keys.jump = false;
  return true;
}

// What a step has him ride leaves when it will. On it he stays, whatever lies about; beside it he
// has patience before he looks for something to do.
bool SoloPlayer::carried(const SoloView& v) {
  const SoloStep* s = doing();
  const SoloThing* t = s != nullptr && s->what == SoloDo::ride ? v.find(at_.thing) : nullptr;
  if (t == nullptr) return false;
  if (at_.moved < 0 || t->state == SoloState::going) at_.moved = v.now;
  if (v.now - at_.moved > kCarries) return false;
  if (shut_since_ >= 0) shut_since_ = v.now;
  if (v.me.on != t->id) return false;
  aside_.kind = solo_mind::Errand::none;
  aside_.thing = kSoloNobody;
  aims_.resize(std::min<size_t>(aims_.size(), 1));
  legs_.stale = true;
  return true;
}

// The lift is not down yet: beside it, never under it.
void SoloPlayer::wait_beside(Now& now, const SoloThing& lift) const {
  const SoloView& v = now.v;
  SoloKeys& keys = now.keys;
  constexpr float kRoom = 12;
  const Vec3f lo = v.me.at + v.body.mins, hi = v.me.at + v.body.maxs;
  keys = {};
  keys.yaw = v.me.yaw;
  const bool under = hi.x > lift.lo.x - kRoom && lo.x < lift.hi.x + kRoom &&
                     hi.y > lift.lo.y - kRoom && lo.y < lift.hi.y + kRoom;
  if (!under || legs_.way.steps.empty()) return;
  // Back the way he came, or straight away from its middle.
  Vec3f off = v.me.at - lift.middle();
  off.z = 0;
  const Vec3f back = legs_.way.steps[0].at - lift.middle();
  if (length(Vec3f{back.x, back.y, 0}) > length(off) + 8) off = legs_.way.steps[0].at - v.me.at;
  float unused = 0;
  aim_angles({}, Vec3f{off.x, off.y, 0}, keys.yaw, unused);
  keys.ahead = 0.7f;
}

// At a door or a wall in his way he stops, but not for good: what his hand or his shot does not get
// to from here it may a step further on.
bool SoloPlayer::stops_for(const SoloThing& t, double now) {
  if (t.state != SoloState::ready) return true;
  const double most = kOpens * (t.work == SoloWork::shot ? 3 : 1);
  if (legs_.opens < 0 || now - legs_.opens > most + kOpensOn) legs_.opens = now;
  return now - legs_.opens < most;
}

// What his way goes through and he has to see to. True: his legs wait for it.
bool SoloPlayer::opens_ahead(Now& now) {
  const SoloView& v = now.v;
  SoloKeys& keys = now.keys;
  for (size_t i = feet_.next(); i < std::min(feet_.next() + 3, legs_.way.steps.size()); i++) {
    const WayPace& to = legs_.way.steps[i];
    const SoloThing* t = v.find(to.thing);
    if (t == nullptr) continue;
    if (to.gait == WayGait::ride && t->kind == SoloKind::lift) {
      if (t->state == SoloState::ready || v.me.on == t->id || i > feet_.next()) continue;
      wait_beside(now, *t);
      return true;
    }
    const float far = solo_apart(v, t->lo, t->hi);
    if (t->work == SoloWork::hand && far < habits_.hand_reach) {
      if (t->state != SoloState::ready && t->state != SoloState::going) continue;
      look_at(v, t->mark, 6);
      eyes_.uses = t->state == SoloState::ready;
      if (!stops_for(*t, v.now)) return false;
      keys.ahead = keys.side = 0;
      keys.jump = false;
      keep_depth(now);
      return true;
    }
    if (t->work == SoloWork::shot && t->state == SoloState::ready && far < kBreaksAt &&
        v.clear(t->mark, t->id)) {
      look_at(v, t->mark, 3);
      eyes_.fires = true;
      if (!stops_for(*t, v.now)) return false;
      keys.ahead = keys.side = 0;
      keys.jump = false;
      keep_depth(now);
      return true;
    }
  }
  depth_ = kNoDepth;
  legs_.opens = -1;
  return false;
}

// While he waits in the water he stays at the height he came at: what opens is to be swum through.
void SoloPlayer::keep_depth(Now& now) {
  const SoloSelf& me = now.v.me;
  if (!me.water || me.ground) {
    depth_ = kNoDepth;
    return;
  }
  if (depth_ == kNoDepth) depth_ = me.at.z;
  now.keys.jump = me.at.z < depth_;
}

// He has not got to the next place of his way.
void SoloPlayer::missed(double now, Vec3f at) {
  if (!legs_.found || feet_.next() >= legs_.way.steps.size()) return;
  const WayPace& to = legs_.way.steps[feet_.next()];
  if (to.thing >= 0) return;  // a door or a lift has its own time
  const bool leap = to.gait == WayGait::leap;
  // On his own height it is something that goes by, or stands about, and may be gone next time.
  if (!leap && to.at.z < at.z + kMissAbove) return;
  for (solo_mind::Miss& m : misses_) {
    if (m.leap != leap || m.learnt || length(m.at - to.at) > (leap ? kMissLeap : kMissNear))
      continue;
    m.until = now + (++m.times >= kMisses ? kMissFor : kMissKept);
    return;
  }
  misses_.push_back({to.at, leap, false, false, 1, now + kMissKept});
}

void SoloPlayer::held_up(Now& now, bool waits) {
  const SoloView& v = now.v;
  SoloGround& g = now.g;
  SoloKeys& keys = now.keys;
  float left = 0;
  for (size_t i = feet_.next(); i < legs_.way.steps.size(); i++) left += legs_.way.steps[i].seconds;
  const HeldStep h = held_.see(static_cast<float>(v.now), legs_.goal.thing, v.me.at, left, waits);
  switch (h.what) {
    case HeldDo::go:
      return;
    case HeldDo::feet:
      keys.side = static_cast<float>(((salt_ & 1) != 0 ? -1 : 1) * h.side);
      keys.jump = keys.jump || (h.hop && v.me.ground);
      return;
    case HeldDo::another_way: {
      const Vec3f by{96, 96, 96};
      g.memory.forget(v.me.at - by, v.me.at + by);
      if (!h.rounds) missed(v.now, v.me.at);
      legs_.stale = true;
      return;
    }
    case HeldDo::another_goal:
      legs_.stale = true;
      if (aside_.thing != kSoloNobody) {
        left_.push_back({aside_.thing, v.now + 60});
        aside_.thing = kSoloNobody;
        aside_.kind = solo_mind::Errand::none;
      } else if (aims_.size() > 1) {
        tried_.push_back({aims_.back().thing, v.now + 60});
        aims_.resize(1);
      }
      return;
  }
}

// Hemmed in, so that no leg leads off from where he is: something that moves has left him there.
// When that lasts he pushes at it from all sides, stooped and upright, and hops; but never over an
// edge, for he may as well stand on a pillar.
void SoloPlayer::struggle(Now& now) const {
  const SoloView& v = now.v;
  const double lasts = v.now - shut_since_ - kStands;
  if (lasts < 0 || !v.me.ground) return;
  const auto beat = static_cast<int64_t>(lasts / kPushes);
  constexpr std::array<Vec3f, 4> kSides{{{1, 0, 0}, {0, 1, 0}, {-1, 0, 0}, {0, -1, 0}}};
  const auto side = static_cast<size_t>(beat % 4);
  now.keys.yaw = 90 * static_cast<float>(side);
  now.keys.low = beat % 8 >= 4;
  for (const float far : {kPushed, 2 * kPushed})
    if (!solo_floor(v, kSides[side], far)) return;
  now.keys.ahead = 1;
  now.keys.jump = !now.keys.low;
}

// While he does not know where to go he stands about, and that is no good where the floor itself
// hurts: back to where it last did not, and he thinks there.
void SoloPlayer::to_the_dry(Now& now) {
  const SoloView& v = now.v;
  solo_mind::Dry& d = dry_;
  if (v.me.health < my_health_ && !him_.clear) {
    d.pangs = v.now - d.pang < kDryFor ? d.pangs + 1 : 1;
    d.pang = v.now;
    d.since = -1;
  }
  if (v.now - d.pang > kDryFor && v.me.ground) {
    if (d.since >= 0 && v.now - d.since > kDryFor) {
      d.at = d.next;
      d.known = true;
      d.since = -1;
    }
    if (d.since < 0) {
      d.next = v.me.at;
      d.since = v.now;
    }
  }
  if (aside_.kind == solo_mind::Errand::dry) {
    if (v.now < aside_.until && !feet_.there()) return;
    aside_.kind = solo_mind::Errand::none;
    legs_.stale = true;
    d.pangs = 0;
    return;
  }
  if (aside_.kind != solo_mind::Errand::none || legs_.found || !d.known || d.pangs < 2 ||
      v.now - d.pang > kDryFor)
    return;
  aside_.kind = solo_mind::Errand::dry;
  aside_.thing = kSoloNobody;
  aside_.until = v.now + kDryMost;
  aside_.aim = {};
  aside_.aim.spot = d.at;
  aside_.aim.why = "where it does not hurt:";
  legs_.stale = true;
  legs_.again = 0;
}

void SoloPlayer::walk(Now& now) {
  const SoloView& v = now.v;
  const float s = now.s;
  SoloKeys& keys = now.keys;
  if (lifted(now)) {
    legs_.stale = true;
    held_.let_go();
    return;
  }
  const bool errand = aside_.kind != solo_mind::Errand::none;
  if (!errand && aims_.empty()) return;
  const SoloAim aim = errand ? aside_.aim : aims_.back();
  // The level has moved, or what he is after: his way may be another, or there may be one now.
  size_t moved = v.way.things.size();
  for (const WayThing& t : v.way.things)
    moved = moved * 31 + static_cast<size_t>(static_cast<uint32_t>(t.state * 7 + t.id));
  if (moved != moved_) {
    moved_ = moved;
    // A look over a large level is not had anew each time something stirs.
    const bool large = legs_.way.opened > habits_.looks_a_turn;
    if (!legs_.found) legs_.again = large ? std::min(legs_.again, kWaysMoved) : 0;
  }
  const SoloThing* t = v.find(aim.thing);
  if (legs_.goal.thing != aim.thing || legs_.goal.how != aim.how) legs_.stale = true;
  if (t != nullptr && !aim.here && length(t->middle() - legs_.goal.spot) > kGoalMoved &&
      v.now - legs_.asked > 1)
    legs_.stale = true;
  if (him_.clear && him_.id == aim.thing) legs_.in_vain.clear();
  if (feet_.lost() && !legs_.stale) {
    if (!legs_.waits) missed(v.now, v.me.at);
    legs_.stale = true;
  }
  const bool settled = v.me.ground || v.me.water || (!legs_.found && v.now - legs_.asked > 1);
  // What he asked of the ground is answered a little each turn.
  if (question_ != 0 && !legs_.found && !errand) {
    open_up(now, goal_of(v, aim));
    if (question_ == 0) return;
  }
  if ((legs_.stale || !legs_.found) && settled &&
      v.now - legs_.asked >= static_cast<double>(legs_.again)) {
    if (aside_.kind != solo_mind::Errand::cover && ask(now, aim, kWayNever, false)) {
      legs_.again = kWaysAgain;
      if (!errand) shut_since_ = -1;
      hemmed_in_ = false;
      question_ = 0;
    } else if (errand) {
      if (aside_.kind == solo_mind::Errand::prize) left_.push_back({aside_.thing, v.now + 30});
      aside_.kind = solo_mind::Errand::none;
      aside_.thing = kSoloNobody;
      legs_.stale = true;
    } else {
      legs_.again = std::clamp(legs_.again * 2, kWaysAgain, kWaysAgainMost);
      if (v.now >= settling_) open_up(now, goal_of(v, aim));
    }
  }
  if (!legs_.found) {
    held_.let_go();
    // Nowhere to go is no reason to drown.
    if (v.me.under) keys.jump = true;
    if (!errand && hemmed_in_ && shut_since_ >= 0) struggle(now);
    return;
  }
  const WaySelf self{v.me.at, v.me.velocity, v.me.ground, v.me.water};
  static_cast<WayKeys&>(keys) = feet_.step(self, s);
  if (!v.me.ground && feet_.next() < legs_.way.steps.size() &&
      legs_.way.steps[feet_.next()].gait == WayGait::leap) {
    leapt_ = legs_.way.steps[feet_.next()].at;
    has_leapt_ = true;
  }
  if (feet_.there()) {
    held_.let_go();
    at_the_end(now, aim);
    return;
  }
  legs_.waits = opens_ahead(now);
  held_up(now, legs_.waits);
}

// His view turned toward where he looks, and his keys to the view he then has.
void SoloPlayer::look(Now& now) {
  const SoloView& v = now.v;
  const float s = now.s;
  SoloKeys& keys = now.keys;
  const float walks = keys.yaw;
  const bool taken = eyes_.taken && !climbs();
  const float yaw = taken ? eyes_.yaw : keys.yaw, pitch = taken ? eyes_.pitch : keys.pitch;
  const float most = habits_.turn * s;
  const float off = solo_turned(yaw - v.me.yaw);
  keys.yaw = solo_turned(v.me.yaw + std::clamp(off, -most, most));
  keys.pitch = v.me.pitch + std::clamp(pitch - v.me.pitch, -most, most);
  const float rest =
      std::max(std::fabs(solo_turned(yaw - keys.yaw)), std::fabs(pitch - keys.pitch));
  if (taken && rest <= eyes_.near) {
    keys.fire = eyes_.fires;
    keys.use = eyes_.uses && !used_;
  }
  used_ = keys.use;
  const float turned = (walks - keys.yaw) * (3.14159265f / 180);
  const float a = keys.ahead, r = keys.side;
  const auto cs = static_cast<float>(core::libm::cos(static_cast<double>(turned)));
  const auto sn = static_cast<float>(core::libm::sin(static_cast<double>(turned)));
  keys.ahead = std::clamp(a * cs + r * sn, -1.f, 1.f);
  keys.side = std::clamp(r * cs - a * sn, -1.f, 1.f);
}

// A way out he does not mean is a place he keeps out of: to walk through it ends the level there.
void SoloPlayer::keep_in(SoloView& v, SoloGround& g) const {
  const SoloStep* s = doing();
  const auto meant = [&](const SoloThing& t) {
    return s != nullptr && (s->what == SoloDo::leave ? s->who.empty() || s->means(t) : s->means(t));
  };
  const auto shut = [&](const SoloThing& t) {
    return t.kind == SoloKind::exit && t.here() && t.work == SoloWork::touch && !meant(t);
  };
  g.zones.assign(v.way.zones.begin(), v.way.zones.end());
  g.things.assign(v.way.things.begin(), v.way.things.end());
  for (const SoloThing& t : v.things) {
    if (!shut(t)) continue;
    g.zones.push_back({t.lo, t.hi, kWayNever, t.id, WayZoneKind::risk});
    g.things.push_back({t.id, t.lo, t.hi, 1});
  }
  v.way.zones = g.zones;
  v.way.things = g.things;
}

SoloKeys SoloPlayer::turn(const SoloView& told, SoloGround& ground, float seconds,
                          ge::ai::Why* why) {
  SoloView v = told;
  SoloKeys keys;
  keys.yaw = v.me.yaw;
  keys.pitch = v.me.pitch;
  if (v.me.dead || v.me.held || v.now < wait_until_) {
    held_.let_go();
    legs_.stale = true;
    him_.since = him_.hurt = him_.any_hurt = v.now;
    my_health_ = v.me.health;
    return keys;
  }
  if (!started_) {
    started_ = true;
    at_.began = v.now;
    my_health_ = v.me.health;
  }
  eyes_.taken = eyes_.fires = eyes_.uses = false;
  const size_t step = step_;
  const int32_t after = aims_.empty() ? kSoloNobody : aims_.back().thing;
  const auto gone = [&](const solo_mind::Noted& n) { return n.until < v.now; };
  std::erase_if(tried_, gone);
  std::erase_if(left_, gone);
  std::erase_if(misses_, [&](const solo_mind::Miss& m) { return m.until < v.now; });
  if (!v.me.under)
    dived_ = -1;
  else if (dived_ < 0)
    dived_ = v.now;
  Now now{v, ground, seconds, keys};
  settle_steps(v);
  keep_in(v, ground);
  pick_foe(v, static_cast<double>(seconds));
  settle_aims(now);
  const bool rides = carried(v);
  if (!rides) {
    hide(now);
    pick_prize(now);
    to_the_dry(now);
  }
  if (stands_ || rides)
    held_.let_go();
  else
    walk(now);
  fight(now);
  load(now);
  look(now);
  my_health_ = v.me.health;
  if (why != nullptr && !aims_.empty() && (step != step_ || after != aims_.back().thing)) {
    why->decide("solo.aim");
    why->fact("step", static_cast<double>(step_));
    why->fact("thing", aims_.back().thing);
    why->fact("aims", static_cast<double>(aims_.size()));
    why->choose(doing() != nullptr ? solo_do_name(doing()->what) : "over", aims_.back().why);
  }
  return keys;
}

std::string SoloPlayer::words(const SoloView& v) const {
  std::string out = "step " + std::to_string(step_ + 1);
  if (const SoloStep* s = doing()) out += std::string(" ") + solo_do_name(s->what) + " " + s->who;
  char line[96];
  std::snprintf(line, sizeof line, ", at %.0f %.0f %.0f, health %.0f",
                static_cast<double>(v.me.at.x), static_cast<double>(v.me.at.y),
                static_cast<double>(v.me.at.z), static_cast<double>(v.me.health));
  out += line;
  if (!v.me.ground) out += v.me.water ? ", swims" : ", in the air";
  const auto tell = [&](const char* what, int32_t id) {
    const SoloThing* t = v.find(id);
    if (t == nullptr) return;
    out += std::string(", ") + what + " " + std::string(t->sort) + " " + std::to_string(id);
    if (!t->name.empty()) out += " (" + std::string(t->name) + ")";
  };
  for (const SoloAim& a : aims_) {
    tell(a.why, a.thing);
  }
  tell("on an errand to", aside_.thing);
  tell("against", him_.id);
  if (const SoloThing* foe = v.find(him_.id)) {
    std::snprintf(line, sizeof line, " %.0f away with %.0f left%s",
                  static_cast<double>(length(foe->middle() - v.me.at)),
                  static_cast<double>(foe->health), stands_ ? ", stands" : "");
    out += line;
  }
  if (!legs_.found) return out + ", no way";
  if (feet_.next() < legs_.way.steps.size()) {
    const WayPace& p = legs_.way.steps[feet_.next()];
    std::snprintf(line, sizeof line, ", %s to %.0f %.0f %.0f", way_gait_name(p.gait),
                  static_cast<double>(p.at.x), static_cast<double>(p.at.y),
                  static_cast<double>(p.at.z));
    out += line;
  }
  return out;
}

}  // namespace ge::shooterbots
