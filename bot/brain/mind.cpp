// A fighter's own mind in a team game (mind.hpp): team lines read by skill into its beliefs, and
// its role and its calls planned off them alone.
//
// ge:summary A fighter's own mind: lines read by skill, beliefs of mates, its role and its calls
// ge:keywords mind_hear mind_plan mind_say gives_up mate_going place_of status_of read-chance
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
#include "bot/brain/mind.hpp"

#include <algorithm>
#include <cmath>

#include "bot/brain/fighter.hpp"
#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/knowledge.hpp"
#include "bot/brain/map_plan.hpp"
#include "bot/brain/team.hpp"
#include "core/prng.hpp"
#include "shooterbots/senses.hpp"
#include "shooterbots/where.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots {

namespace {

constexpr float kArenaSearched = 96;  // a rocket arena's search spot this near: the next one
constexpr size_t kDangerKept = 12;    // the danger spots kept (mind_danger)

constexpr int32_t kItQuad = 4194304;  // the quad's IT_ bit (games/shooters_edge/rules)
constexpr double kHelp_s = 6;         // a call for help holds this long
constexpr double kHoldsFresh_s = 40;  // a mate's `safe` this old still says he holds his area
constexpr double kPackClaim_s = 6;    // a bare `coming` this soon after a pack's call claims it
constexpr double kGoingFresh_s = 12;  // a mate's `coming X` this old still says he goes for X
constexpr float kMateSight = 1500;    // a teammate is made out within this, units
constexpr float kGiveNear = 600;      // an item is left to a teammate in sight this near it
// (`holdpoint`) a holder leaves its item at this armour or more, this many rockets or more (or a
// box of them this near the launcher), and takes it with an enemy this fresh this near the item.
constexpr float kHolderArmour = 100, kHolderRockets = 25, kHolderBoxNear = 800;
constexpr double kDenyFresh_s = 2;
constexpr float kDenyNear = 800;
constexpr float kQuadNear = 800;      // a teammate this near the quad has it covered
constexpr float kSafeNear = 250;      // a holder this near his item calls it safe
constexpr float kHelpNear = 700;      // help is called by a key item this near, enemies as near
constexpr double kHelpSeen_s = 2;     // an enemy seen this lately is about
constexpr float kCovered = 700;       // a key area a teammate is this near is his, not the enemy's
constexpr double kLostFresh_s = 8;    // an enemy in the base this lately makes it the enemy's
constexpr float kBaseReach = 600;     // an enemy this near the base's item is in the base
constexpr float kPushStrong = 130;    // strength to call a push; to join one, 0.8 of it
constexpr float kStageOut = 400;      // a gather spot at least this far from the base's item
constexpr float kGatherNear = 350;    // a mate this near the gather spot has gathered
constexpr double kGather_s = 8;       // the gather waits this long at most
constexpr double kPush_s = 30;        // a push lasts this long at most
constexpr float kPlaceLink = 400;     // `placeheard`: points of one name this near are one place
constexpr double kPushGap_s = 25;     // one player calls a push no oftener than this
constexpr double kDuelQuiet_s = 15;   // (`duelhunt`) a duel this long with no news of the enemy
constexpr double kDuelWiden_s = 15;   // and the held area's reach grows by its own size this often
constexpr float kDuelWidest = 4;      // to at most this many times it
constexpr float kDuelGeared = 0.75f;  // and geared: each armour of its area this share worn
constexpr double kDaringBest_s = 10;  // the wait cut by the map's best armour worn
constexpr double kDaringAmmo_s = 5;   // and by `kDaringRockets` with the launcher
constexpr double kDaringMega_s = 5;   // and by health over `kDaringHealth`
constexpr float kDaringRockets =
    10;  // (Niclas: "mega health and ra and 10+ rockets: anyone hunts")
constexpr float kDaringHealth = 150;
constexpr double kPushClear_s = 4;   // on the base with no enemy seen this long: the push is over
constexpr double kFetchAhead_s = 5;  // the taker goes for an armour due this soon
constexpr double kFetch_s = 30;      // and holds the trip this long at most
constexpr double kRlFetchAhead_s = 10;  // (`rlfetch`) a launcher due this soon is waited on
constexpr double kRlFetch_s = 30;       // and the trip held this long at most
constexpr double kRlFetchRun_s = 12;    // and gone to from no further than this run

// The protection an armour item gives (its kind's share of a blow times its value); 0 for others.
float armour_gives(const ItemSpot& it) {
  return it.kind == ItemKind::armor3   ? 0.8f * 200
         : it.kind == ItemKind::armor2 ? 0.6f * 150
         : it.kind == ItemKind::armor1 ? 0.3f * 100
                                       : 0.f;
}

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

// How long a teammate's place stays believed: an expert keeps his team's map fresh and drops a
// place he has not had news of for `kExpertMateFresh_s`.
double mate_fresh_s(const Fighter& f) {
  return f.comms == MapSense::expert ? kExpertMateFresh_s : kMateFresh_s;
}

double draw(Fighter& f) { return ge::core::next(f.rng); }

Mate& mate_named(Fighter& f, const std::string& name) {
  for (Mate& m : f.mind.mates)
    if (m.name == name) return m;
  f.mind.mates.push_back({});
  f.mind.mates.back().name = name;
  return f.mind.mates.back();
}

// The protection a status's armour gives (its kind's share of the damage times its value).
float protection_of(const SayStatus& st) {
  const float share = st.armor_kind == "ra" ? 0.8f : st.armor_kind == "ya" ? 0.6f : 0.3f;
  return st.armor < 0 ? 0.f : share * static_cast<float>(st.armor);
}

// A place heard by its name as a person hears it (`placeheard`): a loc file names a room by many
// points and the same name may stand for rooms apart, so the name is read as the points of that
// name linked to the one nearest `hint` (where the speaker was last known; none: the first), each
// within `kPlaceLink` of the next; and where an item stands among them (a key item, a weapon or
// the mega whose nearest point is one of them), as that item's spot, the one nearest the place's
// middle (what a map's items name: the place a player calls by it); else the place's point nearest
// its middle. False when no point has the name.
bool place_heard(const Fighter& f, const std::string& name, const sh::Vec3f* hint, sh::Vec3f& out) {
  const std::vector<ge::shooter::Loc>& pts = f.locs->points;
  std::vector<uint8_t> in(pts.size(), 0);
  size_t seed = pts.size();
  float seed_d = 0;
  for (size_t i = 0; i < pts.size(); i++) {
    if (pts[i].name != name) continue;
    const float d = hint ? dist(pts[i].at, *hint) : 0;
    if (seed == pts.size() || d < seed_d) {
      seed = i;
      seed_d = d;
    }
  }
  if (seed == pts.size()) return false;
  std::vector<size_t> todo{seed};
  in[seed] = 1;
  sh::Vec3f sum{0, 0, 0};
  int n = 0;
  while (!todo.empty()) {
    const size_t a = todo.back();
    todo.pop_back();
    sum = sum + pts[a].at;
    n++;
    for (size_t b = 0; b < pts.size(); b++)
      if (!in[b] && pts[b].name == name && dist(pts[a].at, pts[b].at) <= kPlaceLink) {
        in[b] = 1;
        todo.push_back(b);
      }
  }
  const sh::Vec3f mid = sum * (1.f / static_cast<float>(n));
  int32_t item = -1;
  float item_d = 0;
  for (size_t i = 0; i < f.items.size(); i++) {
    const ItemSpot& it = f.items[i];
    if (!key_item(it) && it.kind != ItemKind::weapon && it.kind != ItemKind::mega) continue;
    const ge::shooter::Loc* l = ge::shooter::nearest_loc(*f.locs, it.at);
    if (l == nullptr || !in[static_cast<size_t>(l - pts.data())]) continue;
    const float d = dist(it.at, mid);
    if (item < 0 || d < item_d) {
      item = static_cast<int32_t>(i);
      item_d = d;
    }
  }
  if (item >= 0) {
    out = f.items[static_cast<size_t>(item)].at;
    return true;
  }
  bool first = true;
  float best = 0;
  for (size_t i = 0; i < pts.size(); i++) {
    if (!in[i]) continue;
    const float d = dist(pts[i].at, mid);
    if (first || d < best) {
      first = false;
      best = d;
      out = pts[i].at;
    }
  }
  return true;
}

// Where a place name is: the middle of the points of that name (`placeheard`: the place round
// `hint`, place_heard), else the item called by it nearest `near` (the speaker's own place when
// it has one).
bool place_pos(const Fighter& f, const std::string& name, sh::Vec3f& out,
               const sh::Vec3f* hint = nullptr) {
  if (name.empty()) return false;
  if (f.locs && f.features[sb::Feature::placeheard]) {
    if (place_heard(f, name, hint, out)) return true;
  } else if (f.locs) {
    sh::Vec3f sum{0, 0, 0};
    int n = 0;
    for (const ge::shooter::Loc& l : f.locs->points)
      if (l.name == name) {
        sum = sum + l.at;
        n++;
      }
    if (n > 0) {
      out = sum * (1.f / static_cast<float>(n));
      return true;
    }
  }
  for (const ItemSpot& it : f.items)
    if (name == item_call(it)) {
      out = it.at;
      return true;
    }
  return false;
}

// The item a message names by its word, nearest `p` when the place is known.
int32_t item_named(const Fighter& f, const std::string& word, const sh::Vec3f* p) {
  int32_t best = -1;
  float best_d = 0;
  for (size_t i = 0; i < f.items.size(); i++) {
    if (word != item_call(f.items[i])) continue;
    const float d = p ? dist(f.items[i].at, *p) : 0;
    if (best < 0 || d < best_d) {
      best = static_cast<int32_t>(i);
      best_d = d;
    }
  }
  return best;
}

// The key item nearest `p` within `reach`, or -1.
int32_t key_near(const Fighter& f, sh::Vec3f p, float reach) {
  int32_t best = -1;
  float best_d = reach;
  for (size_t i = 0; i < f.items.size(); i++) {
    if (!key_item(f.items[i])) continue;
    const float d = dist(f.items[i].at, p);
    if (d < best_d) {
      best = static_cast<int32_t>(i);
      best_d = d;
    }
  }
  return best;
}

bool alive_slot(const ge::shooterbots::BotView& s, int slot) {
  return slot >= 0 && s.sv.clients[static_cast<size_t>(slot)].active &&
         s.world.entities[static_cast<size_t>(slot) + 1].health > 0;
}

// A teammate's slot in sight from `me`'s eye within `kMateSight`.
bool sees_mate(const Fighter& f, const ge::shooterbots::BotView& s, int me, int slot) {
  if (!alive_slot(s, slot)) return false;
  const ge::shooter::WorldEntity& self = s.world.entities[static_cast<size_t>(me)];
  sb::SenseSettings look = f.bot.senses.set;
  look.range = kMateSight;
  const sh::Vec3f eye{self.origin.x, self.origin.y, self.origin.z + look.view_height};
  return sb::sees_player(s.sv, look, me, eye, {f.bot.pitch, f.bot.yaw, 0},
                         s.world.entities[static_cast<size_t>(slot) + 1].origin);
}

// Whether a teammate is believed fresh within `r` of `p` (in sight now or said lately).
bool mate_near(const Fighter& f, sh::Vec3f p, float r, double t) {
  for (const Mate& m : f.mind.mates)
    if (t - m.at_t < mate_fresh_s(f) && dist(m.at, p) < r) return true;
  return false;
}

bool mate_quad(const Fighter& f, double t) {
  for (const Mate& m : f.mind.mates)
    if (m.quad && t - m.quad_t < 30) return true;
  return false;
}

int32_t first_of(const Fighter& f, ItemKind k) {
  for (size_t i = 0; i < f.items.size(); i++)
    if (f.items[i].kind == k && f.items[i].node >= 0) return static_cast<int32_t>(i);
  return -1;
}

// The best armour on the map (the 200, else the 150), -1 none.
int32_t best_armour(const Fighter& f) {
  const int32_t ra = first_of(f, ItemKind::armor3);
  return ra >= 0 ? ra : first_of(f, ItemKind::armor2);
}

int32_t rocket_launcher(const Fighter& f) {
  for (size_t i = 0; i < f.items.size(); i++)
    if (f.items[i].kind == ItemKind::weapon && f.items[i].role == WeaponRole::launcher &&
        f.items[i].node >= 0)
      return static_cast<int32_t>(i);
  return -1;
}

// How long before the quad is due its rushers go: the map plan's run from the base to the quad's
// area and its lead, else kRushAhead_s; never under kRushAhead_s / 2 nor over twice it.
// (`quadlead`) Never over kQuadLead_s: holding the quad's area before then is no use (the
// maintainer: the other items are held meanwhile, and the quad rushed as it is about to come).
double rush_ahead_s(const Fighter& f, int32_t q) {
  const double most = f.features[sb::Feature::quadlead] ? kQuadLead_s : kRushAhead_s * 2;
  if (!f.plan) return std::min(kRushAhead_s, most);
  for (size_t r = 0; r < f.plan->rushes.size(); r++)
    for (const int32_t i : f.plan->areas[static_cast<size_t>(f.plan->rushes[r])].items)
      if (i == q) return std::clamp(f.plan->rush_leave_s[r], kRushAhead_s / 2, most);
  return std::min(kRushAhead_s, most);
}

// (`rushrun`) The run to item `i` from where it stands (its reach's time), s; a far guess when the
// reach does not hold it.
double own_run_s(const Fighter& f, int32_t i) {
  const int32_t n = f.items[static_cast<size_t>(i)].node;
  if (fields_on(f)) {
    const double run = node_run_s(f, n);
    return run < ge::ai::kUnreached ? run : kRunFar_s;
  }
  if (n < 0 || f.reach_at < 0 || !f.reach.reached(n)) return kRunFar_s;
  return f.reach.cost(n);
}

// (`rushrun`) A mate's run to item `i` from where he is believed to be, by the nav's route (the
// fighter's own jumps), s.
double route_s(Fighter& f, sh::Vec3f from, int32_t i) {
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  const int32_t n = f.items[static_cast<size_t>(i)].node, a = sb::nav_nearest(g, from);
  if (n < 0 || a < 0) return kRunFar_s;
  const sb::NavRoute r =
      sb::nav_route(g, a, n, f.rush_search, 1, {}, {}, f.bot.pilot.pilot.set.jumper);
  return r.nodes.empty() ? kRunFar_s : r.time_s;
}

// How long before the quad is due a rusher goes: `rush_ahead_s`, or (`rushrun`) its own run there
// and a spare when that is longer, within the quad's window (`quadlead`).
double rush_lead_s(const Fighter& f, int32_t q) {
  const double lead = rush_ahead_s(f, q);
  if (!f.features[sb::Feature::rushrun]) return lead;
  const double most = f.features[sb::Feature::quadlead] ? kQuadLead_s : kRushAhead_s * 2;
  return std::max(lead, std::min(own_run_s(f, q) + kRushSpare_s, most));
}

// A way there by its links from where it stands (not known until its reach is worked out).
bool reachable(const Fighter& f, int32_t i) {
  if (fields_on(f))
    return i >= 0 && node_run_s(f, f.items[static_cast<size_t>(i)].node) < ge::ai::kUnreached;
  return i >= 0 && f.items[static_cast<size_t>(i)].node >= 0 && f.reach_at >= 0 &&
         f.reach.reached(f.items[static_cast<size_t>(i)].node);
}

// When item `i` is believed due: now when believed there, its time back when believed gone and
// timed (or guessed), never when nothing is known.
double due_of(const Fighter& f, int32_t i, double t) {
  const ItemSpot& it = f.items[static_cast<size_t>(i)];
  if (!it.known && !it.in_sight) return 1e30;
  return it.present ? t : it.back_at;
}

// The run from `p` to node `to` over the nav's links, s (`ai::kUnreached` where none leads).
double run_s(const Fighter& f, sh::Vec3f p, int32_t to) {
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  ge::ai::Search search;
  sb::nav_reach(g, sb::nav_nearest(g, p), search);
  return search.cost(to);
}

// Whether the base round item `ra` is believed the enemy's: an enemy in it seen or called out
// within `kLostFresh_s` and no mate believed there, or worked out lost (`retake`).
bool base_lost(const Fighter& f, int32_t ra, sh::Vec3f at, double t) {
  const Mind& mn = f.mind;
  const sh::Vec3f there = f.items[static_cast<size_t>(ra)].at;
  if (dist(at, there) < kSafeNear || mate_near(f, there, kSafeNear * 2, t)) return false;
  if (mn.retake == ra && t - mn.retake_t < kLostFresh_s) return true;
  const auto in = [&](sh::Vec3f p, double when) {
    return t - when < kLostFresh_s && dist(p, there) < kBaseReach;
  };
  return in(mn.enemy_at, mn.enemy_t) || in(mn.sighted_at, mn.sighted_t);
}

// (`duelhunt`) A small game: a duel or a 2on2 (Niclas 2026-12-20: "this should also apply to
// 2on2"). In one, the best armour not its own and no news of the enemy for `kDuelQuiet_s`: the
// enemy is believed on it, as if seen there. Two holders of a duel each on their own items
// otherwise never met (dm6 seeds 3 and 4: ten minutes 0 to 0, no shot fired).
// (`quadrunner`) THE QUAD RUNNER (Niclas 2026-12-20: "4on4 still needs a quad runner at least";
// "some teammates do have the role of quad runner or just general roamer, usually the good
// players"): in a match bigger than a 2on2, the team's best player by aim, moves and timing claims
// no area, roams, and is always one of those who go for the quad when it is due.
double runner_worth(const Fighter& f) {
  return sb::mean_aim(f.traits) + f.traits[sb::Trait::moves] + f.traits[sb::Trait::timing];
}

bool quad_runner(const Fighter& f) {
  if (!f.features[sb::Feature::quadrunner] || !f.team || small_match(f) ||
      f.teamwork == MapSense::novice)
    return false;
  const double mine = runner_worth(f);
  for (const Fighter* m : f.team->members) {
    if (m == &f || m == nullptr) continue;
    const double theirs = runner_worth(*m);
    if (theirs > mine || (theirs == mine && m->slot < f.slot)) return false;
  }
  return true;
}

bool duelling(const Fighter& f) { return f.features[sb::Feature::duelhunt] && small_match(f); }

// (`duelhunt`) The time since the last news of the enemy, s.
double duel_quiet_s(const Fighter& f, double t) {
  return t - std::max(f.mind.enemy_t, f.mind.sighted_t);
}

bool duel_quiet(const Fighter& f, int32_t ra, sh::Vec3f at, double t) {
  if (!duelling(f) || f.mind.claim == ra) return false;
  if (dist(at, f.items[static_cast<size_t>(ra)].at) < kSafeNear) return false;
  return duel_quiet_s(f, t) > kDuelQuiet_s;
}

// What an armour item gives (its kind's share of its amount), 0 for anything else.
float armour_gives(const Fighter& f, ItemKind k) {
  const int tier = k == ItemKind::armor1   ? 0
                   : k == ItemKind::armor2 ? 1
                   : k == ItemKind::armor3 ? 2
                                           : -1;
  if (tier < 0 || !f.arsenal) return 0;
  const BotArsenal::ArmourTier& a = f.arsenal->armour[tier];
  return fighter_parts::protection(a.share, a.gives);
}

// The map's best armour worn (its kind, to `kDuelGeared` of what it gives).
bool best_worn(const Fighter& f, const Stats& st) {
  const int32_t best = best_armour(f);
  if (best < 0) return false;
  const ItemKind k = f.items[static_cast<size_t>(best)].kind;
  const int tier = k == ItemKind::armor3 ? 2 : k == ItemKind::armor2 ? 1 : 0;
  const float share = f.arsenal ? f.arsenal->armour[tier].share : 0.8f;
  return st.armortype >= share - 0.01f &&
         fighter_parts::protection(st.armortype, st.armor) >= kDuelGeared * armour_gives(f, k);
}

// (`duelhunt`) Geared: the gear its camped area offers taken (Niclas 2026-12-20: "once their
// camped area has given them full gear; that can be ya too"): every weapon within the held
// area's first reach of its item carried, and every armour there worn to `kDuelGeared` of what it
// gives.
bool duel_geared(const Fighter& f, const Stats& st) {
  if (f.mind.claim < 0) return false;
  const sh::Vec3f home = f.items[static_cast<size_t>(f.mind.claim)].at;
  const float worn = fighter_parts::protection(st.armortype, st.armor);
  for (const ItemSpot& it : f.items) {
    if (dist(it.at, home) > kLeash * 0.6f) continue;
    if (worn < kDuelGeared * armour_gives(f, it.kind)) return false;
    if (it.kind == ItemKind::weapon && (st.items & it.weapon) == 0) return false;
  }
  return true;
}

// (`duelhunt`) DARING (Niclas 2026-12-20): how long a geared player waits on its area with no news
// before it hunts: `kDuelQuiet_s` ("no point camping more than 15 seconds"), cut by the map's best
// armour ("the player with ra will start hunting directly. He feels invigorated"), by rockets
// ("the more ammo the more daring") and by a mega's health, never under 0.
double hunt_wait_s(const Stats& st, bool best) {
  double wait = kDuelQuiet_s;
  if (best) wait -= kDaringBest_s;
  if (has_launcher(st) && launcher_rounds(st) >= kDaringRockets) wait -= kDaringAmmo_s;
  if (st.health >= kDaringHealth) wait -= kDaringMega_s;
  return std::max(0.0, wait);
}

// (`duelhunt`) Out hunting, its area left: geared (its area's gear taken) and quiet its wait; or
// with the best armour, a mega's health and `kDaringRockets` ("with mega health and ra and 10+
// rockets anyone will go on a hunt"). A player without the best armour waits the longest.
bool duel_hunting(const Fighter& f, const Stats& st, double t) {
  if (!duelling(f)) return false;
  const bool best = best_worn(f, st);
  const bool stacked = best && st.health >= kDaringHealth && has_launcher(st) &&
                       launcher_rounds(st) >= kDaringRockets;
  return (stacked || duel_geared(f, st)) && duel_quiet_s(f, t) >= hunt_wait_s(st, best);
}

// The place to gather at before a push on the base round item `ra`: of the places outside the
// map plan's ways into it (named, at least `kStageOut` from the item, a way leading there), the one
// nearest `at`. False with no plan or no such place.
// The gather spot outside plan area `area` for item `ra` in it: the nearest of its ways in's outer
// places to `at`, out of the item's own place and at least kStageOut from it.
bool gather_spot_in(const Fighter& f, int32_t area, int32_t ra, sh::Vec3f at, std::string& name,
                    sh::Vec3f& pos) {
  if (!f.plan || area < 0 || !f.bot.pilot.pilot.g) return false;
  const PlanArea& base = f.plan->areas[static_cast<size_t>(area)];
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  const sh::Vec3f there = f.items[static_cast<size_t>(ra)].at;
  const std::string inside = place_of(f, there);
  float best = 0;
  bool found = false;
  for (const int32_t e : base.entries) {
    const std::string n = place_of(f, g.nodes[static_cast<size_t>(e)].origin);
    sh::Vec3f p;
    if (n.empty() || n == inside || !place_pos(f, n, p, &g.nodes[static_cast<size_t>(e)].origin) ||
        dist(p, there) < kStageOut)
      continue;
    const int32_t node = sb::nav_nearest(g, p);
    if (node < 0 || (f.reach_at >= 0 && !f.reach.reached(node))) continue;
    const float d = dist(p, at);
    if (!found || d < best) {
      found = true;
      best = d;
      name = n;
      pos = p;
    }
  }
  return found;
}

bool gather_spot(const Fighter& f, int32_t ra, sh::Vec3f at, std::string& name, sh::Vec3f& pos) {
  if (!f.plan || f.plan->base < 0) return false;
  const PlanArea& base = f.plan->areas[static_cast<size_t>(f.plan->base)];
  if (std::find(base.items.begin(), base.items.end(), ra) == base.items.end()) return false;
  return gather_spot_in(f, f.plan->base, ra, at, name, pos);
}

// (`rlgang`) The plan area an enemy believed to carry the launcher was placed in within
// kGangNews_s (seen or heard), and its first item. Else why not, as a gate of kGangGates: none
// believed to carry one, believed but not placed lately, placed off any plan area with items.
int rl_holder_area(const Fighter& f, double t, int32_t& area, int32_t& item) {
  constexpr double kGangNews_s = 3;
  if (!f.plan || !f.bot.pilot.pilot.g) return 6;
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  int why = 4;
  for (const sb::Contact& k : f.bot.senses.contacts) {
    if (k.ent < 1 || !foe_has_key(f, k.ent, t)) continue;
    const bool seen = ge::ai::known(k.seen) && ge::ai::age(k.seen, t) <= kGangNews_s;
    const bool heard = ge::ai::known(k.heard) && ge::ai::age(k.heard, t) <= kGangNews_s;
    why = std::max(why, 5);
    if (!seen && !heard) continue;
    const ge::ai::Memory& m = seen ? k.seen : k.heard;
    const sh::Vec3f p{static_cast<float>(m.x), static_cast<float>(m.y), static_cast<float>(m.z)};
    const int32_t a = plan_area_of(*f.plan, sb::nav_nearest(g, p));
    why = 6;
    if (a < 0 || f.plan->areas[static_cast<size_t>(a)].items.empty()) continue;
    area = a;
    item = f.plan->areas[static_cast<size_t>(a)].items.front();
    return -1;
  }
  return why;
}

void say_status(Fighter& f, double t, SayKind kind, const Stats& st, sh::Vec3f at) {
  Said s;
  s.kind = kind;
  s.status = status_of(st);
  mind_say(f, t, s, at);
}

}  // namespace

