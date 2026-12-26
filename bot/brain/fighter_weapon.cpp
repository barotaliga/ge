// THE WEAPON FOR THE RANGE (fighter_parts.hpp): the best loaded one, asked for by its number.
//
// THE BEAM AND THE LAUNCHER, both carried and loaded: people fight a rival in sight with the beam
// in about half of the time at every range it reaches (26 recorded duels), and the launcher takes
// most of the rest. So the beam is the choice up to its reach, and past it the launcher; the
// launcher is still what a player has up when the beam is empty or he has not got it.
//
// ge:summary The fighter's weapon for the range: the best loaded, the beam within its reach
// ge:keywords choose_weapon weapon-choice beam launcher lightning range blast_ok rlback impulse
// ge:skill shooterbots bots
// ge:test tests/shooterbots_fighter_weapon_test.cpp
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

#include "ai/choose.hpp"
#include "ai/why.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/launcher_fire.hpp"
#include "shooterbots/bot_arsenal.hpp"

namespace ai = ge::ai;
namespace sb = ge::shooterbots;

namespace ge::shooterbots::fighter_parts {

namespace {

// (`rlback`) a weapon asked for lands within this (the launcher's refire and the raise), s
constexpr double kAskLands_s = 1.0;
// The beam is taken up for a foe nearer than this, and kept up to a little further, units.
constexpr float kBeamTaken = 520, kBeamHeld = 620;
// What it is worth there: over the launcher's best (`weapon_score`).
constexpr double kBeamWorth = 92;

// Where a swap takes time (`BotWeapon::raise_s`) the gun in hand is kept until another is the
// better one this much nearer and this much farther as well: a guard stepping to and fro across the
// range where two guns change places had him swap each time and hardly fire (bunk1: 208 swaps in
// nine minutes of fighting, half of them undone within 2.5 s).
constexpr float kKeptBand = 1.3f;
// And the swap is asked for once its last shot's reload is nearly over, s: it begins no sooner, and
// cannot be called back (a guard walked in from 340 units to 220 meanwhile, and the scatter gun was
// put away as he came into its range).
constexpr double kSwapAhead_s = 0.25;

// `w` a beam (one that lands as it is fired) and the foe within its reach.
bool beam_range(const Fighter& f, const Stats& st, const BotWeapon& w, float range) {
  return w.bit == f.arsenal->beam && w.shot_speed <= 0 &&
         range < (st.weapon == w.bit ? kBeamHeld : kBeamTaken);
}

}  // namespace

void choose_weapon(Fighter& f, const Stats& st, float range, double t, ai::Why* why, bool blast_ok,
                   bool now) {
  // The last shots for a button in reach (`Bot::foes_wait`): the gun for it, whatever foe
  // stands by (e4m8's pit: the axe kept up for a zombie, ten minutes at the button with 3 nails).
  const bool for_button = f.bot.foes_wait;
  if (for_button) range = 400;
  const BotWeapon* hand = weapon_row(*f.arsenal, st.weapon);
  const bool slow_hand = hand != nullptr && hand->raise_s > 0;
  if (slow_hand && !now && blast_ok && loaded(st, *hand) && f.ready_at - t > kSwapAhead_s) return;
  const auto score = [&](int32_t i) {
    const BotWeapon& w = f.arsenal->weapons[static_cast<size_t>(i)];
    if (!blast_ok && w.blast) return -1.0;
    // (`blastsafe`) a blast at an enemy this near would burst at its shooter
    if (w.blast &&
        range < (w.bit == f.arsenal->lob ? f.lob_room : f.blast_near) + blast_margin(f, st, w) &&
        f.features[sb::Feature::blastsafe])
      return spends(f, st, w) ? 1.0 : -1.0;
    if (f.foe_undead && !for_button && spends(f, st, w)) return undead_score(w);
    if (!f.range_fall && beam_range(f, st, w, range) && spends(f, st, w)) return kBeamWorth;
    if (!spends(f, st, w)) return -1.0;
    if (!slow_hand) return weapon_score(w, range, f.range_fall);
    const double nearer = weapon_score(w, range / kKeptBand, f.range_fall);
    const double farther = weapon_score(w, range * kKeptBand, f.range_fall);
    return w.bit == st.weapon ? std::fmax(nearer, farther) : std::fmin(nearer, farther);
  };
  const std::span<const BotWeapon> weapons = f.arsenal->weapons;
  const auto name = [&](int32_t i) { return weapons[static_cast<size_t>(i)].name; };
  int32_t w = ai::pick_best(static_cast<int32_t>(weapons.size()), score, why, "weapon", name,
                            "the best loaded at the range");
  // A trained net at the hands (net_pilot.hpp) names the weapon people fire with here: taken
  // when this bot may fire it (loaded, and a blast only while one is allowed).
  for (int32_t i = 0; f.net_slot > 0 && i < static_cast<int32_t>(weapons.size()); ++i)
    if (weapons[static_cast<size_t>(i)].number == f.net_slot && score(i) > 0) {
      w = i;
      if (why) why->choose(name(i), "the trained net's weapon here");
      break;
    }
  if (w >= 0) {
    const BotWeapon& best = weapons[static_cast<size_t>(w)];
    // (`rlback`) The launcher, best with him past the blast's reach: asked for at once, and a
    // lesser weapon asked for and not yet in hand (it lands when the launcher's refire is over)
    // asked back, unless the launcher was the last ask.
    const bool back = f.features[sb::Feature::rlback] && best.bit == f.arsenal->launcher &&
                      range >= f.blast_near && f.asked_weapon != best.number;
    const bool pending = back && best.bit == st.weapon && t - f.impulse_at < kAskLands_s;
    if ((best.bit != st.weapon || pending) && loaded(st, best) &&
        (now || back || t - f.impulse_at >= kImpulseGap_s)) {
      f.want_weapon = best.number;
      f.hid = false;
    }
  }
}

}  // namespace ge::shooterbots::fighter_parts
