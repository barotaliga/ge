// WHAT A LENT WEAPON'S SHOT DOES, ONE CODE FOR EVERY RULES THAT FIRE IT: the row of a weapon that a
// game hands over at run time (classic/lent_things.hpp's `LentArm`) or one of our own, fired by its
// kind (`LentShot`): a blade's cut, rounds spread about the aim and gathered into one blow a body,
// a grenade's or a rocket's throw, an arc that lets go under water, a stream of fire. Quake's
// rules, Quake II's and Quake III Arena's each hand in a HOST, which answers for its world; nothing
// of a shot is written again beside a game.
//
// A host is a struct with (`Vec` its vector of floats x, y, z with + and * float, `Met` its own
// record of what a line met):
//   Met line(Vec from, Vec to);    a shot's line, the shooter left out
//   bool clear(const Met&);        it met nothing that takes a mark
//   int body(const Met&);          what it met that a blow harms (any number not below 0), else -1
//   Vec end(const Met&);           where it stopped
//   float crandom();               a draw in -1..1 from the rules' stream
//   void lands(LentShot, const Met&, bool harmed);   its mark: blood, or what it does to a wall
//   void blow(LentShot, int body, const Met& last, Vec dir, float points);
//   void bolt(Vec from, Vec to);   the arc drawn
//   void swings(float after);      a blade: `lent_cut` is due so many seconds from now
//   void throws(LentShot, const LentThrow<Vec>&);    a missile leaves
//   void burns();                  the fire's nozzle is open for this shot (server/lent_fire.hpp)
//   bool wet();                    the shooter stands in water to the waist, where an arc lets go
//   bool under();                  his head is under, where no fire burns
//   int empties();                 takes all he still carries for it, and says how much that was
//   void discharge(float points);  a blast of `points` round him, he in it
// Points are the row's; the host multiplies them (the quad), scores them and takes the armour.
//
// ge:summary A lent weapon's shot as one code over a host: cut, rounds, throw, arc, discharge, fire
// ge:keywords lent_shoot lent_cut lent_rounds lent_arc lent_throw lent-shot lent-arm one-path remix
// ge:keywords host cr_items own-weapons discharge blast-reach grenade-rise
// ge:skill shooter classic
// ge:test tests/shooters_edge_lent_shots_test.cpp
#pragma once

#include "shooters_edge/classic/lent_things.hpp"
#include "shooters_edge/classic/shot_axes.hpp"

namespace ge::classic {

// A blast reaches so much farther than the points at its middle, units.
inline constexpr float kLentBlastOver = 40;
constexpr float lent_blast_reach(float splash) { return splash > 0 ? splash + kLentBlastOver : 0; }

template <class Vec>
struct LentThrow {
  Vec velocity{};
  float life_s = 0;
  float hit = 0;    // to whom it strikes, beside its blast
  float blast = 0;  // at the blast's middle
  float reach = 0;  // the blast's
  bool falls = false;
};

// A grenade is thrown along the aim and up; a rocket flies straight.
template <class Vec>
constexpr LentThrow<Vec> lent_throw(const LentArm& a, Vec way) {
  const bool falls = a.shot == LentShot::grenade;
  LentThrow<Vec> t;
  t.velocity = way * a.speed;
  if (falls) t.velocity.z += a.rise;
  t.life_s = a.life_s;
  t.hit = a.damage;
  t.blast = a.splash;
  t.reach = lent_blast_reach(a.splash);
  t.falls = falls;
  return t;
}

// The blade's cut along the view as it is when the swing lands.
template <class Host, class Vec>
void lent_cut(Host& h, const LentArm& a, Vec from, const ShotAxes<Vec>& aim) {
  const auto met = h.line(from, from + aim.forward * a.reach);
  if (h.clear(met)) return;
  const int body = h.body(met);
  h.lands(LentShot::blade, met, body >= 0);
  if (body >= 0) h.blow(LentShot::blade, body, met, aim.forward, a.damage);
}

// The rounds of one shot: each marks where it lands, and those that meet one body are one blow to
// it, dealt once every round has flown.
template <class Host, class Vec>
void lent_rounds(Host& h, const LentArm& a, Vec from, const ShotAxes<Vec>& aim) {
  constexpr int kAtOnce = 8;  // bodies one shot is gathered on; past them the first is dealt early
  struct Gathered {
    int body = -1;
    float points = 0;
    decltype(h.line(from, from)) last{};
  };
  Gathered on[kAtOnce];
  int bodies = 0;
  const auto deal = [&](const Gathered& g) {
    h.blow(LentShot::rounds, g.body, g.last, aim.forward, g.points);
  };
  for (int i = 0; i < a.count; i++) {
    const float aside = h.crandom() * a.spread;  // the draws in a fixed order
    const float over = h.crandom() * a.spread;
    const Vec way = aim.forward + aim.right * aside + aim.up * over;
    const auto met = h.line(from, from + way * a.reach);
    if (h.clear(met)) continue;
    const int body = h.body(met);
    h.lands(LentShot::rounds, met, body >= 0);
    if (body < 0) continue;
    int k = 0;
    while (k < bodies && on[k].body != body) k++;
    if (k == kAtOnce) {
      deal(on[0]);
      for (int n = 1; n < kAtOnce; n++) on[n - 1] = on[n];
      k = --bodies;
    }
    if (k == bodies) on[bodies++] = {body, 0, met};
    on[k].points += a.damage;
    on[k].last = met;
  }
  for (int k = 0; k < bodies; k++) deal(on[k]);
}

// The arc: a touch to what it meets first. Under water one that has a splash lets go of every cell
// at once round its holder, this shot's among them.
template <class Host, class Vec>
void lent_arc(Host& h, const LentArm& a, Vec from, const ShotAxes<Vec>& aim) {
  if (a.splash > 0 && h.wet()) {
    h.discharge(a.splash * static_cast<float>(h.empties() + a.cost));
    return;
  }
  const auto met = h.line(from, from + aim.forward * a.reach);
  h.bolt(from, h.end(met));
  if (h.clear(met)) return;
  const int body = h.body(met);
  h.lands(LentShot::arc, met, body >= 0);
  if (body >= 0) h.blow(LentShot::arc, body, met, aim.forward, a.damage);
}

// One shot of `a` from `from`, its ammunition already spent.
template <class Host, class Vec>
void lent_shoot(Host& h, const LentArm& a, Vec from, const ShotAxes<Vec>& aim) {
  switch (a.shot) {
    case LentShot::blade:
      if (a.life_s > 0)
        h.swings(a.life_s);
      else
        lent_cut(h, a, from, aim);
      return;
    case LentShot::rounds:
      return lent_rounds(h, a, from, aim);
    case LentShot::grenade:
    case LentShot::rocket:
      return h.throws(a.shot, lent_throw(a, aim.forward));
    case LentShot::arc:
      return lent_arc(h, a, from, aim);
    case LentShot::flame:
      if (!h.under()) h.burns();
      return;
  }
}

}  // namespace ge::classic