SayStatus status_of(const Stats& st) {
  SayStatus out;
  out.armor = static_cast<int>(st.armor);
  out.health = static_cast<int>(st.health);
  out.armor_kind = st.armortype >= 0.75f   ? "ra"
                   : st.armortype >= 0.55f ? "ya"
                   : st.armortype > 0      ? "ga"
                                           : "";
  const BotArsenal& a = *st.arsenal;
  // The double, and the single gun that spends its shells. Any other gun has no word a team knows,
  // so a status names none: a pistol or a rifle told as "sg" was wrong.
  bool dbl = false, single = false;
  for (const BotWeapon& w : a.weapons) {
    single |= w.curve == WeaponCurve::tight && (st.items & w.bit) != 0;
    if (w.curve != WeaponCurve::double_) continue;
    dbl |= (st.items & w.bit) != 0;
    for (const BotWeapon& o : a.weapons)
      single |= o.curve == WeaponCurve::scatter && o.ammo == w.ammo && (st.items & o.bit) != 0;
  }
  out.weapon = (st.items & a.launcher) ? "rl" : (st.items & a.beam) ? "lg" : "";
  if (out.weapon.empty()) out.weapon = (st.items & a.lob) ? "gl" : dbl ? "ssg" : single ? "sg" : "";
  out.quad = (st.items & kItQuad) != 0;
  return out;
}

