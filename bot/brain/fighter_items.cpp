// WHAT AN ITEM IS WORTH AND WHICH ONE IS GONE FOR (fighter_parts.hpp): an item's worth to a
// player holding what he holds, what he holds once he has taken it, a door shut on it, the best
// item over the time to have it, the goal after it on a chain, a short goal on the way and a
// backpack near.
//
// ge:summary The fighter's items: worth, the best over the time to have it, chains, packs near
// ge:keywords fighter item-worth raw_value item_value heals after_taking best_item chain_after
// ge:keywords on_the_way pack_near door_shut item-goal heal-goal short-goal backpack
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_fight_test.cpp
#include <cmath>
#include <limits>

#include "ai/choose.hpp"
#include "ai/memory.hpp"
#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/foe_ledger.hpp"
#include "bot/brain/knowledge.hpp"
#include "bot/brain/map_plan.hpp"
#include "bot/brain/mind.hpp"
#include "bot/brain/nav_field.hpp"
#include "bot/brain/team.hpp"
#include "bot/brain/water.hpp"
#include "shooterbots/bot_arsenal.hpp"
#include "shooterbots/senses.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots::fighter_parts {

namespace {

namespace ai = ge::ai;

// The baseline mod's weapon bits (games/shooters_edge/rules/common_decl.hpp) and ammunition maxima
// (common_items.cpp).
constexpr double kFullBox = 15;  // health from which a box is worth its whole walk
constexpr float kAmmoMax = 100;
constexpr int32_t kItQuad = 4194304;   // the quad's IT_ bit
constexpr int32_t kItPent = 1048576;   // the shield's
constexpr double kTired = 0.2;         // its worth meanwhile, as a share
constexpr double kWait_s = 20;         // an item back within this is worth going to wait for
constexpr double kStandsAbout_s = 4;   // in a small match, a wait by its spot worth no less, s
constexpr double kArriveSpare_s = 3;   // (`arrive`) a timed key item met this early
constexpr double kCircuitShare = 0.5;  // (`circuit`) the next key item's score counted at this
constexpr double kCircuitWait_s = 40;  // (`circuit`) and only one back within this
constexpr double kHealWait_s = 3;      // but a retreat goes for health that is there
constexpr double kKeepGoal = 1.5;      // the goal's score is held up by this against the others
constexpr float kRun = 320;            // units/s, the run to an item
constexpr double kTold_s = 10;         // a point at an item is followed this long
// A hurt player does not walk back into a fight his side is losing: health within this of a danger
// spot (where he died, where a mate died, an area called lost, a call for help: mind.hpp) is worth
// this share while he heals, and health an enemy he knows of now stands nearer to than he does is
// worth half.
constexpr double kDangerMemory_s = 40;
constexpr float kDangerReach = 384;
constexpr double kDangerScale = 0.25;
constexpr double kEnemyNearScale = 0.5;
constexpr double kEnemyKnown_s = 3;  // an enemy seen or heard this lately is known of now
constexpr double kHotSpot_s = 60;    // two danger spots this lately near an item: no healing there
constexpr double kMegaHealBonus = 10;   // the mega's worth to a healer over the health it gives
constexpr double kBaseHeal = 1.4;       // health in the team's base is worth this more to a healer
constexpr double kLauncherWorth = 240;  // the launcher lacked: worth a long run
// The beam lacked, in a small match: worth as much as the launcher, there or about to come back.
constexpr double kBeamWorth = 240, kBeamComing = 120;
constexpr double kLobWorth = 80;           // (`lobtake`) the lob lacked, the launcher carried
constexpr float kRocketsLow = 25;          // a launcher with fewer rockets than this wants more
constexpr float kRocketsStock = 50;        // rockets stocked with no launcher yet, up to this
constexpr double kRocketsStockWorth = 15;  // and worth this from none
constexpr float kOnTheWayRise = 40;        // a short goal's floor within this of the player's
constexpr float kArmed = 1.35f;            // arms over a second shotgun's or a light gun's
constexpr double kArmingWorth = 100;   // (`arms_first`) a gun's worth by its arms to one with none
constexpr float kLightWorth = 50;      // a light one's, which only tides him over
constexpr double kUnarmedShare = 0.3;  // and anything else's share of its own
constexpr float kFeet = 24;            // a player's origin over the floor
constexpr float kBeside = 96;          // nearer than this, any way it lies
constexpr float kAhead = 0.34f;        // else the cosine off its motion, at least

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

sh::Vec3f at_of(const ai::Memory& m) {
  return {static_cast<float>(m.x), static_cast<float>(m.y), static_cast<float>(m.z)};
}

// What item `it` is worth to a player with `st` now (0: nothing).
double raw_value(const ItemSpot& it, const Stats& st) {
  const float worn = protection(st.armortype, st.armor);
  switch (it.kind) {
    case ItemKind::health:
      return st.health >= 100 ? 0 : std::fmin(it.amount, 100 - st.health);
    case ItemKind::mega:
      return st.health >= 250 ? 0 : 20 + 0.8 * (250 - st.health);
    case ItemKind::armor1:
      return std::fmax(0.f, protection(0.3f, 100) - worn);
    case ItemKind::armor2:
      return std::fmax(0.f, protection(0.6f, 150) - worn);
    case ItemKind::armor3:
      return std::fmax(0.f, protection(0.8f, 200) - worn) * 1.2;
    case ItemKind::quad:
      return (st.items & kItQuad) ? 0 : 150;
    case ItemKind::pent:
      return (st.items & kItPent) ? 0 : 130;
    case ItemKind::weapon: {
      if (st.items & it.weapon) return it.stays ? 0 : 4;  // one that stays gives its owner nothing
      // The launcher wins a team game (people take it 60 times in 20 min): worth a long run
      // while it is there, not a long wait while it is away.
      if (it.weapon == st.arsenal->launcher) return it.present ? kLauncherWorth : 120;
      const BotWeapon* w = weapon_row(*st.arsenal, it.weapon);
      return w ? w->worth : 30;
    }
    default:
      break;
  }
  // Ammunition: worth what it fills of a weapon carried that uses it.
  const BotArsenal& arsenal = *st.arsenal;
  int a = arsenal.item_ammo(it.kind);
  if (a < 0) a = 0;
  bool uses = false;
  for (const BotWeapon& w : arsenal.weapons) uses |= w.ammo == a && (st.items & w.bit) != 0;
  const float have = ammo_of(st, a);
  // Full is the game's own most a player carries where it is under kAmmoMax: a box at that is
  // left lying (Quake II's 50 slugs, grenades and rockets), so a bot that wanted it stood on it.
  const float most = a < kMaxAmmo && arsenal.ammo_max[a] > 0 ? arsenal.ammo_max[a] : kAmmoMax;
  // At the most he carries the game leaves it lying: nothing (a duellist with his rockets full
  // stood on the box by dm4's quad for as long as nothing better showed, up to 106 s).
  if (have >= most) return 0;
  const float full = std::fmin(kAmmoMax, most), stock = std::fmin(kRocketsStock, most);
  // Rockets are stocked for the launcher still to come, as people stock them: worth something to
  // a player who has neither launcher yet.
  if (a == arsenal.launcher_ammo && !uses)
    return have >= stock ? 1 : std::fmax(1.0, kRocketsStockWorth * (1 - have / kRocketsStock));
  if (!uses || have >= full) return 1;
  const double fill = 30.0 * (full - have) / full;
  // Rockets for a launcher in hand running dry are worth half the launcher: it is no use without.
  if (a == arsenal.launcher_ammo && (st.items & arsenal.launcher) != 0 && have < kRocketsLow)
    return std::fmax(fill, 0.5 * kLauncherWorth * (1.0 - have / kRocketsLow));
  return fill;
}

bool left_to_people(const Fighter& f, int32_t i) {
  return i >= 0 && static_cast<size_t>(i) < f.left_to_people.size() &&
         f.left_to_people[static_cast<size_t>(i)] != 0;
}

bool heals(const ItemSpot& it) {
  return it.kind == ItemKind::health || it.kind == ItemKind::mega || it.kind == ItemKind::armor1 ||
         it.kind == ItemKind::armor2 || it.kind == ItemKind::armor3;
}

// What the player holds once it has taken `it` (`chains`: the goal after it chosen as if taken).
Stats after_taking(Stats st, const ItemSpot& it) {
  switch (it.kind) {
    case ItemKind::health:
      if (st.health < 100) st.health = std::fmin(100.f, st.health + it.amount);
      break;
    case ItemKind::mega:
      st.health = std::fmin(250.f, st.health + 100);
      break;
    case ItemKind::armor1:
    case ItemKind::armor2:
    case ItemKind::armor3: {
      const float type = it.kind == ItemKind::armor1   ? 0.3f
                         : it.kind == ItemKind::armor2 ? 0.6f
                                                       : 0.8f;
      const float value = it.kind == ItemKind::armor1   ? 100.f
                          : it.kind == ItemKind::armor2 ? 150.f
                                                        : 200.f;
      if (protection(type, value) > protection(st.armortype, st.armor)) {
        st.armortype = type;
        st.armor = value;
      }
      break;
    }
    case ItemKind::quad:
      st.items |= kItQuad;
      break;
    case ItemKind::pent:
      st.items |= kItPent;
      break;
    case ItemKind::weapon:
      st.items |= it.weapon;
      break;
    default: {
      // Ammunition: the arsenal's index of it.
      const int a = st.arsenal->item_ammo ? st.arsenal->item_ammo(it.kind) : -1;
      if (a >= 0 && a < kMaxAmmo) st.ammo[a] += it.amount;
      break;
    }
  }
  return st;
}

// A gun's worth to a player who has none (`arms_first`): any good one will do, so the near one
// wins over the best one across the map; a light one is worth the few steps to it.
double arming_worth(const ItemSpot& it, const Stats& st) {
  const BotWeapon* w = weapon_row(*st.arsenal, it.weapon);
  if ((st.items & it.weapon) != 0) return it.stays ? 0 : 4;
  if (!w) return 4;
  if (w->arms < kArmed) return std::fmax(4.f, kLightWorth * (w->arms - 1) / (kArmed - 1));
  return kArmingWorth * w->arms;
}

// And what anything is worth to him: a box goes with the gun it feeds, not before it.
double arming_share(const ItemSpot& it, const Stats& st, double v) {
  if (it.kind == ItemKind::weapon) return arming_worth(it, st);
  if (heals(it) || it.kind == ItemKind::quad || it.kind == ItemKind::pent) return v * kUnarmedShare;
  const int a = st.arsenal->item_ammo(it.kind);
  for (const BotWeapon& w : st.arsenal->weapons)
    if (w.ammo == a && (st.items & w.bit) != 0) return v * kUnarmedShare;
  return 0;
}

// The beam (one that lands as it is fired) not carried, in a small match. People have it for 65 to
// 73 % of a duel on a map with one.
bool beam_lacked(const Fighter& f, const Stats& st, const ItemSpot& it) {
  if (it.kind != ItemKind::weapon || f.arsenal->beam == 0 || it.weapon != f.arsenal->beam ||
      (st.items & it.weapon) != 0 || !small_match(f))
    return false;
  const BotWeapon* w = weapon_row(*f.arsenal, it.weapon);
  return w != nullptr && w->shot_speed <= 0;
}

}  // namespace

