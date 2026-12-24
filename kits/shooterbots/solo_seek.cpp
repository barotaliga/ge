// What the solo player goes for (solo_player.hpp): the step, what must be done for it first, what
// lies about on the way.
//
// ge:summary The solo player's aims: what opens a shut way by the level's links; pickups worth it
// ge:keywords solo aims opener key lever relay counter target links stray untried pickup worth need
// ge:skill shooterbots bots
// ge:test tests/shooterbots_solo_player_test.cpp
#include <algorithm>
#include <cmath>

#include "shooterbots/solo_player.hpp"
#include "shooterbots/solo_sense.hpp"

namespace ge::shooterbots {

namespace {

constexpr int kDetours = 6;         // ways round what he can not open, looked for at once
constexpr size_t kStrays = 40000;   // places looked at for what he tries with nothing to go by
constexpr float kStrayedTo = 2000;  // units it counts as further off, each time he was there for it
constexpr size_t kHemmedIn = 6;     // places looked at, and there were no more
constexpr double kWallFor = 60;     // s
constexpr double kStraysAnew = 15;  // s, what he can not get to is tried again
constexpr size_t kDeepest = 12;     // aims for the sake of aims
constexpr double kLookRound = 0.4;  // s, between two looks for something to pick up
constexpr float kShotAt = 650;      // units, a foe with a gun so near,
constexpr float kDares = 220;       // and he goes for nothing further off than this
constexpr float kStoops = 0.6f;     // of his eyes' height, over a thing he takes
constexpr float kPlenty = 25;       // shots of a gun that are enough
constexpr float kGoesNear = 250, kGoesFar = 1600;  // units, for what he hardly, and sorely, needs
constexpr float kSpends = 2.5f, kSpendsMost = 14;  // s of way, the same

SoloAim aim_at(const SoloThing& t, const char* why) {
  SoloAim a;
  a.thing = t.id;
  a.spot = t.middle();
  a.why = why;
  const bool worked = t.kind == SoloKind::lever || t.kind == SoloKind::door ||
                      t.kind == SoloKind::wall || t.kind == SoloKind::zone;
  if (t.kind == SoloKind::foe)
    a.how = SoloAim::How::fight;
  else if (worked && t.work == SoloWork::hand)
    a.how = SoloAim::How::hand;
  else if (worked && t.work == SoloWork::shot)
    a.how = SoloAim::How::shot;
  else
    a.how = SoloAim::How::body;
  return a;
}

bool alive(const SoloThing& t) { return t.kind == SoloKind::foe && t.here() && t.health > 0; }

// He can set it going himself, now.
bool workable(const SoloThing& t) {
  // A key or a rune that sets something off when it is taken is as good as a switch.
  if (t.kind == SoloKind::prize) return t.state == SoloState::ready && !t.target.empty();
  return t.work != SoloWork::none && t.state == SoloState::ready &&
         (t.kind == SoloKind::lever || t.kind == SoloKind::zone || t.kind == SoloKind::wall ||
          t.kind == SoloKind::door);
}

}  // namespace

bool SoloPlayer::noted(const std::vector<solo_mind::Noted>& list, int32_t thing, double now) const {
  return std::ranges::any_of(
      list, [&](const solo_mind::Noted& n) { return n.thing == thing && n.until >= now; });
}

void SoloPlayer::got_on(int32_t thing) {
  if (std::ranges::find(got_, thing) != got_.end()) return;
  got_.push_back(thing);
  cut_off_.clear();
}

void SoloPlayer::push(const SoloThing& t, const char* why) {
  aims_.push_back(aim_at(t, why));
  legs_.stale = true;
  legs_.again = 0;
  legs_.pressed = 0;
}

// The step as the first aim, and those after it that are met or have no sense any more let go.
void SoloPlayer::settle_aims(Now& now) {
  const SoloView& v = now.v;
  const SoloStep* s = doing();
  if (s == nullptr) {
    aims_.clear();
    return;
  }
  SoloAim first;
  first.why = "for the step";
  const SoloThing* t = nullptr;
  if (s->what == SoloDo::clear) {
    // Whoever is left, the one he is at first.
    float nearest = 0;
    for (const SoloThing& f : v.things) {
      if (!alive(f)) continue;
      const float far = length(f.middle() - v.me.at) * (f.id == at_.thing ? 0.5f : 1.f) +
                        (noted(left_, f.id, v.now) ? 1e5f : 0.f);
      if (t != nullptr && far >= nearest) continue;
      t = &f;
      nearest = far;
    }
  } else if (s->what != SoloDo::stand) {
    t = step_thing(v);
  }
  if (t != nullptr) {
    first = aim_at(*t, "for the step");
    if (s->what == SoloDo::ride) {
      first.how = SoloAim::How::spot;
      first.spot = {(t->lo.x + t->hi.x) * 0.5f, (t->lo.y + t->hi.y) * 0.5f,
                    t->hi.z - v.body.mins.z};
      first.slack = std::max(16.f, std::min(t->hi.x - t->lo.x, t->hi.y - t->lo.y) * 0.3f);
    }
  } else {
    first.spot = s->has_spot && s->what != SoloDo::ride ? s->spot : v.me.at;
  }
  if (s->has_from) {
    first.spot = s->from;
    first.slack = 12;
    first.here = true;
  }
  if (aims_.empty()) {
    aims_.push_back(first);
    legs_.stale = true;
    legs_.again = 0;
  }
  aims_[0] = first;

  for (size_t i = 1; i < aims_.size(); i++) {
    const SoloThing* a = v.find(aims_[i].thing);
    const bool met = a == nullptr || a->state == SoloState::gone || a->state == SoloState::done ||
                     a->state == SoloState::going || (a->kind == SoloKind::foe && a->health <= 0) ||
                     (a->kind == SoloKind::zone && a->work == SoloWork::touch &&
                      solo_touches(v, a->lo, a->hi, 0));
    if (!met && a->state != SoloState::off) continue;
    if (met) {
      if (a != nullptr && a->kind != SoloKind::foe) {
        tried_.push_back({a->id, v.now + 30});
        worked_ = {a->id, v.now};
      }
      got_on(aims_[i].thing);
      settling_ = v.now + static_cast<double>(habits_.settles);
      walls_.clear();
    }
    aims_.resize(i == 1 || met ? 1 : i);
    legs_.stale = true;
    legs_.again = 0;
    shut_since_ = -1;
    break;
  }
  // What does nothing for him who comes without its key: the key first.
  const SoloThing* last = v.find(aims_.back().thing);
  if (last != nullptr && !last->needs.empty() && last->state == SoloState::ready &&
      last->kind != SoloKind::door && aims_.size() < kDeepest) {
    const SoloThing* o = opener(v, *last);
    if (o != nullptr && !noted(tried_, o->id, v.now)) push(*o, "has the key:");
  }
  if (t == nullptr) return;
  if (t->state != SoloState::off) {
    // It woke: what he was about for that has done its work, or need not be done.
    if (at_.sleeps >= 0 && aims_.size() > 1) {
      aims_.resize(1);
      legs_.stale = true;
      legs_.again = 0;
    }
    at_.sleeps = -1;
  } else if (aims_.size() == 1 && v.now >= settling_) {
    wake(now, *t);
  }
}

// A step about something that is asleep: whatever wakes it comes first. When the links name nothing
// new, or nothing at all, it may be a script that waits for a thing done or a foe dead, and he
// looks about for that, however near the sleeper he can stand.
void SoloPlayer::wake(Now& now, const SoloThing& sleeper) {
  const SoloView& v = now.v;
  const SoloThing* o = opener(v, sleeper);
  if (o != nullptr && !noted(tried_, o->id, v.now)) {
    push(*o, "wakes what the step wants:");
    return;
  }
  if (at_.sleeps < 0) at_.sleeps = v.now;
  if (v.now - at_.sleeps > static_cast<double>(habits_.strays_after) && stray(now)) return;
  if (o != nullptr) push(*o, "wakes what the step wants after all:");
}

// What he can do to have `shut` open, be there, or wake: the key it asks for; what has it for a
// target, or has for one what has (a relay, a counter); a foe it waits for the death of.
const SoloThing* SoloPlayer::opener(const SoloView& v, const SoloThing& shut) const {
  const SoloThing* best = nullptr;
  float nearest = 0;
  const auto offer = [&](const SoloThing& t) {
    if (std::ranges::any_of(aims_, [&](const SoloAim& a) { return a.thing == t.id; })) return;
    const float far = length(t.middle() - v.me.at) + (noted(tried_, t.id, v.now) ? 1e5f : 0.f);
    if (best != nullptr && far >= nearest) return;
    best = &t;
    nearest = far;
  };
  if (!shut.needs.empty()) {
    for (const SoloThing& t : v.things)
      if (t.kind == SoloKind::prize && t.name == shut.needs && t.state == SoloState::ready)
        offer(t);
    if (best != nullptr) return best;
    // It may lie where a foe drops it, or come out when something is worked.
    for (const SoloThing& t : v.things)
      if (t.name == shut.needs && t.state == SoloState::off && t.id != shut.id) return opener(v, t);
    return nullptr;
  }
  std::vector<std::string_view> names;
  if (!shut.name.empty()) names.push_back(shut.name);
  for (size_t i = 0; i < names.size(); i++) {
    for (const SoloThing& t : v.things) {
      if (t.state == SoloState::gone || (t.target != names[i] && t.also != names[i])) continue;
      const bool his = t.kind == SoloKind::foe ? alive(t) : workable(t);
      if (his) offer(t);
      // What only passes it on, and a zone that is set off from afar as well as walked into.
      if ((!his || t.kind == SoloKind::zone) && !t.name.empty() &&
          std::ranges::find(names, t.name) == names.end()) {
        names.push_back(t.name);
      }
    }
  }
  return best;
}

// What shuts him off, asked of the ground a little each turn: true when the answer is there.
bool SoloPlayer::ask_bars(Now& now, const WayGoal& goal, size_t& looks) {
  const SoloView& v = now.v;
  SoloGround& g = now.g;
  std::vector<int32_t> walls;
  for (const solo_mind::Noted& n : walls_)
    if (n.until >= v.now) walls.push_back(n.thing);
  const int32_t about = aims_.back().thing;
  if (question_ == 0 || g.question != question_ || g.about != about) {
    if (walls != g.walls) {
      g.walls = walls;
      g.let_through.clear();
    }
    g.asked++;
    g.about = about;
    if (++g.question == 0) g.question = 1;
    question_ = g.question;
    g.bars.begin(v.way, g.beyond, v.me.at, goal, v.me.health, walls);
  }
  const size_t before = g.bars.opened();
  if (!g.bars.work(v.way, looks)) {
    looks -= std::min(looks, g.bars.opened() - before);
    if (g.bars.opened() < habits_.looks_at_most) return false;
    g.bars.give_up();
  } else {
    looks -= std::min(looks, g.bars.bars().way.opened - before);
  }
  // Even with all that shuts let through there is nowhere to go from here.
  hemmed_in_ = !g.bars.bars().reached && g.bars.bars().way.opened < kHemmedIn;
  question_ = 0;
  return true;
}

// No way to what he is after: the first thing that shuts him off, with what he can do about it. A
// thing he can do nothing about (nothing works it, or what does lies behind it, or was tried) is a
// wall to him for a while, and he looks for another way round.
void SoloPlayer::open_up(Now& now, const WayGoal& goal) {
  const SoloView& v = now.v;
  SoloGround& g = now.g;
  bool nowhere = false;  // nothing he could open leads there
  if (question_ == 0) {
    detours_ = 0;
    if (shut_since_ < 0) shut_since_ = v.now;
  }
  if (aims_.size() < kDeepest) {
    const SoloThing* spare = nullptr;  // tried a while ago, and the best there is
    size_t looks = habits_.looks_a_turn;
    for (; detours_ < kDetours; detours_++) {
      if (!ask_bars(now, goal, looks)) return;
      const WayBars& bars = g.bars.bars();
      nowhere = !bars.reached;
      const SoloThing* first = nullptr;
      const size_t before = walls_.size();
      for (const int32_t id : bars.things) {
        const SoloThing* shut = v.find(id);
        const SoloThing* o = shut != nullptr ? opener(v, *shut) : nullptr;
        if (o != nullptr && !noted(tried_, o->id, v.now)) {
          if (first == nullptr) first = o;
          continue;
        }
        if (o != nullptr && spare == nullptr) spare = o;
        walls_.push_back({id, v.now + kWallFor});
      }
      if (walls_.size() != before) continue;
      if (first == nullptr) break;
      shut_since_ = -1;
      push(*first, "to open the way:");
      return;
    }
    if (spare != nullptr) {
      shut_since_ = -1;
      push(*spare, "to open the way after all:");
      return;
    }
  }
  if (nowhere && aims_.size() == 1 && doing()->what == SoloDo::leave && !doing()->has_spot &&
      doing()->who.empty()) {
    // A way out that nothing leads to: another one, if there is one.
    tried_.push_back({at_.thing, v.now + kWallFor * 5});
    at_.thing = kSoloNobody;
    const SoloThing* other = step_thing(v);
    if (other != nullptr && !noted(tried_, other->id, v.now)) {
      legs_.stale = true;
      legs_.again = 0;
      return;
    }
  }
  if (!(nowhere && aims_.size() > 1) &&
      v.now - shut_since_ < static_cast<double>(habits_.strays_after))
    return;
  if (aims_.size() > 1) {
    // What he meant to do for it can not be got at either: from the step on again, that one left.
    tried_.push_back({aims_.back().thing, v.now + kWallFor});
    aims_.resize(1);
    legs_.stale = true;
    legs_.again = 0;
    return;
  }
  stray(now);
}

// Nothing says what helps: what he has not tried and can get to, the nearest first, then whoever
// lives.
bool SoloPlayer::stray(Now& now) {
  const SoloView& v = now.v;
  SoloGround& g = now.g;
  if (!v.me.ground && !v.me.water) return false;  // not from the air
  for (size_t opened = 0; opened < kStrays;) {
    const SoloThing* best = nullptr;
    float nearest = 0;
    for (const SoloThing& t : v.things) {
      const bool lever = workable(t) && !t.target.empty();
      if ((!lever && !alive(t)) || noted(tried_, t.id, v.now)) continue;
      if (std::ranges::find(cut_off_, t.id) != cut_off_.end()) continue;
      if (!lever && noted(left_, t.id, v.now)) continue;
      const auto times = std::ranges::count(strays_, t.id);
      const float far = length(t.middle() - v.me.at) + (lever ? 0.f : 1e4f) +
                        kStrayedTo * static_cast<float>(times);
      if (best != nullptr && far >= nearest) continue;
      best = &t;
      nearest = far;
    }
    if (best == nullptr) {
      // All of it again after a while: something may have moved since.
      if (v.now >= strayed_) {
        strayed_ = v.now + kStraysAnew;
        cut_off_.clear();
      }
      return false;
    }
    g.asked++;
    const Way& way = g.search.find(v.way, v.me.at, goal_of(v, aim_at(*best, "")), v.me.health);
    if (!way.found) {
      opened += way.opened + 1;
      cut_off_.push_back(best->id);
      continue;
    }
    strays_.push_back(best->id);
    push(*best,
         best->kind == SoloKind::foe ? "for levels count their dead:" : "to see what it does:");
    return true;
  }
  return false;
}

// How much he could use it: 0 not at all, 1 sorely.
float SoloPlayer::wants(const SoloView& v, const SoloThing& t) const {
  const SoloSelf& me = v.me;
  const auto gun_of = [&](int32_t bits) -> const SoloGun* {
    const SoloGun* least = nullptr;
    for (const SoloGun& g : v.guns)
      if ((g.row->bit & bits) != 0 && (least == nullptr || g.shots > least->shots)) least = &g;
    return least;
  };
  switch (t.give) {
    case SoloGive::health: {
      const float lost = 1 - me.health / me.most_health;
      return lost < 0.12f ? 0 : std::clamp(lost * 1.3f, 0.15f, 1.f);
    }
    case SoloGive::armour:
      return me.armour >= std::max(t.amount, me.most_armour) * 0.7f
                 ? 0
                 : 0.55f * (1 - me.armour / me.most_armour);
    case SoloGive::gun:
      if (gun_of(t.gun) == nullptr) return 0.9f;
      [[fallthrough]];
    case SoloGive::rounds: {
      const SoloGun* g = gun_of(t.gun);
      if (g == nullptr) return t.give == SoloGive::rounds ? 0.1f : 0.9f;
      return g->shots >= kPlenty ? 0 : 0.7f * (1 - g->shots / kPlenty);
    }
    case SoloGive::key:
      return 0;  // fetched when something asks for it: a trap often goes with it
    case SoloGive::other:
      return 0.25f;
    case SoloGive::nothing:
      break;
  }
  return 0;
}

// A prize that costs more than it gives: it lies in the sight of an awake shooter, or fetching it
// leaves one close by unwatched.
bool SoloPlayer::dear(const SoloView& v, const SoloThing& prize) const {
  const Vec3f there = prize.middle();
  if (length(there - v.me.at) < kDares * 0.5f) return false;  // a step or two
  const Vec3f taken = there + Vec3f{0, 0, v.me.eyes * kStoops};
  return std::ranges::any_of(v.things, [&](const SoloThing& f) {
    if (!alive(f) || !f.awake || f.keep_off > 0 || noted(left_, f.id, v.now)) return false;
    if (length(f.middle() - taken) > habits_.sees) return false;
    if (length(f.middle() - v.me.at) < kShotAt && length(there - v.me.at) > kDares &&
        v.clear(f.mark, f.id))
      return true;
    const int32_t met = v.meets(v.ctx, taken, f.mark);
    return met == kSoloNobody || met == f.id;
  });
}

void SoloPlayer::pick_prize(Now& now) {
  const SoloView& v = now.v;
  if (aside_.kind == solo_mind::Errand::cover) return;
  if (aside_.kind == solo_mind::Errand::prize) {
    const SoloThing* t = v.find(aside_.thing);
    const bool late = v.now > aside_.until;
    if (t != nullptr && t->state == SoloState::ready && !late && wants(v, *t) > 0) return;
    if (late) left_.push_back({aside_.thing, v.now + 120});
    if (t == nullptr || t->state != SoloState::ready) fetched_ = {aside_.thing, v.now};
    if (!late && (t == nullptr || t->give == SoloGive::key)) got_on(aside_.thing);
    aside_.kind = solo_mind::Errand::none;
    aside_.thing = kSoloNobody;
    legs_.stale = true;
  }
  const bool sore = v.me.health < v.me.most_health * 0.4f;
  if ((stands_ || mood_ == SoloMood::rush) && !sore) return;
  if (v.now < aside_.looked || climbs() || (!v.me.ground && !v.me.water)) return;
  aside_.looked = v.now + kLookRound;
  const SoloThing* best = nullptr;
  float need = 0, worst = 0;
  for (const SoloThing& t : v.things) {
    if (t.kind != SoloKind::prize || t.state != SoloState::ready || noted(left_, t.id, v.now))
      continue;
    const float n = wants(v, t);
    if (n <= 0 || (stands_ && t.give != SoloGive::health)) continue;
    const float far = length(t.middle() - v.me.at);
    if (far > kGoesNear + (kGoesFar - kGoesNear) * n * n) continue;
    if (best != nullptr && far / n >= worst) continue;
    if (dear(v, t)) continue;
    best = &t;
    need = n;
    worst = far / n;
  }
  if (best == nullptr) return;
  const SoloAim aim = aim_at(*best, "on an errand to");
  if (!ask(now, aim, kSpends + (kSpendsMost - kSpends) * need, true)) {
    left_.push_back({best->id, v.now + 25});
    return;
  }
  aside_.kind = solo_mind::Errand::prize;
  aside_.thing = best->id;
  aside_.aim = aim;
  aside_.until = v.now + 4 + 2 * legs_.way.seconds;
}

}  // namespace ge::shooterbots