std::string place_of(const Fighter& f, sh::Vec3f p) {
  return f.locs ? ge::shooter::loc_name_at(*f.locs, p) : std::string();
}

bool mind_say(Fighter& f, double t, Said said, sh::Vec3f at) {
  // A novice just plays: now and then his status, as a key pressed, and nothing else.
  if (f.comms == MapSense::novice && said.kind != SayKind::report) return false;
  if (said.loc.empty() && said.kind != SayKind::get && said.kind != SayKind::over &&
      said.kind != SayKind::timer)
    said.loc = place_of(f, at);
  return team_say(f, t, f.arsenal->talk->say_text(said), &at);
}

void call_for_help(Fighter& f, const Stats& st, sh::Vec3f at, bool weak, double t) {
  constexpr double kAgain_s = 15;
  if (!f.team || t - f.mind.help_said_at < kAgain_s || !wants_help(f, at, weak, t)) return;
  f.mind.help_said_at = t;
  Said help;
  help.kind = SayKind::help;
  help.status = status_of(st);
  mind_say(f, t, help, at);
}

bool wants_help(const Fighter& f, sh::Vec3f at, bool weak, double t) {
  if (f.teamwork == MapSense::novice) return false;
  // The enemies about: seen in the last moments within reach of a fight.
  int near = 0;
  for (const sb::Contact& c : f.bot.senses.contacts)
    if (c.ent >= 0 && ge::ai::known(c.seen) && ge::ai::age(c.seen, t) < kHelpSeen_s &&
        dist({static_cast<float>(c.seen.x), static_cast<float>(c.seen.y),
              static_cast<float>(c.seen.z)},
             at) < kHelpNear)
      near++;
  if (near == 0) return false;
  if (f.teamwork == MapSense::expert) {
    // His own area being lost: two on him, or one while he is low.
    const int32_t area = f.mind.claim;
    if (f.role != Role::hold || area < 0 ||
        dist(at, f.items[static_cast<size_t>(area)].at) > kHelpNear)
      return false;
    return near >= 2 || weak;
  }
  // An average player calls whenever he is threatened by a key item.
  for (const ItemSpot& it : f.items)
    if (key_item(it) && dist(at, it.at) < kHelpNear) return true;
  return false;
}

bool mate_going(const Fighter& f, int32_t i, double t) {
  for (const Mate& m : f.mind.mates)
    if (m.going == i && t - m.going_t < kGoingFresh_s) return true;
  return false;
}

void mind_danger(Fighter& f, sh::Vec3f at, double t) {
  if (!f.features[sb::Feature::danger]) return;
  if (f.danger.size() >= kDangerKept) f.danger.erase(f.danger.begin());
  f.danger.emplace_back(at, t);
}

bool death_words(std::string_view rest) {
  // The words a death's line goes on with after the victim's name ("was nailed by", "ate 2 loads
  // of", "sleeps with the fishes", "becomes bored with life", ...).
  static constexpr const char* kDeathWords[] = {
      "was ",       "ate ",    "rides ", "accepts ", "chewed ", "eats ",    "gets ", "sleeps ",
      "sucks ",     "gulped ", "burst ", "visits ",  "turned ", "cratered", "fell ", "becomes ",
      "discovers ", "tries ",  "can't ", "squished", "loses ",  "checks ",  "died",  "got "};
  for (const char* w : kDeathWords)
    if (rest.rfind(w, 0) == 0) return true;
  return false;
}