bool gun_had(const Fighter& f, const Stats& st, int32_t i) {
  const ItemSpot& it = f.items[static_cast<size_t>(i)];
  return it.stays && it.kind == ItemKind::weapon && (st.items & it.weapon) != 0;
}

bool arms_first(const Fighter& f, const Stats& st) {
  return f.features[sb::Feature::armfirst] && small_match(f) && own_might(st).arms < kArmed;
}

// What an item is worth to it now, as it rates the map.
double item_value(const ItemSpot& it, const Stats& st) { return raw_value(it, st) * it.weight; }

bool item_lies(const BotView& s, const ItemSpot& it) {
  if (!it.present || it.node < 0 || it.ent < 0 || it.ent >= s.sv.num_edicts) return false;
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(it.ent)];
  // (A taken item keeps its model's number: e2m4's boxes, waited at till the time ran out.)
  return !d.free && d.modelindex > 0 && !hidden_there(s, it.ent);
}

double health_part(const ItemSpot& it) {
  return std::fmin(1.0, static_cast<double>(it.amount) / kFullBox);
}

bool door_shut(const ge::shooterbots::BotView& s, const ItemSpot& it) {
  if (it.door_ent < 0) return false;
  const sh::Vec3f d = s.world.entities[static_cast<size_t>(it.door_ent)].origin - it.door_rest;
  return d.x * d.x + d.y * d.y + d.z * d.z < 1;
}

