// The solo player against his foes (solo_player.hpp).
//
// ge:summary The solo player's fighting: whom, with what gun, where he aims, how he moves, hiding
// ge:keywords solo fight foe gun choice lead lob aim strafe back-off hide cover reload let-be
// ge:skill shooterbots bots
// ge:test tests/shooterbots_solo_player_test.cpp
#include <algorithm>
#include <cmath>
#include <vector>

#include "core/libm/libm.hpp"
#include "shooterbots/solo_player.hpp"
#include "shooterbots/solo_sense.hpp"

namespace ge::shooterbots {

namespace {

constexpr double kLooksRound = 0.12;           // s, between two looks at who is in sight
constexpr float kFaithful = 0.7f;              // the one he fights counts as so much nearer
constexpr double kSide = 0.65;                 // s, one way before the other
constexpr float kStep = 40;                    // units of floor a side step asks for
constexpr float kBlade = 60;                   // units a blade reaches
constexpr float kOwnBlast = 130;               // units, nearer than which his own blast reaches him
constexpr float kSpread = 11;                  // half of what he aims at, units
constexpr double kHides = 3, kHidesAgain = 5;  // s
constexpr double kHidesSoon = 1;               // s, when the barrels whirl already
constexpr float kTooHot = 0.9f, kCool = 0.6f;  // of the heat a gun stops at
constexpr float kTough = 500;                  // health: one worth going up to with a gun that
constexpr float kUpTo = 180;                   // scatters, so near, units
constexpr double kFillsAfter = 3;              // s of quiet, before he sees to his other guns
constexpr double kFillsFor = 6, kFillsNot = 60;  // s, one has to be loaded; one that was not
constexpr float kFillsAt = 500;                  // units: the range he reckons their worth for
// A foe a step names is let be for so long: he has to come back to him anyway.
constexpr double kPausesFor = 3;    // s
constexpr double kPeace = 8;        // s, one let be has before a hit makes him a foe again
constexpr float kRoomAway = 160;    // units of floor that are as good as any
constexpr float kArmsLength = 140;  // units, kept from any foe: they all strike at who is near
constexpr float kBlasts = 350;      // units, for a foe only a blast puts down
constexpr float kNoticed = 200;     // units, in the calm mood

// The point of him that shows: his middle, or his head over what hides the rest.
bool shows(const SoloView& v, const SoloThing& t, Vec3f& at) {
  at = t.mark;
  if (v.clear(at, t.id)) return true;
  at = {(t.lo.x + t.hi.x) * 0.5f, (t.lo.y + t.hi.y) * 0.5f, t.hi.z - 6};
  return v.clear(at, t.id);
}

// Its magazine wants filling, and he has what goes in.
bool runs_low(const SoloGun& g) {
  return g.magazine > 0 && g.in_it >= 0 && g.shots > g.in_it && g.in_it < g.magazine * 0.6f;
}

// Its shots spread, so that most of them miss from afar.
bool scatters(const SoloGun& g) {
  return g.row->curve == WeaponCurve::double_ || g.row->curve == WeaponCurve::heavy;
}

}  // namespace

void SoloPlayer::pick_foe(const SoloView& v, double passed) {
  const bool hurt = v.me.health < my_health_;
  if (hurt) {
    // Whoever did it is his affair again, after a while.
    std::erase_if(left_, [&](const solo_mind::Noted& n) {
      const SoloThing* t = v.find(n.thing);
      return t != nullptr && t->kind == SoloKind::foe &&
             n.until - static_cast<double>(habits_.let_be) + kPeace < v.now;
    });
  }
  Vec3f at;
  const SoloThing* foe = v.find(him_.id);
  // One that only a blast puts down is run from by who has none, and passed by where he can be.
  const bool blasts =
      std::ranges::any_of(v.guns, [](const SoloGun& g) { return g.row->blast && g.shots >= 1; });
  const auto counts = [&](const SoloThing& t) {
    if (t.kind != SoloKind::foe || !t.here() || t.health <= 0) return false;
    const float far = length(t.middle() - v.me.at);
    if (far > habits_.sees) return false;
    const bool meant = !aims_.empty() && aims_.back().thing == t.id;
    // Let be he may be, but not standing in the way.
    if (((far > kArmsLength && noted(left_, t.id, v.now)) ||
         (t.blast_only && (!blasts || far > kBlasts))) &&
        !meant)
      return false;
    return mood_ != SoloMood::calm || t.awake || far < kNoticed || meant;
  };
  if (foe != nullptr && !counts(*foe)) foe = nullptr;
  if (v.now - looked_ >= kLooksRound || v.now < looked_) {
    looked_ = v.now;
    const SoloThing* best = nullptr;
    float nearest = 0;
    for (const SoloThing& t : v.things) {
      if (!counts(t)) continue;
      const float far = length(t.middle() - v.me.at) * (t.id == him_.id ? kFaithful : 1);
      if (best != nullptr && far >= nearest) continue;
      if (!shows(v, t, at)) continue;
      best = &t;
      nearest = far;
    }
    if (best != nullptr) foe = best;
  }
  if (foe == nullptr) {
    him_.id = kSoloNobody;
    him_.clear = stands_ = false;
    return;
  }
  if (foe->id != him_.id) {
    him_.id = foe->id;
    him_.since = him_.hurt = v.now;
    him_.health = him_.whole = foe->health;
  }
  him_.clear = shows(v, *foe, at);
  // Out of sight for a blink the clocks of a fight in vain stand still; for longer they begin anew.
  // The second of them runs whoever he shoots at, for two in turn would each set the first back.
  const double blink = v.now - him_.seen;
  if (foe->health < him_.health || blink > static_cast<double>(habits_.blinks) || blink < 0)
    him_.hurt = him_.any_hurt = v.now;
  else if (!him_.clear) {
    him_.hurt = std::min(v.now, him_.hurt + passed);
    him_.any_hurt = std::min(v.now, him_.any_hurt + passed);
  }
  if (him_.clear) him_.seen = v.now;
  him_.health = foe->health;
  if (v.now - him_.hurt > static_cast<double>(habits_.unhurt) ||
      v.now - him_.any_hurt > 2 * static_cast<double>(habits_.unhurt)) {
    him_.any_hurt = v.now;
    const bool named = !aims_.empty() && aims_[0].thing == him_.id;
    left_.push_back({him_.id, v.now + (named ? kPausesFor : static_cast<double>(habits_.let_be))});
    if (aims_.size() > 1 && aims_.back().thing == him_.id) aims_.resize(1);
    him_.id = kSoloNobody;
    him_.clear = false;
  }
  const float far = length(foe->middle() - v.me.at);
  const SoloThing* on = v.find(v.me.on);
  const bool carried = on != nullptr && on->kind == SoloKind::lift;
  const bool was = stands_;
  stands_ = him_.clear && mood_ != SoloMood::rush && far < habits_.stands_for && !climbs() &&
            !carried && v.me.ground && aside_.kind != solo_mind::Errand::cover &&
            (aside_.kind != solo_mind::Errand::prize || v.me.health > v.me.most_health * 0.4f);
  if (was && !stands_) legs_.stale = true;
}

// The gun worth most at that range that has a shot in it; none but a blade: null.
const SoloGun* SoloPlayer::best_gun(const SoloView& v, float far, bool blast) const {
  const SoloGun* best = nullptr;
  double most = 0;
  for (const SoloGun& g : v.guns) {
    if (g.shots < 1 || g.row->curve == WeaponCurve::blade || g.row->curve == WeaponCurve::kept)
      continue;
    if (g.row->blast && !blast && far < kOwnBlast) continue;  // it would have him too
    double worth = weapon_score(*g.row, far, true);
    // Under water a beam kills him who fires it.
    if (g.row->curve == WeaponCurve::beam && v.me.water) continue;
    if (blast) worth *= g.row->blast ? 4 : 0.2;
    if (g.in_it == 0) worth *= 0.5;             // it wants loading first
    if (g.row->bit == v.me.gun) worth *= 1.15;  // the one in hand needs no change
    if (g.shots < 6 && g.row->blast && !blast && him_.health < 80) worth *= 0.5;
    if (worth <= most) continue;
    most = worth;
    best = &g;
  }
  return best;
}

// His legs while he fights.
void SoloPlayer::legs(Now& now, const SoloThing& foe, float far) {
  const SoloView& v = now.v;
  SoloKeys& keys = now.keys;
  Vec3f to = foe.middle() - v.me.at;
  to.z = 0;
  if (normalize(to) == 0) return;
  float unused = 0;
  aim_angles({}, to, keys.yaw, unused);
  const Vec3f right{to.y, -to.x, 0};
  // A step that puts a corner between them ends the fight and begins it anew at the next.
  const auto in_sight = [&](Vec3f by) {
    const int32_t met = v.meets(v.ctx, v.me.eye() + by, foe.middle());
    return met == kSoloNobody || met == foe.id;
  };
  if (far < std::max(foe.keep_off, kArmsLength)) {
    // Where there is most floor, away from him sooner than past him, and on as he went.
    float best = 0;
    Vec3f go;
    for (int i = 0; i < 8; i++) {
      const float turned = static_cast<float>(i) * 0.785398f;
      const Vec3f way = to * -static_cast<float>(core::libm::cos(static_cast<double>(turned))) +
                        right * static_cast<float>(core::libm::sin(static_cast<double>(turned)));
      float room = 0;
      while (room < kRoomAway && solo_floor(v, way, room + kStep)) room += kStep;
      if (room == 0 || !in_sight(way * kStep)) continue;
      const float toward = dot(way, to);
      const float passes = toward > 0 ? far * root_of(1 - std::min(toward * toward, 1.f)) : far;
      const float worth = 1 + room / kRoomAway - 0.6f * toward + 0.3f * dot(way, away_) -
                          (passes < kBlade ? 0.8f : 0.f);
      if (worth <= best) continue;
      best = worth;
      go = way;
    }
    away_ = go;
    keys.ahead = dot(go, to);
    keys.side = dot(go, right);
    return;
  }
  away_ = {};
  // Up to a very tough one with a gun that scatters, as far as there is floor.
  for (const SoloGun& g : v.guns)
    if (g.row->bit == v.me.gun && scatters(g) && him_.whole >= kTough && foe.keep_off <= 0 &&
        far > kUpTo && solo_floor(v, to, kStep) && in_sight(to * kStep))
      keys.ahead = 1;
  // Each load he sidesteps to another beat.
  const double beat = static_cast<double>(salt_) * 0.7548776662466927;
  const double side_s = kSide * (salt_ == 0 ? 1 : 0.8 + 0.4 * (beat - std::floor(beat)));
  const auto turn = static_cast<int64_t>((v.now - him_.since) / side_s) + salt_;
  const float side = (turn & 1) != 0 ? 1.f : -1.f;
  for (const float s : {side, -side}) {
    if (!solo_floor(v, right * s, kStep) || !in_sight(right * s * kStep)) continue;
    keys.side = s;
    return;
  }
}

void SoloPlayer::fight(Now& now) {
  const SoloView& v = now.v;
  SoloKeys& keys = now.keys;
  const SoloThing* foe = him_.clear ? v.find(him_.id) : nullptr;
  if (foe == nullptr || climbs()) return;
  if (eyes_.fires && !stands_) return;  // he is at a wall or a lever
  const float far = length(foe->middle() - v.me.at);
  Vec3f at;
  shows(v, *foe, at);
  const SoloGun* g = best_gun(v, far, foe->blast_only);
  if (stands_) legs(now, *foe, far);
  if (g == nullptr) {
    // With the blade: up to him.
    for (const SoloGun& b : v.guns)
      if (b.row->curve == WeaponCurve::blade) g = &b;
    if (stands_ && far > kBlade * 0.7f) {
      keys.ahead = 1;
      keys.side = 0;
    }
    if (g == nullptr) return;
  }
  keys.gun = g->row->number;
  if (g->row->shot_speed > 0) {
    const float flight = far / g->row->shot_speed;
    Vec3f lead = at + foe->velocity * std::min(flight, 1.2f);
    lead.z = at.z;
    if (g->row->curve == WeaponCurve::rocket && foe->keep_off > 0) lead.z = foe->lo.z + 8;
    if (v.clear(lead, foe->id)) at = lead;
  }
  look_at(v, at, 0);
  if (g->row->curve == WeaponCurve::lob && g->row->shot_speed > 0) {
    // Thrown the flatter of the two ways that come down on him.
    const float s2 = g->row->shot_speed * g->row->shot_speed, fall = v.body.gravity;
    const Vec3f off = at - v.me.eye();
    const float x = length(Vec3f{off.x, off.y, 0});
    const float root = s2 * s2 - fall * (fall * x * x + 2 * off.z * s2);
    if (x > 1 && root > 0)
      eyes_.pitch = -static_cast<float>(
          core::libm::atan(static_cast<double>((s2 - root_of(root)) / (fall * x))) * 57.29577951);
  }
  eyes_.near = std::max(
      1.5f, static_cast<float>(core::libm::atan(static_cast<double>(kSpread / std::max(far, 1.f))) *
                               57.29577951));
  const bool reaches = g->row->curve == WeaponCurve::blade ? solo_apart(v, foe->lo, foe->hi) < 40
                                                           : far < std::max(g->row->range, 1200.f);
  eyes_.uses = false;
  eyes_.fires = reaches && (v.me.gun == g->row->bit || v.me.gun == 0);
}

// Out of their sight for a moment, when there is a corner near.
void SoloPlayer::hide(Now& now) {
  const SoloView& v = now.v;
  SoloGround& g = now.g;
  const SoloGun* held = nullptr;
  for (const SoloGun& gun : v.guns)
    if (gun.row->bit == v.me.gun) held = &gun;
  const bool hiding = aside_.kind == solo_mind::Errand::cover;
  const bool hot = held != nullptr && held->heat > (hiding ? kCool : kTooHot);
  const bool empty =
      hot || v.me.loading || (held != nullptr && held->in_it == 0 && held->shots > 0);
  const SoloThing* foe = v.find(him_.id);
  const bool spun_up = foe != nullptr && him_.clear && foe->spun_up;
  const double again = spun_up ? kHidesSoon : kHidesAgain;
  if (hiding) {
    const bool found_out = feet_.there() && him_.clear;
    if (v.now < aside_.until && !found_out && (empty || v.now < aside_.until - kHides / 2)) return;
    aside_.kind = solo_mind::Errand::none;
    legs_.stale = true;
    hid_ = v.now;
    return;
  }
  const bool low = v.me.health < v.me.most_health * habits_.hides_under;
  if (!him_.clear || (!low && !empty && !spun_up) || v.now < hid_ + again || v.now < hide_again_ ||
      aside_.kind != solo_mind::Errand::none)
    return;
  if (!v.me.ground || climbs()) return;
  hide_again_ = v.now + 1;
  std::vector<Vec3f> eyes;
  for (const SoloThing& t : v.things) {
    Vec3f at;
    if (t.kind == SoloKind::foe && t.here() && t.health > 0 &&
        length(t.middle() - v.me.at) < habits_.sees && shows(v, t, at))
      eyes.push_back(at);
  }
  WayGoal goal;
  goal.aim = WayAim::hidden;
  goal.eyes = eyes;
  goal.most_s = 1.5f;
  g.asked++;
  const Way& way = g.search.find(v.way, v.me.at, goal, v.me.health);
  if (!way.found || way.steps.size() < 2) return;
  aside_.kind = solo_mind::Errand::cover;
  aside_.until = v.now + kHides;
  aside_.aim = {};
  aside_.aim.spot = way.steps.back().at;
  aside_.aim.why = "out of sight:";
  legs_.way = way;
  legs_.found = true;
  legs_.goal = aside_.aim;
  legs_.stale = false;
  legs_.asked = v.now;
  feet_.set(way, v.body);
  stands_ = false;
}

// Reloads, when neither he nor the trigger has other business.
void SoloPlayer::load(Now& now) {
  const SoloView& v = now.v;
  SoloKeys& keys = now.keys;
  if (v.me.loading || v.me.busy || keys.fire || eyes_.fires) return;
  for (const SoloGun& g : v.guns) {
    if (g.row->bit != v.me.gun || g.magazine <= 0 || g.in_it < 0) continue;
    const bool quiet = v.now - him_.seen > 1 || aside_.kind == solo_mind::Errand::cover;
    keys.reload = g.shots > g.in_it && (g.in_it == 0 || (quiet && runs_low(g)));
  }
  if (!keys.reload) fill_another(now);
}

// In a long quiet the guns he does not hold as well, the one he would want most first: a tough foe
// gives him no time for it.
void SoloPlayer::fill_another(Now& now) {
  const SoloView& v = now.v;
  std::erase_if(filling_.refused, [&](const solo_mind::Noted& n) { return n.until < v.now; });
  if (v.now - him_.seen < kFillsAfter || him_.clear || climbs() || v.me.under || eyes_.uses ||
      now.keys.gun != 0) {
    filling_.gun = 0;
    return;
  }
  const SoloGun* best = nullptr;
  double most = 0;
  for (const SoloGun& g : v.guns) {
    if (!runs_low(g) || noted(filling_.refused, g.row->bit, v.now)) continue;
    const double worth = weapon_score(*g.row, kFillsAt, true);
    if (worth <= most) continue;
    most = worth;
    best = &g;
  }
  if (best == nullptr) {
    filling_.gun = 0;
    return;
  }
  if (filling_.gun != best->row->bit) {
    filling_.gun = best->row->bit;
    filling_.until = v.now + kFillsFor;
  }
  // One that will not come to hand, or not load, is left.
  if (v.now > filling_.until)
    filling_.refused.push_back({filling_.gun, v.now + kFillsNot});
  else
    now.keys.gun = best->row->number;
}

}  // namespace ge::shooterbots