bool mind_obituary(Fighter& f, const std::string& line, double t) {
  for (const Mate& m : f.mind.mates) {
    if (m.name.empty() || line.size() <= m.name.size() + 1 ||
        line.compare(0, m.name.size(), m.name) != 0 || line[m.name.size()] != ' ')
      continue;
    if (!death_words(std::string_view(line).substr(m.name.size() + 1))) return false;
    if (t - m.at_t < mate_fresh_s(f)) mind_danger(f, m.at, t);
    return true;
  }
  return false;
}

// The opening's item for this player (map_plan.hpp `opening`): down the plan's order, each item
// still there takes the players (this one, and each mate whose spawn it read) who reach it within
// its late run, the nearest first, up to its cap; -1 when none falls to this player.
int32_t opening_pick(const Fighter& f, double t) {
  if (!f.plan || f.plan->opening.empty() || f.reach_at < 0) return -1;
  struct Who {
    std::string name;
    sh::Vec3f at;
    bool me = false;
    bool taken = false;
  };
  std::vector<Who> team{{f.name, {}, true, false}};
  for (const Mate& m : f.mind.mates)
    if (t - m.at_t < mate_fresh_s(f)) team.push_back({m.name, m.at, false, false});
  for (const OpenItem& o : f.plan->opening) {
    const ItemSpot& it = f.items[static_cast<size_t>(o.item)];
    if (!it.present || !reachable(f, o.item)) continue;
    std::vector<std::pair<double, size_t>> near;
    for (size_t k = 0; k < team.size(); k++) {
      if (team[k].taken) continue;
      const double run = team[k].me ? node_run_s(f, it.node) : run_s(f, team[k].at, it.node);
      if (run <= o.late_s) near.push_back({run, k});
    }
    std::sort(near.begin(), near.end(), [&](const auto& a, const auto& b) {
      return a.first != b.first ? a.first < b.first : team[a.second].name < team[b.second].name;
    });
    for (size_t n = 0; n < near.size() && static_cast<int>(n) < o.cap; n++) {
      team[near[n].second].taken = true;
      if (team[near[n].second].me) return o.item;
    }
  }
  return -1;
}

bool mind_take_plan(Fighter& f, const Said& said, double t) {
  if (said.kind != SayKind::plan) return false;
  Mind& mn = f.mind;
  int32_t items[2] = {-1, -1};
  if (said.plan != Plan::free) {
    items[0] = item_named(f, said.item, nullptr);
    items[1] = said.item2.empty() ? -1 : item_named(f, said.item2, nullptr);
    if (items[0] < 0) return false;
  }
  mn.plan = said.plan;
  mn.plan_items[0] = items[0];
  mn.plan_items[1] = items[1];
  mn.plan_t = t;
  mn.claim = -1;  // claimed again off the plan at the next plan
  mn.claimed_said = false;
  return true;
}

void mind_hear(Fighter& f, const std::string& from, const std::string& text, double t,
               const sh::Vec3f* exact, bool voice) {
  if (from == f.name || !f.features[sb::Feature::talk]) return;  // its own words, or deaf
  Mind& mn = f.mind;
  // The repeat count: the same words within the window.
  int count = 1;
  bool found = false;
  for (HeardLine& h : mn.heard)
    if (h.text == text && t - h.t < kRepeatWindow_s) {
      h.count++;
      h.t = t;
      count = h.count;
      found = true;
    }
  if (!found) mn.heard.push_back({text, t, 1});
  std::erase_if(mn.heard, [&](const HeardLine& h) { return t - h.t >= kRepeatWindow_s; });

  // Read, or missed, by how well it plays and whether it is fighting.
  const bool fighting = f.mode == FightMode::fight;
  double chance = 1;
  if (voice) {
    chance = f.comms == MapSense::novice && fighting ? 0.6 : 1;  // a voice is hard to miss
  } else if (f.comms == MapSense::average) {
    chance = count >= 2 ? 0.9 : fighting ? 0.25 : 0.5;
  } else if (f.comms == MapSense::novice) {
    chance = count >= 3 ? (fighting ? 0.3 : 0.6) : fighting ? 0 : 0.15;
  }
  if (chance < 1 && draw(f) >= chance) {
    mn.missed++;
    return;
  }
  mn.read++;

  const Said s = f.arsenal->talk->parse_say(text);
  Mate& m = mate_named(f, from);
  sh::Vec3f p;
  // (`placeheard`) The place read round where the speaker was last known.
  const bool known = t - m.at_t < mate_fresh_s(f);
  // A voice's exact point stands for the place its words name.
  const bool has_place = exact && !s.loc.empty() ? (p = *exact, true)
                                                 : place_pos(f, s.loc, p, known ? &m.at : nullptr);
  const sh::Vec3f* pp = has_place ? &p : nullptr;
  // A trained net at its hands hears it as people do: the place a line names is its place word,
  // else its item word ("lost ra": the red armour's place lost).
  sh::Vec3f said_at;
  const bool said_place = has_place || place_pos(f, s.item, said_at, known ? &m.at : nullptr);
  if (has_place) said_at = p;
  sb::net_hear(f.bot.net.talk, s, t, said_place ? &said_at : nullptr);
  // Where the speaker is: the place his own news carries.
  switch (s.kind) {
    case SayKind::report:
    case SayKind::took:
    case SayKind::safe:
    case SayKind::help:
    case SayKind::coming:
    case SayKind::have:
    case SayKind::lost:
    case SayKind::attack:
      if (has_place) {
        m.at = p;
        m.at_t = t;
      }
      break;
    default:
      break;
  }
  if (!s.status.weapon.empty()) {
    m.has_rl = s.status.weapon == "rl";
    m.weapon_t = t;
  }
  // A whole status that names no gun: he has none worth a word, so no launcher any more.
  if (s.status.health >= 0 && s.status.weapon.empty()) {
    m.has_rl = false;
    m.weapon_t = t;
  }
  if (s.status.health >= 0) m.armour = protection_of(s.status);
  if (s.status.health >= 0) {
    m.strength = static_cast<float>(s.status.health) + protection_of(s.status) +
                 (s.status.weapon == "rl" ? 50.f : 0.f);
    m.strength_t = t;
  }
  if (s.status.quad) {
    m.quad = true;
    m.quad_t = t;
  }
  switch (s.kind) {
    case SayKind::took: {
      const int32_t i = item_named(f, s.item, pp);
      if (i >= 0) {
        ItemSpot& it = f.items[static_cast<size_t>(i)];
        it.present = it.confirmed = it.stays;
        it.timed = f.timing != MapSense::novice;
        double back = it.respawn_s * (it.timed ? 1.0 : kGuessLate);
        if (f.timing == MapSense::average && key_item(it)) back += (draw(f) - 0.5) * 10;
        it.back_at = t + back;
        it.known = it.known || f.sense != MapSense::novice;
        mega_taken(f, i, t, false);
        if (it.kind == ItemKind::quad) {
          m.quad = true;
          m.quad_t = t;
        }
        if (it.kind == ItemKind::pent) {
          m.pent = true;
          m.pent_t = t;
        }
      }
      break;
    }
    case SayKind::timer: {
      const int32_t i = item_named(f, s.item, nullptr);
      if (i >= 0) {
        ItemSpot& it = f.items[static_cast<size_t>(i)];
        it.present = it.confirmed = it.stays;
        it.timed = true;
        it.back_at = t + s.secs;
      }
      break;
    }
    case SayKind::coming: {
      // Right after a pack's call, a bare `coming [ga]` (or `coming rl`) answers it: that mate
      // takes the pack, the rest let it be (packs.hpp `packs_goal`).
      if (t - mn.pack_t < kPackClaim_s && (s.item.empty() || s.item == "rl" || s.item == "lg")) {
        mn.pack_claim_t = t;
        m.going = -1;
        m.going_t = t;
        break;
      }
      int32_t i = s.item.empty() ? -1 : item_named(f, s.item, nullptr);
      if (i < 0 && has_place) i = key_near(f, p, 600);
      m.going = i;
      m.going_t = t;
      break;
    }
    case SayKind::safe:
      if (has_place) {
        m.holds = key_near(f, p, 600);
        m.holds_t = t;
      }
      break;
    case SayKind::lost:
      m.holds = -1;
      if (has_place) {
        mn.enemy_at = p;
        mn.enemy_t = t;
        mind_danger(f, p, t);  // no healing there for a while
        // An area to take back (what an average player goes by: he keeps no map of his team).
        const int32_t area = key_near(f, p, 600);
        if (area >= 0 && f.teamwork != MapSense::novice) {
          mn.retake = area;
          mn.retake_t = t;
        }
      }
      break;
    case SayKind::trap:
      f.trap_told = t;  // the floor trap's floor away: off it and its teleporters a while
      break;
    case SayKind::up: {  // "rl up": the item is there to take now (or about to be)
      const int32_t i = item_named(f, s.item, nullptr);
      if (i >= 0) {
        ItemSpot& it = f.items[static_cast<size_t>(i)];
        it.timed = true;
        it.back_at = t;
      }
      break;
    }
    case SayKind::ask:  // a mate asks for a report: nothing learnt about the map
      break;
    case SayKind::help:
      if (has_place) {
        mn.help_at = p;
        mn.help_until = t + kHelp_s;
        mind_danger(f, p, t);  // a mate in trouble there: no healing there for a while
      }
      break;
    case SayKind::enemy:
    case SayKind::enemy_power:
      if (has_place) {
        mn.enemy_at = p;
        mn.enemy_t = t;
      }
      // (`quadseen`) A mate saw the quad's glow on an enemy: the quad is gone, back no sooner
      // than its time after.
      if (s.kind == SayKind::enemy_power && s.item == "quad" && f.features[sb::Feature::quadseen])
        quad_glow_seen(f, t);
      break;
    case SayKind::have:
      m.quad = true;
      m.quad_t = t;
      break;
    case SayKind::over:
      m.quad = false;
      break;
    case SayKind::point: {
      // "You take it": taken by the one who believes himself the nearest of his team to it.
      const int32_t i = item_named(f, s.item, pp);
      if (i < 0) break;
      mn.told = i;
      mn.told_t = t;
      break;
    }
    case SayKind::get: {
      const int32_t i = item_named(f, s.item, nullptr);
      if (i >= 0) {
        ItemSpot& it = f.items[static_cast<size_t>(i)];
        it.known = true;  // a novice told where the quad is learns it
        if (!it.present && it.back_at > t + 3) it.back_at = t + 3;
      }
      break;
    }
    case SayKind::attack: {
      // "We take it back together: gather on me": joined by a player strong enough to.
      const int32_t i = item_named(f, s.item, nullptr);
      if (i < 0 || !has_place || f.teamwork == MapSense::novice || f.role == Role::carry ||
          f.role == Role::rush || (mn.push_item >= 0 && t - mn.push_t < kPush_s))
        break;
      mn.push_item = i;
      mn.push_t = t;
      mn.push_at = p;
      mn.push_go_t = -1e9;
      mn.push_gang = f.team && t - f.team->gang_call_t < 1;
      if (f.team) f.team->stats.joins++;
      break;
    }
    case SayKind::plan:
      if (mind_take_plan(f, s, t) && draw(f) < kAckChance) mn.ack_due = true;
      break;
    case SayKind::pack:
      if (has_place) {
        mn.pack_at = p;
        mn.pack_t = t;
        mn.pack_rl = s.item == "rl";
      }
      break;
    case SayKind::none:
    case SayKind::report:
    case SayKind::ack:
      break;
  }
}