// The best item for the player at `me` with `st`: worth over time to have it, `away` from a known
// enemy (when `heal`, health and armour alone, and never nearer the enemy than this player is).
int32_t best_item(const Fighter& f, const ge::shooterbots::BotView& s, const Stats& st,
                  sh::Vec3f me, double t, bool heal, const sh::Vec3f* enemy, ai::Why* why,
                  int32_t skip) {
  const bool arming = !heal && arms_first(f, st);
  const auto score = [&](int32_t i) {
    const ItemSpot& it = f.items[static_cast<size_t>(i)];
    if (i == skip || it.node < 0 || (heal && !heals(it)) || route_lost(f, i, t)) return 0.0;
    if (left_to_people(f, i)) return 0.0;  // a hurt person's (party.hpp)
    // Only what it knows of (or sees). One gone is waited for at its time back as the player
    // knows it: exact when timed, a guess (late) when not (knowledge.hpp).
    if (!item_in_mind(f, i)) return 0.0;
    if (f.trap && (*f.trap)[static_cast<size_t>(it.node)]) return 0.0;  // no way back out of it
    // No way there from here, unless by its dive (from a node there is a way to).
    // (`fields`) Its way read off the item's field: a door only a button opens is on it as an
    // errand, the run's time the field's.
    const bool fields = fields_on(f);
    const double field_run = fields ? node_run_s(f, it.node) : ai::kUnreached;
    const bool by_dive =
        fields ? field_run == ai::kUnreached : f.reach_at >= 0 && !f.reach.reached(it.node);
    if (by_dive && (!it.dive || !node_reached(f, it.dive_node) || it.dive_s > kDiveMost_s ||
                    (i == f.dive_off && t < f.dive_off_until)))
      return 0.0;
    if (!fields && door_shut(s, it) &&
        (it.button_node < 0 || (f.reach_at >= 0 && !f.reach.reached(it.button_node))))
      return 0.0;  // shut, and its button out of reach
    if (it.after >= 0 && f.features[sb::Feature::routes] && item_in_mind(f, it.after)) {
      // An item rule: not while the one to be had first is believed up or due.
      const ItemSpot& first = f.items[static_cast<size_t>(it.after)];
      if (first.present || first.back_at - t < it.after_due_s) return 0.0;
    }
    // The map's weights are a team's plan (what to hold); a weak player, or one alone, wants
    // what does him good soonest.
    double v = heal || !f.team ? raw_value(it, st) : item_value(it, st);
    // (`lobtake`) The lob, the launcher's second (people carry it 29 % of the time they carry the
    // launcher, 4 % without): worth kLobWorth to one with the launcher and not the lob.
    if (f.features[sb::Feature::lobtake] && !heal && it.kind == ItemKind::weapon &&
        it.weapon == f.arsenal->lob && f.arsenal->lob != 0 && (st.items & it.weapon) == 0 &&
        (st.items & f.arsenal->launcher) != 0)
      v = std::fmax(v, kLobWorth);
    // Healing, the mega health is worth the health it gives back to 100, as a box is: a hurt player
    // takes the health near him, not the room every hurt player of both teams runs to.
    if (heal && it.kind == ItemKind::mega) v = std::fmax(0.f, 100 - st.health) + kMegaHealBonus;
    if (v <= 0) return 0.0;
    if (arming) v = arming_share(it, st, v);
    if (!heal && beam_lacked(f, st, it)) v = std::fmax(v, it.present ? kBeamWorth : kBeamComing);
    // The team's base (the map plan's) is where a hurt player falls back to.
    if (heal && f.plan && f.plan->base >= 0 && plan_area_of(*f.plan, it.node) == f.plan->base)
      v *= kBaseHeal;
    if (heal) {  // where two or more of its side fell lately is not healed at at all
      int fell = 0;
      for (const auto& [where, when] : f.danger)
        fell += t - when < kHotSpot_s && dist(where, it.at) < kDangerReach ? 1 : 0;
      if (fell >= 2) return 0.0;
    }
    // (`routetime`, M18r.md 3) The run by the route's time (the reach's, worked out each second),
    // not the straight line: e1m2's YA is near in a line from below and 13 s by its stairs, and
    // as the route went round other items came nearer in a line: 6 of 371 trips took it.
    const bool by_route = small_habit(f, sb::Feature::routetime) && f.reach_at >= 0 &&
                          it.node >= 0 && f.reach.reached(it.node);
    const double run = (fields && !by_dive ? field_run
                        : by_route         ? f.reach.cost(it.node)
                                           : dist(me, it.at) / kRun) +
                       (by_dive ? it.dive_s : 0);
    const double wait = it.present ? 0 : it.back_at - t;
    // Only the items a game turns on are waited for; the rest are taken when they are there.
    const bool key = key_item(it);
    if (wait > (heal || (!key && f.team) ? kHealWait_s : kWait_s)) return 0.0;
    // (`arrive`) A key item timed to the second is gone for to be there as it shows: its wait
    // counted kArriveSpare_s short, so the bot leaves while the wait is still over the run.
    const double early =
        f.features[sb::Feature::arrive] && key && !heal && it.timed ? kArriveSpare_s : 0;
    const double had = std::fmax(run, wait - early);  // when it has it
    double sc = v / (1 + had);
    // STOOD ABOUT FOR: a wait past what a duellist stands (people are in one place for ten seconds
    // and more for 2 to 4 % of a duel) is worth less the longer it is.
    if (const double idle = wait - run; idle > kStandsAbout_s && small_match(f))
      sc *= kStandsAbout_s / idle;
    // (`circuit`) A ROUND BY THE CLOCK: a key item is worth a share of the best key item it could
    // have next from there (its time back, the run between them), so two due together draw it.
    if (f.features[sb::Feature::circuit] && key && !heal) {
      const Stats then = after_taking(st, it);
      double next = 0;
      for (size_t j = 0; j < f.items.size(); j++) {
        const auto k = static_cast<int32_t>(j);
        const ItemSpot& nx = f.items[j];
        if (k == i || k == skip || nx.node < 0 || !key_item(nx) || !item_in_mind(f, k) ||
            route_lost(f, k, t))
          continue;
        const double vn = f.team ? item_value(nx, then) : raw_value(nx, then);
        const double wn = nx.present ? 0 : nx.back_at - t;
        if (vn <= 0 || wn > kCircuitWait_s) continue;
        const double en = f.features[sb::Feature::arrive] && nx.timed ? kArriveSpare_s : 0;
        double sn = vn / (1 + std::fmax(had + dist(it.at, nx.at) / kRun, wn - en));
        if (mate_going(f, k, t)) sn *= 0.15;
        next = std::fmax(next, sn);
      }
      sc += kCircuitShare * next;
    }
    if (i == f.goal_item) sc *= kKeepGoal;  // the goal held unless another is clearly better
    if (i == f.tired_item && t < f.tired_until) sc *= kTired;  // gone for in vain lately
    if (enemy && (heal || f.outmatched || arming) && dist(*enemy, it.at) < dist(me, it.at))
      sc *= 0.2;
    // A teammate who said he goes for it has it; one in sight it is no use to, or the quad's
    // carrier, gets it; a strong player leaves health to the others; a point is followed.
    if (mate_going(f, i, t)) sc *= 0.15;
    if (gives_up(f, s, f.slot + 1, i, st, t)) return 0.0;
    if (f.team && heals(it) && it.kind != ItemKind::mega && strength(st) >= 150) sc *= 0.3;
    if (f.mind.told == i && t - f.mind.told_t < kTold_s) sc *= 4;
    // A weak player falls back to his own: health near his area is worth more.
    if (f.team && heal && f.mind.claim >= 0 &&
        dist(it.at, f.items[static_cast<size_t>(f.mind.claim)].at) < kLeash)
      sc *= 1.5;
    if (heal) {
      for (const auto& [where, when] : f.danger)
        if (t - when < kDangerMemory_s && dist(where, it.at) < kDangerReach) sc *= kDangerScale;
      for (const sb::Contact& k : f.bot.senses.contacts) {
        if (k.ent < 0) continue;
        const bool seen = ai::known(k.seen) && ai::age(k.seen, t) <= kEnemyKnown_s;
        const bool heard = ai::known(k.heard) && ai::age(k.heard, t) <= kEnemyKnown_s;
        if (!seen && !heard) continue;
        if (dist(at_of(seen ? k.seen : k.heard), it.at) < dist(me, it.at)) sc *= kEnemyNearScale;
      }
    }
    return sc;
  };
  const auto name = [&](int32_t i) {
    const ItemSpot& it = f.items[static_cast<size_t>(i)];
    return it.label.empty() ? it.name.c_str() : it.label.c_str();
  };
  return ai::pick_best(static_cast<int32_t>(f.items.size()), score, why,
                       heal ? "heal_goal" : "item_goal", name, "worth over the time to have it", 0);
}

