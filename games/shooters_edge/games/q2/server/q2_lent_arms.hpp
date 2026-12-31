// THINGS ANOTHER GAME'S MODULE LENDS IN QUAKE II'S RULES (classic remix's `cr_items`, the `sv_wear`
// the rules wear; classic/lent_things.hpp): weapons, ammunition, armour and health whose numbers
// are known only at run time, in Quake II's places. As with our own (q2_own_arms.hpp) each keeps
// the row, the item, the key and the ammunition of what it stands for; what a shot does, how soon
// the next one comes and what an item gives are the lender's, the same as in every other game.
//
// - **The weapons** (`sq_lent_arm`): the blaster to the hyperblaster. The railgun, the BFG and the
//   hand grenade stay the game's, and so do the boxes of rockets and grenades.
// - **The hand's clock** (`SqLentArm::run`, `rounds`): the hand steps ten times a second, so a
//   weapon fires `rounds` times spread evenly over a fire run `run` steps long, round again while
//   the trigger is held. The run is on the frame alone, so whoever sees the frame knows the clock.
// - **The items** (`sq_lent_pick_up`): the armours onto one count at the share the last piece
//   taken has (a shard adds its own points); the health to its own limit; the mega the game's.
// - **A spawn** has the shotgun's place in hand and one box of its rounds.
// - **What it is drawn and heard as** (`SqLent::looks`): the first `told` renames are the server's
//   lists' (the items, the shots, the pickup sounds), told to every player; the rest, the weapons
//   in the hand, are for a window that has the lender's files.
//
// ge:summary Another game's lent weapons, armour, ammunition and health in Quake II's rules
// ge:keywords cr_items rtcw sv_wear lent-arms sq_lent sq_lent_arm sq_lent_pick_up lent-things q2
// ge:keywords remix-weapons fire-run hand-clock
// ge:skill shooter
// ge:test tests/shooters_edge_remix_q2_lent_arms_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/classic/lent_things.hpp"
#include "shooters_edge/classic/told_shot.hpp"
#include "shooters_edge/games/q2/defs/q2_item_table.hpp"
#include "shooters_edge/games/q2/defs/q2_weapon_table.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

namespace shooters_edge::server {

struct LentFire;
struct SqBody;
struct SqHand;
struct SqStep;
struct Q2Server;

struct SqLentArm {
  const ge::classic::LentArm* row = nullptr;  // null: the place is the game's own
  int run = 0;                                // steps of its fire run
  int rounds = 0;                             // shots over the run, evenly
  std::string fire, land;                     // its sounds (empty: none)
};

struct SqLent {
  std::string_view items;  // the lender's content profile id
  const ge::classic::LentThings* things = nullptr;
  std::array<SqLentArm, kSqWeaponCount> arms;
  std::array<int, kSqAmmoKinds> box{}, most{};             // 0: the game's own
  std::array<const ge::classic::LentArmour*, 4> armour{};  // by `SqArmour`'s value
  std::array<const ge::classic::LentHealth*, kSqItemCount> health{};
  std::vector<profiles::Look> looks;
  size_t told = 0;
  std::span<const profiles::Look> told_looks() const { return {looks.data(), told}; }
};

// What `wear`'s module lends these rules, in their places; null when it lends nothing or has no
// place here. Made once and kept.
const SqLent* sq_lent(std::string_view wear);

// The lent weapon in the place of weapon `w`; null for one that stays the game's.
inline const SqLentArm* sq_lent_arm(const SqLent* lent, int w) {
  if (lent == nullptr || w < 0 || w >= kSqWeaponCount) return nullptr;
  const SqLentArm& a = lent->arms[static_cast<size_t>(w)];
  return a.row != nullptr ? &a : nullptr;
}
// The name an end of lent weapon `w`'s shot is told by (classic/told_shot.hpp); empty: weapon `w`
// is the game's own, or its lender gives it no number, and the game's own effect stands.
std::string sq_lent_told(const SqLent* lent, int w, ge::classic::ShotEnd end);
// The shots of step `step` (from 0) of a fire run.
constexpr int sq_lent_shots(const SqLentArm& a, int step) {
  const auto before = [&a](int n) { return (n * a.rounds + a.run - 1) / a.run; };
  return before(step + 1) - before(step);
}
// The shots made as the hand's frame went from `before` to `now` in weapon `w`'s hand: a window's,
// which sees the frames alone.
int sq_lent_shots_seen(const SqLent& lent, int w, int before, int now);
// One step of a firing hand holding lent arm `a` (`sq_hand_step`'s firing half).
void sq_lent_step(const SqLentArm& a, SqHand& h, SqBody& body, bool attack, bool infinite,
                  SqStep& out);
// Whether shots of `row` are heard one by one (an arc and a fire roar on by themselves).
constexpr bool sq_lent_heard(const ge::classic::LentArm& row) {
  return row.shot != ge::classic::LentShot::arc && row.shot != ge::classic::LentShot::flame;
}

// A new body's kit: the carry limits, the shotgun's place and one box of its rounds.
void sq_lent_body(SqBody& body, const SqLent& lent);
// Item `item` taken by the lender's rule: true taken, false refused, nothing when none is lent.
std::optional<bool> sq_lent_pick_up(int item, SqBody& body, int count);
// The share of a blow the armour worn in `body` takes.
float sq_lent_share(const SqBody& body);

// The rules' side: the sounds listed as the map starts, a shot fired, and each frame's own (a
// blade's cut landing, the fire).
void lent_arms_precache(Q2Server& s);
void lent_fire(Q2Server& s, int slot, int shots);
void lent_arms_frame(Q2Server& s);

// A fire of `arm`'s a frame on, whoever throws it: `nozzle` where holder `holder`'s is and which
// way it points (false: he can hold none), `harm` a blow of it on `body` by `by`. A map entity's
// number among holders and bodies is its own from `kLentFireMonsters` on; a player's his slot.
inline constexpr int kLentFireMonsters = 1000;
struct LentFlames {
  std::function<bool(int32_t holder, ge::shooter::Vec3f& at, ge::shooter::Vec3f& way)> nozzle;
  std::function<void(int32_t body, int32_t by, int points)> harm;
};
void lent_flames(Q2Server& s, LentFire& fire, const ge::classic::LentArm& arm,
                 const LentFlames& how);

}  // namespace shooters_edge::server