// (`holdpoint`) Whether the holder of item `i`'s area leaves it to a mate (-1: not its rule).
int holder_leaves(const Fighter& f, int32_t i, const Stats& st, double t) {
  const ItemSpot& it = f.items[static_cast<size_t>(i)];
  const bool armour = it.kind == ItemKind::armor2 || it.kind == ItemKind::armor3;
  const bool launcher = it.kind == ItemKind::weapon && it.role == WeaponRole::launcher;
  if (!armour && !launcher) return -1;
  // An enemy near it: taken, to deny him.
  for (const sb::Contact& c : f.bot.senses.contacts) {
    for (const ge::ai::Memory* m : {&c.seen, &c.heard}) {
      if (!ge::ai::known(*m) || ge::ai::age(*m, t) > kDenyFresh_s) continue;
      const sh::Vec3f p{static_cast<float>(m->x), static_cast<float>(m->y),
                        static_cast<float>(m->z)};
      if (dist(p, it.at) < kDenyNear) return 0;
    }
  }
  if (armour) {
    // (`holdra`) Held with the armour on: taken whenever the game lets him (his worn protection
    // under what it gives: after nearly any hit), else held beside it with the view on it.
    if (f.features[sb::Feature::holdra]) {
      const float give = it.kind == ItemKind::armor3 ? 0.8f * 200 : 0.6f * 150;
      return st.armortype * st.armor >= give ? 1 : 0;
    }
    return st.armor >= kHolderArmour ? 1 : 0;
  }
  if ((st.items & it.weapon) == 0) return 0;  // it lacks the launcher: its own
  if (ammo_of(st, st.arsenal->launcher_ammo) >= kHolderRockets) return 1;
  for (const ItemSpot& box : f.items)
    if (box.kind == ItemKind::rockets && box.present && box.known &&
        dist(box.at, it.at) < kHolderBoxNear)
      return 1;
  return 0;
}

bool gives_up(const Fighter& f, const ge::shooterbots::BotView& s, int me, int32_t i,
              const Stats& st, double t) {
  if (!f.team || f.teamwork == MapSense::novice) return false;  // a novice takes what he finds
  if (sb::selfish(f.traits)) return false;                      // he takes all he can carry
  if ((f.features[sb::Feature::holdpoint] || f.features[sb::Feature::holdra]) &&
      f.role == Role::hold && f.mind.claim == i) {
    const int leaves = holder_leaves(f, i, st, t);
    if (leaves >= 0) return leaves == 1;
  }
  const ItemSpot& it = f.items[static_cast<size_t>(i)];
  const bool mine_quad = (st.items & kItQuad) != 0;
  // No use to this player.
  bool spare = false;
  if (it.kind == ItemKind::armor1 || it.kind == ItemKind::armor2 || it.kind == ItemKind::armor3) {
    const float give = it.kind == ItemKind::armor3   ? 0.8f * 200
                       : it.kind == ItemKind::armor2 ? 0.6f * 150
                                                     : 0.3f * 100;
    spare = st.armortype * st.armor >= give * 0.9f;
  } else if (it.kind == ItemKind::weapon) {
    spare = (st.items & it.weapon) != 0;
  } else if (it.kind == ItemKind::rockets) {
    spare = ammo_of(st, st.arsenal->launcher_ammo) >= 50;
  }
  // The quad's carrier's due: the best armour, the launcher, the lightning gun.
  const bool for_quad = !mine_quad && mate_quad(f, t) &&
                        (it.kind == ItemKind::armor3 ||
                         (it.kind == ItemKind::weapon &&
                          (it.role == WeaponRole::launcher || it.role == WeaponRole::beam)));
  if (!spare && !for_quad) return false;
  // Left only to a teammate in sight near it (the carrier anywhere believed near).
  for (const Fighter* m : f.team->members) {
    if (m->slot < 0 || m->slot == me - 1) continue;
    if (!sees_mate(f, s, me, m->slot)) continue;
    if (dist(s.world.entities[static_cast<size_t>(m->slot) + 1].origin, it.at) < kGiveNear)
      return true;
  }
  // Or one it believes near it (a report's place, a sighting a moment ago).
  return mate_near(f, it.at, for_quad ? 1200 : kGiveNear, t);
}

namespace {

// THE WHERE HEAD's claim (where.hpp): what this player sees of the key areas by kind, as a
// recorded player's row says it (its own track over the window, mates where last seen or said,
// the team's plan), the kind the head picks, and that kind's nearest item it can reach that no
// mate is believed to hold. -1: roam (or no such item).
constexpr double kWhereTrack_s = 20;  // as long as a recorded role's window (roles.hpp)
constexpr float kWhereRadius = 512;   // an area's radius around its item, as the rows were read

int32_t where_claim(Fighter& f, double t, sh::Vec3f at) {
  Mind& mn = f.mind;
  std::vector<KeyArea> areas;
  std::vector<int32_t> item_of;
  for (size_t i = 0; i < f.items.size(); i++) {
    const int k = where_kind(item_call(f.items[i]));
    if (k >= kWhereKinds || !f.items[i].known) continue;
    areas.push_back({kWhereKindNames[k], f.items[i].at, kWhereRadius});
    item_of.push_back(static_cast<int32_t>(i));
  }
  WhereSeen seen;
  seen.distance.fill(-1);
  for (const KeyArea& a : areas) {
    const auto k = static_cast<size_t>(where_kind(a.name));
    const float d = dist(at, a.centre);
    if (seen.distance[k] < 0 || d < seen.distance[k]) seen.distance[k] = d;
    seen.within[k] = seen.within[k] || d <= a.radius;
  }
  const auto area_kind = [&](sh::Vec3f p) {  // the kind of the nearest area holding `p`
    int kind = kWhereRoam;
    float best = 0;
    for (const KeyArea& a : areas)
      if (const float d = dist(p, a.centre); d <= a.radius && (kind == kWhereRoam || d < best)) {
        kind = where_kind(a.name);
        best = d;
      }
    return kind;
  };
  for (const Mate& m : mn.mates) {
    int k = kWhereRoam;
    if (m.holds >= 0 && t - m.holds_t < kHoldsFresh_s)
      k = where_kind(item_call(f.items[static_cast<size_t>(m.holds)]));
    else if (t - m.at_t < mate_fresh_s(f))
      k = area_kind(m.at);
    if (k < kWhereKinds) seen.mates[static_cast<size_t>(k)]++;
  }
  const std::vector<HeldArea> held = player_roles(mn.where_track, areas);
  if (!held.empty() && held.back() >= 0)
    seen.held = where_kind(areas[static_cast<size_t>(held.back())].name);
  seen.plan = mn.plan == Plan::take ? 1 : mn.plan == Plan::camp ? 2 : 0;
  if (seen.plan > 0 && mn.plan_items[0] >= 0)
    seen.plan_kind = where_kind(item_call(f.items[static_cast<size_t>(mn.plan_items[0])]));
  mn.where_kind = where_pick(*mn.where, seen, mn.where_scratch);
  int32_t pick = -1;
  float best = 0;
  for (const int32_t i : item_of) {
    if (where_kind(item_call(f.items[static_cast<size_t>(i)])) != mn.where_kind || !reachable(f, i))
      continue;
    bool held_by_mate = false;
    for (const Mate& m : mn.mates)
      held_by_mate = held_by_mate || (m.holds == i && t - m.holds_t < kHoldsFresh_s);
    const float d = dist(at, f.items[static_cast<size_t>(i)].at);
    if (!held_by_mate && (pick < 0 || d < best)) {
      pick = i;
      best = d;
    }
  }
  return pick;
}

}  // namespace