// THE GOAL AFTER (`chains`): the item the player would go for once it has item `i`, chosen as
// it would choose then (from where `i` stands, holding what `i` gives); -1 with none, or `i` not
// there to take now (it waits for it there).
int32_t chain_after(const Fighter& f, const ge::shooterbots::BotView& s, const Stats& st, int32_t i,
                    double t, bool heal, const sh::Vec3f* enemy) {
  if (!f.features[sb::Feature::chains] || i < 0) return -1;
  const ItemSpot& it = f.items[static_cast<size_t>(i)];
  if (!it.present) return -1;
  return best_item(f, s, after_taking(st, it), it.at, t, heal, enemy, nullptr, i);
}

// Whether a spot lies behind where a body runs: it is further off than `kBeside`, the body runs
// faster than a walk, and the spot is more than about 70 degrees off its motion on the floor.
bool behind_its_run(sh::Vec3f me, sh::Vec3f velocity, sh::Vec3f spot) {
  const float speed = std::sqrt(velocity.x * velocity.x + velocity.y * velocity.y);
  const bool running_past = dist(me, spot) > kBeside && speed > 100;
  if (!running_past) return false;
  const float dx = spot.x - me.x, dy = spot.y - me.y;
  const float flat = std::sqrt(dx * dx + dy * dy);
  return flat > 1 && (dx * velocity.x + dy * velocity.y) / (flat * speed) < kAhead;
}

// What a person turns aside for: health it lacks, better armour, a weapon it has not got,
// rockets; shells, nails and cells are taken as they lie on the way, not gone for.
bool turned_aside_for(const ItemSpot& it, const Stats& st) {
  switch (it.kind) {
    case ItemKind::shells:
    case ItemKind::nails:
    case ItemKind::cells:
      return false;
    case ItemKind::weapon:
      return (st.items & it.weapon) == 0;
    default:
      return true;
  }
}

// A SHORT GOAL ON THE WAY: an item there now that a person turns aside for, on its own floor within
// kOnTheWay and ahead of where it runs (or beside it), that a way reaches, nobody of its side said
// he takes, and not the goal itself; the nearest, or -1. Taken before the long goal, as a person
// picks up what lies by his way: the goal is chosen again once it has it (a pickup is news).
// Why the item `i` is no place to go: nullptr when it is known there, not left to the people and a
// way reaches it.
static const char* no_way_bar(const Fighter& f, int32_t i, double t) {
  const ItemSpot& it = f.items[static_cast<size_t>(i)];
  const bool there = it.present && it.node >= 0 && item_in_mind(f, i);
  if (!there) return "not known there";
  if (route_lost(f, i, t)) return "its route lost";
  if (left_to_people(f, i)) return "a person's";
  // (`best_item` won't have it: turned aside for, it was given up again at the next thought.)
  if (f.trap && (*f.trap)[static_cast<size_t>(it.node)]) return "no way back out of it";
  const bool way_known = f.reach_at < 0 || f.reach.reached(it.node);
  return way_known ? nullptr : "not reached";
}