void mind_plan(Fighter& f, const ge::shooterbots::BotView& s, int me, const Stats& st, double t,
               ge::ai::Why* why) {
  Mind& mn = f.mind;
  if (!f.team || t < mn.next_plan) return;
  if (mn.next_plan == 0) {
    // Each player's plans fall at their own moment, as people's do (none in step with another).
    mn.next_plan = t + kPlan_s * draw(f);
    return;
  }
  mn.next_plan = t + kPlan_s;
  mn.players = 0;
  for (int i = 0; i < s.sv.set.maxclients && i < static_cast<int>(s.sv.clients.size()) &&
                  i < ge::shooter::kMaxClients;
       i++)
    if (s.sv.clients[static_cast<size_t>(i)].active && !s.world.clients[i].spectator) mn.players++;
  const ge::shooter::WorldEntity& self = s.world.entities[static_cast<size_t>(me)];
  // Its first plan alive with its reach known: the match's start. Its spawn is said first, and
  // the opening's claims wait for the next plan, the team's spawns read.
  const sh::Vec3f at = self.origin;
  if (!mn.opened && self.health > 0 && f.reach_at >= 0) {
    mn.opened = mn.opening_due = true;
    say_status(f, t, SayKind::report, st, at);
    mn.reported_at = t;
    return;
  }
  bool opening = mn.opening_due && self.health > 0;
  mn.opening_due = false;
  const Role was = f.role;
  if (self.health <= 0) {
    if (was == Role::carry) {
      Said over;
      over.kind = SayKind::over;
      over.item = "quad";
      mind_say(f, t, over, at);
    }
    f.role = Role::free;
    mn.claim = -1;
    mn.where_track.clear();
    if (mn.fetch >= 0) f.team->stats.fetch_end[3]++;
    mn.fetch = -1;
    if (mn.rl_fetch >= 0) f.team->stats.rl_fetch_end[3]++;
    mn.rl_fetch = -1;
    mn.claimed_said = false;
    return;
  }
  if (mn.where) {
    mn.where_track.push_back({t, at});
    while (t - mn.where_track.front().t > kWhereTrack_s + kPlan_s)
      mn.where_track.erase(mn.where_track.begin());
  }
  // Its mates in sight: where they are, now.
  for (const Fighter* m : f.team->members) {
    if (m->slot < 0 || m->slot == me - 1 || !sees_mate(f, s, me, m->slot)) continue;
    Mate& b = mate_named(f, m->name);
    b.slot = m->slot;
    b.at = s.world.entities[static_cast<size_t>(m->slot) + 1].origin;
    b.at_t = t;
  }

  const bool quad_mine = (st.items & kItQuad) != 0;
  const float strong = fighter_strength(st);
  const int32_t q = first_of(f, ItemKind::quad);
  const bool runner = q >= 0 && quad_runner(f);
  if (runner && mn.claim >= 0 && f.role != Role::hold) mn.claim = -1;
  // The areas worth holding: the best armour's, the launcher's and the quad's; on a map whose best
  // armour no way leads to, the best armour a way does lead to (a team holds an armour, not the
  // mega health: holding the mega draws both teams' hurt players into one room), the mega's only
  // when no armour is reachable.
  int32_t ra = best_armour(f);
  if (!reachable(f, ra) && f.plan && f.plan->base >= 0) {
    // The map's own plan (map_plan.hpp): its base's best item a way leads to.
    ra = -1;
    double worth = 0;
    for (const int32_t i : f.plan->areas[static_cast<size_t>(f.plan->base)].items)
      if (reachable(f, i) && plan_worth(f.items[static_cast<size_t>(i)]) > worth) {
        worth = plan_worth(f.items[static_cast<size_t>(i)]);
        ra = i;
      }
  }
  if (!reachable(f, ra)) {
    ra = -1;
    for (const ItemKind k : {ItemKind::armor3, ItemKind::armor2, ItemKind::armor1})
      for (size_t i = 0; i < f.items.size() && ra < 0; i++)
        if (f.items[i].kind == k && reachable(f, static_cast<int32_t>(i)))
          ra = static_cast<int32_t>(i);
    if (ra < 0) ra = first_of(f, ItemKind::mega);
  }
  const int32_t rl = rocket_launcher(f);

  // The claim: at the start the nearest of the launcher, the best armour and the quad that no
  // mate said he is coming for; later the best armour's area when no mate is believed to hold it.
  if (mn.claim >= 0 && mn.claim == q && !f.items[static_cast<size_t>(q)].present && !quad_mine) {
    // The quad gone: a rusher takes up the opening's claim at once (the nearest of the launcher
    // and the armour no mate holds), so the team still holds its key areas.
    mn.claim = -1;
    opening = true;
  }
  // With the where head, past the opening and with no team plan, the head's pick is the claim: it
  // moves the claim on to another kind, or drops it to roam, as the people it learnt from do.
  const bool head = mn.where && !opening && mn.plan == Plan::none &&
                    f.teamwork != MapSense::novice && !quad_mine && f.reach_at >= 0 &&
                    f.role != Role::rush && f.role != Role::carry;
  if (head) {
    const int32_t w = where_claim(f, t, at);
    if (w != mn.claim && (w < 0 || strong >= kHoldStrong)) {
      mn.claim = w;
      mn.claimed_said = false;
    }
  }
  if (!head && mn.claim < 0 && f.teamwork != MapSense::novice && !quad_mine && f.reach_at >= 0) {
    const auto taken = [&](int32_t i) {
      for (const Mate& m : mn.mates)
        if ((m.holds == i && t - m.holds_t < kHoldsFresh_s) ||
            (m.going == i && t - m.going_t < kGoingFresh_s))
          return true;
      return false;
    };
    int32_t pick = -1;
    // The opening's quad first: claimed by the two of the team who believe themselves nearest it
    // (a mate's spawn as he said it, or one who said he is coming for it, counted ahead).
    if (opening && f.plan && !f.plan->opening.empty()) {
      // The map's opening order (map_plan.hpp): the first item still to be had in time.
      pick = opening_pick(f, t);
    } else if (opening && q >= 0 && reachable(f, q) && f.items[static_cast<size_t>(q)].present) {
      // By the run over the map's links, not the line through its walls.
      const int32_t qn = f.items[static_cast<size_t>(q)].node;
      const double mine = node_run_s(f, qn);
      int ahead = 0;
      for (const Mate& m : mn.mates)
        if ((t - m.at_t < mate_fresh_s(f) && run_s(f, m.at, qn) < mine) ||
            (m.going == q && t - m.going_t < kGoingFresh_s))
          ahead++;
      if (ahead < 2) pick = q;
    }
    if (pick < 0 && (opening || f.teamwork == MapSense::expert)) {
      float best = 0;
      for (int32_t i : {rl, ra}) {
        if (!reachable(f, i) || taken(i)) continue;
        if (!opening && i != ra) continue;  // later only the armour's area is taken on
        // The nearest, as far as the map's rating of it goes (a lone 200 is worth a longer run).
        const float d =
            dist(f.items[static_cast<size_t>(i)].at, at) /
            (f.sense == MapSense::expert ? f.items[static_cast<size_t>(i)].weight : 1.f);
        if (pick < 0 || d < best) {
          pick = i;
          best = d;
        }
      }
    } else if (pick < 0 && reachable(f, ra) && !taken(ra) && strong >= kHoldStrong) {
      pick = ra;
    }
    if (pick >= 0 && !runner && (opening || strong >= kHoldStrong)) {
      mn.claim = pick;
      mn.claimed_said = false;
    }
  }
  if (mn.claim >= 0 && !mn.claimed_said) {
    if (opening) f.said_at = -1e9;  // the opening's claim follows its spawn at once
    Said c;
    c.kind = SayKind::coming;
    c.item = item_call(f.items[static_cast<size_t>(mn.claim)]);
    if (mind_say(f, t, c, at)) mn.claimed_said = true;
  }

  // A rocket arena's round: no item to hold (everyone starts with all of them), the foe to find.
  // An item goal from before the round (the lobby's, past the arena's walls) given up with it.
  // A search's spot come to with nobody there: the next spot of the arena (knowledge.hpp
  // `explore_node`), or it would stand there for the rest of the round.
  if (f.arena_round) {
    mn.claim = -1;
    const sb::NavGraph& g = *f.bot.pilot.pilot.g;
    const bool searched =
        f.goal_node >= 0 && static_cast<size_t>(f.goal_node) < g.nodes.size() &&
        dist(g.nodes[static_cast<size_t>(f.goal_node)].origin, at) < kArenaSearched;
    if (f.goal_item >= 0 || searched) {
      f.goal_item = -1;
      f.goal_node = -1;
      f.explore_node = -1;
    }
  }

  // The role.
  Role r = Role::free;
  int rush_ahead = -1;
  bool rush_held = false;
  if (quad_mine) {
    r = Role::carry;
  } else if (q >= 0 && f.teamwork != MapSense::novice &&
             (reachable(f, q) || (f.features[sb::Feature::errandreach] && f.reach_at < 0 &&
                                  was == Role::rush && t - mn.rush_since < kRushMost_s)) &&
             due_of(f, q, t) - t <= rush_lead_s(f, q)) {
    // (`errandreach`) A rush begun is held while the reach is worked out again (lost, a door's
    // errand begun or ended: fighter.cpp clears it).
    // Among the two of its team it believes nearest the quad (those going for it counted):
    // (`rushrun`) nearest by the run there, not across (under the quad's room the corridor is a
    // long way round).
    const bool by_run = f.features[sb::Feature::rushrun];
    const sh::Vec3f qa = f.items[static_cast<size_t>(q)].at;
    const double mine = by_run ? own_run_s(f, q) : dist(at, qa);
    // (`shareclock`) A mate who said he goes for another key item is busy: not a rusher.
    const bool share = f.features[sb::Feature::shareclock];
    // (`rushstrong`) the quad goes to the strong (the launcher and armour), as people bring
    // theirs: a strong mate a little further off is ahead of a weak one nearer, and a strong
    // rusher ahead of weak mates a little nearer (both by the run, kRushStrongRun_s), their
    // "coming quad" said or not; a weak rusher's held rush yields to a strong mate's said one.
    const bool by_strength = f.features[sb::Feature::rushstrong];
    const bool me_strong =
        (st.items & f.arsenal->launcher) != 0 && st.armortype * st.armor >= kRushStrongArmour;
    int ahead = 0;
    bool strong_coming = false;  // a strong mate said he is coming for it
    for (const Mate& m : mn.mates) {
      const bool fresh = t - m.at_t < mate_fresh_s(f);
      const bool busy = share && m.going >= 0 && m.going != q && t - m.going_t < kGoingFresh_s &&
                        key_item(f.items[static_cast<size_t>(m.going)]);
      const double theirs = by_run ? route_s(f, m.at, q) : dist(m.at, qa);
      double edge = 0;  // what his strength against mine is worth on the way there
      const bool coming = m.going == q && t - m.going_t < kGoingFresh_s;
      bool outrank = false;  // I am strong, he is not, and he is not far nearer
      if (by_strength && by_run) {
        const bool his =
            t - m.strength_t < kMateFresh_s && m.has_rl && m.armour >= kRushStrongArmour;
        edge = his == me_strong ? 0 : his ? kRushStrongRun_s : -kRushStrongRun_s;
        outrank = me_strong && !his && theirs + kRushStrongRun_s >= mine;
        strong_coming = strong_coming || (coming && his && !me_strong);
      }
      const bool by_place = fresh && !busy && theirs - edge < mine;
      if (f.team && ((fresh && !busy && (theirs < mine) != by_place) || (coming && outrank)))
        f.team->stats.rush_strength_flips++;
      if (by_place || (coming && !outrank)) ahead++;
    }
    // (`rushhold`) A rush begun is held while the quad is due, up to kRushMost_s: counted again
    // each think, a rusher's place among the two nearest wobbled with its mates' believed places
    // (1217 rushes in 12 five-minute matches, each over in a median 1.5 s, the goal flipping
    // between the quad and the rest, 10 of 703 trips to it taking it).
    const bool held = f.features[sb::Feature::rushhold] && was == Role::rush &&
                      t - mn.rush_since < kRushMost_s && !strong_coming;
    // (`rushsize`) half the team rushes, one at least: in a 2on2 "the two nearest" were the whole
    // team, and every key item lay while both waited on the quad.
    const int rushers = f.features[sb::Feature::rushsize] && f.team
                            ? std::max(1, static_cast<int>(f.team->members.size()) / 2)
                            : 2;
    // (`shareclock`) its own trip to an armour or the launcher kept: the rush is a mate's.
    const bool fetching = share && (mn.fetch >= 0 || mn.rl_fetch >= 0);
    if ((ahead < rushers && !fetching) || held || runner) r = Role::rush;
    rush_ahead = ahead;
    rush_held = held;
  }
  if (r == Role::rush && was != Role::rush) mn.rush_since = t;
  // A rush begun is said, so the rest of the team leave the quad to it.
  if (r == Role::rush && was != Role::rush) {
    Said c;
    c.kind = SayKind::coming;
    c.item = "quad";
    mind_say(f, t, c, at);
  }
  // An aggressive player holds nothing: he goes where the frags are.
  if (r == Role::free && mn.claim >= 0 && !runner && !ge::shooterbots::selfish(f.traits))
    r = Role::hold;
  if (r == Role::hold && duel_hunting(f, st, t)) r = Role::free;
  if (f.arena_round) r = Role::free;
  // the team's plan over its own plan (above): take an item together, or camp one or two.
  if (mn.plan == Plan::take && t - mn.plan_t >= kTake_s) mn.plan = Plan::none;
  if (mn.plan == Plan::camp && t - mn.plan_t >= kCamp_s) mn.plan = Plan::none;
  if (mn.plan == Plan::free) mn.plan = Plan::none;
  if (mn.plan != Plan::none && !quad_mine && r != Role::carry) {
    int32_t mine = mn.plan_items[0];
    if (mn.plan == Plan::camp && mn.plan_items[1] >= 0) {
      // Split by the roster's slot order: the first, third ... take the first item.
      int order = 0;
      for (const Fighter* m : f.team->members)
        if (m->slot >= 0 && m->slot < me - 1) order++;
      if (order % 2 == 1) mine = mn.plan_items[1];
    }
    if (mine >= 0 && reachable(f, mine)) {
      if (mn.claim != mine) {
        mn.claim = mine;
        mn.claimed_said = false;
      }
      r = mine == q && due_of(f, q, t) - t <= rush_lead_s(f, q) ? Role::rush : Role::hold;
    }
  }
  if (mn.ack_due && f.said_at < t - 1) {
    Said a;
    a.kind = SayKind::ack;
    a.variant = static_cast<int>(draw(f) * 4);
    mind_say(f, t, a, at);
    mn.ack_due = false;
  }
  // The push (above): called on the base believed the enemy's, joined off a mate's call; over
  // on the base with nobody seen a while, or once it has run its time.
  if (mn.push_item >= 0 && t - mn.push_t >= kPush_s) mn.push_item = -1;
  if (mn.push_item >= 0 && dist(at, f.items[static_cast<size_t>(mn.push_item)].at) < kSafeNear &&
      t - mn.sighted_t > kPushClear_s)
    mn.push_item = -1;
  if (r == Role::free || r == Role::hold) {
    std::string name;
    sh::Vec3f spot;
    if (mn.push_item < 0 && f.teamwork != MapSense::novice && strong >= kPushStrong && ra >= 0 &&
        reachable(f, ra) && t - mn.push_said_at >= kPushGap_s &&
        (base_lost(f, ra, at, t) || duel_quiet(f, ra, at, t)) &&
        gather_spot(f, ra, at, name, spot)) {
      Said a;
      a.kind = SayKind::attack;
      a.item = item_call(f.items[static_cast<size_t>(ra)]);
      a.loc = name;
      if (mind_say(f, t, a, at)) {
        mn.push_item = ra;
        mn.push_gang = false;
        mn.push_t = mn.push_said_at = t;
        mn.push_at = spot;
        mn.push_go_t = -1e9;
        f.team->stats.pushes++;
      }
    }
    // (`rlgang`) An enemy launcher's holder placed in an area: the push called on it. Each
    // think by the first gate that held the call off (se-team's `team.rlgang.<gate>`, counted
    // with the switch off too: it decides nothing).
    int32_t gang_area = -1, gang_item = -1;
    int gang = mn.push_item >= 0                  ? 0
               : f.teamwork == MapSense::novice   ? 1
               : strong < kPushStrong             ? 2
               : t - mn.push_said_at < kPushGap_s ? 3
                                                  : rl_holder_area(f, t, gang_area, gang_item);
    if (gang < 0)
      gang = !reachable(f, gang_item)                                   ? 7
             : !gather_spot_in(f, gang_area, gang_item, at, name, spot) ? 8
             : !f.features[sb::Feature::rlgang]                         ? 9
                                                                        : -1;
    if (gang < 0) {
      Said a;
      a.kind = SayKind::attack;
      a.item = item_call(f.items[static_cast<size_t>(gang_item)]);
      a.loc = name;
      gang = 10;
      if (mind_say(f, t, a, at)) {
        mn.push_item = gang_item;
        mn.push_gang = true;
        f.team->gang_call_t = t;
        mn.push_t = mn.push_said_at = t;
        mn.push_at = spot;
        mn.push_go_t = -1e9;
        f.team->stats.pushes++;
        f.stats.rl_hunts++;
        gang = 11;
      }
    }
    f.stats.gang_gate[gang]++;
    if (mn.push_item >= 0 && strong >= kPushStrong * 0.8f) {
      r = Role::push;
      // In once a mate has gathered with it, or the gather has waited its time.
      if (mn.push_go_t < 0) {
        const bool here = dist(at, mn.push_at) < kGatherNear;
        bool mate = false;
        for (const Mate& m : mn.mates)
          mate = mate || (t - m.at_t < 2 && dist(m.at, mn.push_at) < kGatherNear);
        if ((here && (mate || t - mn.push_t >= kGather_s)) || t - mn.push_t >= 2 * kGather_s)
          mn.push_go_t = t;
      }
    }
  }
  if (r != Role::free && r != Role::hold && r != Role::push) f.stats.gang_gate[12]++;
  if (r == Role::rush && was != Role::rush) {
    f.team->stats.rushes++;
    f.team->stats.rushes_strong +=
        (st.items & f.arsenal->launcher) != 0 && st.armortype * st.armor >= kRushStrongArmour;
  }
  if (r == Role::carry && was != Role::carry) {
    f.team->stats.quads++;
    Said h;
    h.kind = SayKind::have;
    h.item = "quad";
    mind_say(f, t, h, at);
  }
  f.role = r;
  if (why) {
    why->decide("role");
    why->fact("quad_due_in", q >= 0 && due_of(f, q, t) < 1e29 ? due_of(f, q, t) - t : -1);
    why->fact("rush_lead", q >= 0 ? rush_lead_s(f, q) : -1);
    why->fact("quad_run", q >= 0 ? own_run_s(f, q) : -1);
    why->fact("quad_reachable", reachable(f, q) ? 1 : 0);
    why->fact("reach_age", f.reach_at >= 0 ? t - f.reach_at : -1);
    why->fact("reach_n", f.reach_at >= 0 ? f.reach_n : -1);
    why->fact("health", st.health);
    why->fact("rj", f.bot.pilot.pilot.set.jumper.rockets ? 1 : 0);
    why->fact("gaps", f.bot.pilot.pilot.set.jumper.gaps ? 1 : 0);
    why->fact("gap_build", f.bot.pilot.pilot.set.jumper.gap_build_s > 0 ? 1 : 0);
    why->fact("node", ge::shooterbots::nav_nearest(*f.bot.pilot.pilot.g, at));
    why->fact("door_ent", f.door_ent);
    why->fact("door_button", f.door_button);
    if (f.door_button >= 0) {
      const ButtonSpot& bs = f.button_spots[static_cast<size_t>(f.door_button)];
      why->fact("button_x", bs.at.x);
      why->fact("button_y", bs.at.y);
      why->fact("button_z", bs.at.z);
      why->fact("button_shoot", bs.shoot ? 1 : 0);
      why->fact("button_opens", bs.opens.empty() ? -1 : bs.opens[0]);
    }
    why->fact("goal_item", f.goal_item);
    why->fact("x", at.x);
    why->fact("y", at.y);
    why->fact("z", at.z);
    why->fact("shut", static_cast<double>(f.bot.pilot.pilot.shut.size() +
                                          f.bot.pilot.pilot.shut_links.size()));
    why->fact("rush_ahead", rush_ahead);
    why->fact("rush_held", rush_held ? 1 : 0);
    why->fact("claim", mn.claim);
    if (mn.where) why->fact("where", mn.where_kind);
    why->fact("plan", static_cast<int>(mn.plan));
    const double due_in = q >= 0 ? due_of(f, q, t) - t : 1e30;
    const char* because = r == Role::carry ? "the quad is its own"
                          : r == Role::rush
                              ? (rush_held ? "a rush begun, held while the quad is due"
                                           : "among the two nearest the quad due")
                          : q < 0 || f.teamwork == MapSense::novice ? "no quad to rush"
                          : due_in > 1e29                           ? "the quad not known"
                          : !reachable(f, q)                        ? "no way to the quad known"
                          : due_in > rush_lead_s(f, q)              ? "the quad not due yet"
                          : rush_ahead >= 2 ? "two of its team nearer the quad or going"
                          : r == Role::hold ? "its claim held"
                                            : "free";
    why->choose(role_name(r), because);
  }

  // THE TAKER (above): the team's armour taken by the nearest who needs it, the trip held.
  if (f.features[sb::Feature::fetch]) {
    const float mine = st.armortype * st.armor;
    if (mn.fetch >= 0) {
      const float gives = armour_gives(f.items[static_cast<size_t>(mn.fetch)]);
      const bool worn = mine >= gives * 0.9f;
      const int end = worn                                         ? -1
                      : r == Role::carry || r == Role::rush        ? 0
                      : due_of(f, mn.fetch, t) - t > kFetchAhead_s ? 1
                      : t - mn.fetch_t > kFetch_s                  ? 2
                                                                   : 5;
      if (worn) f.team->stats.fetched++;
      if (end >= 0 && end < 5) f.team->stats.fetch_end[end]++;
      if (end < 5) mn.fetch = -1;
    }
    if (mn.fetch < 0 && ra >= 0 && f.teamwork != MapSense::novice && r != Role::carry &&
        r != Role::rush && reachable(f, ra) && !mate_going(f, ra, t)) {
      const ItemSpot& it = f.items[static_cast<size_t>(ra)];
      const float gives = armour_gives(it);
      if (gives > 0 && mine < gives * 0.9f && due_of(f, ra, t) - t <= kFetchAhead_s) {
        const double run = node_run_s(f, it.node);
        bool ahead = false;
        for (const Mate& m : mn.mates) {
          if (ahead || t - m.at_t >= mate_fresh_s(f)) continue;
          const bool needs =
              m.armour < 0 || t - m.strength_t >= kMateFresh_s || m.armour < gives * 0.9f;
          ahead = needs && run_s(f, m.at, it.node) < run;
        }
        if (!ahead) {
          mn.fetch = ra;
          mn.fetch_t = t;
          f.team->stats.fetches++;
          Said c;
          c.kind = SayKind::coming;
          c.item = item_call(it);
          mind_say(f, t, c, at);
        }
      }
    }
  }

  // THE LAUNCHER'S TAKER (above, `rlfetch`): a launcher due soon waited on by the nearest of the
  // team without one.
  if (f.features[sb::Feature::rlfetch]) {
    const bool has = (st.items & f.arsenal->launcher) != 0;
    if (mn.rl_fetch >= 0) {
      const bool end = has || r == Role::carry || r == Role::rush ||
                       due_of(f, mn.rl_fetch, t) - t > kRlFetchAhead_s ||
                       t - mn.rl_fetch_t > kRlFetch_s;
      if (has) f.team->stats.rl_fetched++;
      if (end && !has)
        f.team->stats.rl_fetch_end[r == Role::carry || r == Role::rush               ? 0
                                   : due_of(f, mn.rl_fetch, t) - t > kRlFetchAhead_s ? 1
                                                                                     : 2]++;
      if (end) mn.rl_fetch = -1;
    }
    if (mn.rl_fetch < 0 && !has && f.teamwork != MapSense::novice && r != Role::carry &&
        r != Role::rush) {
      int32_t pick = -1;
      double best = 1e30;
      for (size_t k = 0; k < f.items.size(); k++) {
        const auto i = static_cast<int32_t>(k);
        const ItemSpot& it = f.items[k];
        if (it.kind != ItemKind::weapon || it.role != WeaponRole::launcher || !reachable(f, i) ||
            mate_going(f, i, t) || due_of(f, i, t) - t > kRlFetchAhead_s)
          continue;
        const double run = node_run_s(f, it.node);
        if (run > kRlFetchRun_s) continue;
        bool ahead = false;
        for (const Mate& m : mn.mates) {
          if (ahead || t - m.at_t >= mate_fresh_s(f)) continue;
          const bool without = t - m.strength_t >= kMateFresh_s || !m.has_rl;
          ahead = without && run_s(f, m.at, it.node) < run;
        }
        if (!ahead && run < best) {
          pick = i;
          best = run;
        }
      }
      if (pick >= 0) {
        mn.rl_fetch = pick;
        mn.rl_fetch_t = t;
        f.team->stats.rl_fetches++;
        Said c;
        c.kind = SayKind::coming;
        c.item = item_call(f.items[static_cast<size_t>(pick)]);
        mind_say(f, t, c, at);
      }
    }
  }

  // An expert who knows where all his team is knows where it is not: a key area none of them is
  // in (nor he) is likely the enemy's, the most valuable of them the one to take back.
  if (f.comms == MapSense::expert) {
    int fresh = 0;
    for (const Mate& m : mn.mates) fresh += t - m.at_t < mate_fresh_s(f);
    const int others = static_cast<int>(f.team->members.size()) - 1;
    if (others > 0 && fresh >= others) {
      int32_t lost = -1;
      float worth = 0;
      for (int32_t i : {ra, rl, first_of(f, ItemKind::mega)}) {
        if (i < 0 || !reachable(f, i) || i == mn.claim) continue;
        const sh::Vec3f there = f.items[static_cast<size_t>(i)].at;
        if (mate_near(f, there, kCovered, t) || dist(at, there) < kCovered) continue;
        const float w = f.items[static_cast<size_t>(i)].weight * (i == ra ? 1.2f : 1.f);
        if (lost < 0 || w > worth) {
          lost = i;
          worth = w;
        }
      }
      if (lost >= 0 && lost != mn.retake) f.team->stats.lost_seen++;
      mn.retake = lost;
      mn.retake_t = lost >= 0 ? t : mn.retake_t;
    }
  }

  // The calls. Its status now and then, as players press their report key.
  if (t - mn.reported_at >= kReport_s[static_cast<int>(f.comms)]) {
    say_status(f, t, SayKind::report, st, at);
    mn.reported_at = t;
  }
  // Its area safe: on it, nobody in sight.
  if (r == Role::hold && mn.claim >= 0 &&
      dist(at, f.items[static_cast<size_t>(mn.claim)].at) < kSafeNear &&
      f.mode == FightMode::roam && t - mn.safe_at >= 20) {
    Said sf;
    sf.kind = SayKind::safe;
    sf.status = status_of(st);
    sf.loc = place_of(f, f.items[static_cast<size_t>(mn.claim)].at);
    if (mind_say(f, t, sf, at)) mn.safe_at = t;
  }
  // The timers it keeps, called as the item comes due (an expert's only: the rest guess).
  if (f.timing == MapSense::expert && t - mn.timer_call_at >= 5) {
    for (const ItemSpot& it : f.items) {
      if (!key_item(it) || it.present || !it.timed) continue;
      const double left = it.back_at - t;
      const bool power = it.kind == ItemKind::quad || it.kind == ItemKind::pent;
      if ((left > 9.5 && left <= 10.5) || (power && left > 19.5 && left <= 20.5)) {
        Said tm;
        tm.kind = SayKind::timer;
        tm.item = item_call(it);
        tm.secs = static_cast<int>(std::lround(left));
        if (mind_say(f, t, tm, at)) mn.timer_call_at = t;
        break;
      }
    }
  }
  // The powers: "get quad" when due, said again every few seconds while no mate is near it (the
  // more often the further away the team is), by whoever believes it due.
  const auto call_power = [&](int32_t i, double& last) {
    if (i < 0 || f.comms == MapSense::novice) return;
    const ItemSpot& it = f.items[static_cast<size_t>(i)];
    // Called by a player who timed it, as it comes due.
    if (it.present || !it.timed || it.back_at - t > 5) return;
    const sh::Vec3f there = f.items[static_cast<size_t>(i)].at;
    const bool covered = mate_near(f, there, kQuadNear, t) || dist(at, there) < kQuadNear;
    const double gap = covered ? 15 : mate_near(f, there, 2 * kQuadNear, t) ? 6 : 3;
    if (t - last < gap) return;
    Said g;
    g.kind = SayKind::get;
    g.item = item_call(f.items[static_cast<size_t>(i)]);
    if (mind_say(f, t, g, at)) last = t;
  };
  if (!quad_mine) call_power(q, mn.quad_call_at);
  call_power(first_of(f, ItemKind::pent), mn.pent_call_at);
  // An item here it leaves to a mate: pointed at, its status beside it.
  for (size_t i = 0; i < f.items.size(); i++) {
    const ItemSpot& it = f.items[i];
    if (!it.present || !it.in_sight || dist(it.at, at) > 400) continue;
    const auto ii = static_cast<int32_t>(i);
    if (!gives_up(f, s, me, ii, st, t) || (mn.gave == ii && t - mn.gave_at < 15)) continue;
    Said pt;
    pt.kind = SayKind::point;
    pt.item = item_call(it);
    pt.loc = place_of(f, it.at);
    if (mind_say(f, t, pt, at)) {
      mn.gave = ii;
      mn.gave_at = t;
      mn.reported_at = -1e9;  // the status follows it
    }
    break;
  }
}