// Why the item `i` is left to its own side: nullptr when no mate goes for it and it is not given
// up.
static const char* mates_bar(const Fighter& f, const ge::shooterbots::BotView& s, const Stats& st,
                             double t, int32_t i) {
  if (mate_going(f, i, t)) return "a mate's";
  return gives_up(f, s, f.slot + 1, i, st, t) ? "given up" : nullptr;
}

const char* on_the_way_bar(const Fighter& f, const ge::shooterbots::BotView& s, const Stats& st,
                           sh::Vec3f me, sh::Vec3f velocity, double t, int32_t i) {
  if (i == f.goal_item) return "the goal";
  const char* bar = no_way_bar(f, i, t);
  if (bar != nullptr) return bar;
  const ItemSpot& it = f.items[static_cast<size_t>(i)];
  const float rise = it.at.z - (me.z - kFeet);
  if (std::fabs(rise) > kOnTheWayRise) {
    bar = "another floor";
  } else if (door_shut(s, it)) {
    bar = "its door shut";
  } else if (!turned_aside_for(it, st)) {
    bar = "not wanted";
  } else if (raw_value(it, st) <= 0) {
    bar = "worth nothing now";
  } else {
    bar = mates_bar(f, s, st, t, i);
  }
  if (bar != nullptr) return bar;
  return behind_its_run(me, velocity, it.at) ? "behind its run" : nullptr;
}

int32_t on_the_way(const Fighter& f, const ge::shooterbots::BotView& s, const Stats& st,
                   sh::Vec3f me, sh::Vec3f velocity, double t) {
  int32_t best = -1;
  float best_d = kOnTheWay;
  for (size_t k = 0; k < f.items.size(); k++) {
    const auto i = static_cast<int32_t>(k);
    if (on_the_way_bar(f, s, st, me, velocity, t, i) != nullptr) continue;
    const float d = dist(me, f.items[k].at);
    if (d < best_d) {
      best = i;
      best_d = d;
    }
  }
  return best;
}

// A backpack within `reach` worth going for (ammunition short or a weapon lacking), or -1: one
// in sight on its screen (no wall, door or water's surface between), or the one already gone for
// while it lies there.
int32_t pack_near(const Fighter& f, const ge::shooterbots::BotView& s, const Stats& st,
                  sh::Vec3f me, float reach) {
  const BotArsenal& arsenal = *f.arsenal;
  bool short_of = false;
  for (int k = 0; k < arsenal.ammo_count; k++) short_of |= st.ammo[k] < arsenal.short_of[k];
  short_of |= (st.items & (arsenal.launcher | arsenal.lob)) == 0;
  // A novice wants every pack he sees (`packinfer`), whatever he carries.
  short_of |= f.sense == MapSense::novice && f.features[sb::Feature::packinfer];
  if (!short_of) return -1;
  sb::SenseSettings look = f.bot.senses.set;
  look.range = reach;
  const sh::Vec3f eye{me.x, me.y, me.z + look.view_height};
  int32_t best = -1;
  float best_d = reach;
  for (const sb::ViewEntity& v : f.bot.view.entities) {
    if (v.modelindex <= 0 || static_cast<size_t>(v.modelindex) >= s.models.size() ||
        s.models[static_cast<size_t>(v.modelindex)] != "progs/backpack.mdl")
      continue;
    const float d = dist(v.origin, me);
    if (d >= best_d) continue;
    // A pack lies on the floor: seen at a few units over it (as a player's origin less his eye).
    if (v.ent != f.pack_ent &&
        !sb::sees_player(s.sv, look, f.slot + 1, eye, {f.bot.pitch, f.bot.yaw, 0},
                         {v.origin.x, v.origin.y, v.origin.z + 8 - look.view_height}))
      continue;
    best_d = d;
    best = v.ent;
  }
  return best;
}

}  // namespace ge::shooterbots::fighter_parts

namespace ge::shooterbots {

bool fields_on(const Fighter& f) {
  return f.features[sb::Feature::fields] && f.fields != nullptr && f.field_node >= 0;
}

bool node_reached(const Fighter& f, int32_t node) {
  if (node < 0) return false;
  if (fields_on(f)) return node_run_s(f, node) < ge::ai::kUnreached;
  return f.reach_at < 0 || f.reach.reached(node);
}

double node_run_s(const Fighter& f, int32_t node) {
  if (node < 0) return ge::ai::kUnreached;
  if (fields_on(f)) {
    const sb::NavField& fl = sb::nav_field(*f.fields, node, f.bot.pilot.pilot.set.jumper);
    const float s = sb::nav_field_time(*f.fields, fl, f.field_node);
    return s < std::numeric_limits<float>::infinity() ? static_cast<double>(s) : ge::ai::kUnreached;
  }
  return f.reach_at >= 0 && f.reach.reached(node) ? f.reach.cost(node) : ge::ai::kUnreached;
}

}  // namespace ge::shooterbots