int32_t rush_detour(Fighter& f, const Stats& st, double t, int32_t quad) {
  constexpr double kPickup_s = 0.5;  // the pickup and the turn to the quad's way
  if (quad < 0) return -1;
  const double quad_in = due_of(f, quad, t) - t;
  if (quad_in > 1e20) return -1;
  int32_t best = -1;
  double best_v = 0;
  for (size_t k = 0; k < f.items.size(); k++) {
    const auto i = static_cast<int32_t>(k);
    const ItemSpot& it = f.items[k];
    if (it.kind != ItemKind::armor3 && it.kind != ItemKind::armor2 && it.kind != ItemKind::mega)
      continue;
    if (it.node < 0 || !item_in_mind(f, i) || mate_going(f, i, t)) continue;
    const double v = fighter_parts::item_value(it, st);
    if (v <= best_v) continue;
    const double due = due_of(f, i, t) - t;
    if (due > quad_in) continue;
    const double run = own_run_s(f, i);
    if (run >= kRunFar_s) continue;
    const double on = route_s(f, it.at, quad);
    if (std::fmax(run, due) + kPickup_s + on > quad_in) continue;
    best = i;
    best_v = v;
  }
  return best;
}

bool small_match(const Fighter& f) {
  if (!f.team) return false;
  return f.mind.players > 0 ? f.mind.players <= kSmallMatch : f.team->members.size() <= 2;
}

bool small_habit(const Fighter& f, Feature x) {
  return f.features[x] || (f.features[Feature::armfirst] && small_match(f));
}

float hold_reach(const Fighter& f, double t) {
  const float base = kLeash * 0.6f;
  if (!duelling(f)) return base;
  const double over = duel_quiet_s(f, t) - kDuelQuiet_s;
  return over <= 0 ? base
                   : base * std::min(kDuelWidest, 1.f + static_cast<float>(over / kDuelWiden_s));
}

}  // namespace ge::shooterbots
