// THE BRIDGES AND DOORS ON THE WAY (fighter_parts.hpp): the bridges as this player sees them (a
// bridge seen gone, a floor door back), the links onto those still in shut and the way planned
// again; and a door only a button opens, shut on the route planned, its button gone to first.
//
// ge:summary The fighter's bridges and doors: seen in or gone, a shut door's button first
// ge:keywords fighter bridge bridgeseen watch_bridges bridge_seen_gone floor-door door locked
// ge:keywords door_errand door_resting locked_errands button shut-links noroute no-route
// ge:keywords bridge-errand goal-set-aside
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_fight_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "bot/brain/brink.hpp"
#include "bot/brain/buttons.hpp"
#include "bot/brain/fighter_parts.hpp"
#include "bot/brain/floor_trap.hpp"
#include "shooter/trace.hpp"
#include "shooterbots/nav.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots::fighter_parts {

namespace {

constexpr double kBridgeSpare_s = 2.5;  // a bridge left this long before it goes back, s
constexpr float kGoneSight = 800;       // `bridgeseen`: a bridge's node looked at this near, units
constexpr float kGoneDrop = 64;         // and no floor this far under it: gone
constexpr double kFloorBack_s = 10;     // `bridgeseen`: a floor door seen away, unseen since, back

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

// (`bridgeseen`) Whether bridge `b`, left out of what this player is sent, is SEEN gone: one of its
// nodes in sight within `kGoneSight` with no floor under it (the lava where it stands out). A
// client keeps a mover it is no longer sent where it last saw it: dm2's red armour's bridge, seen
// out and gone back into its wall out of view, stood out in the bot's mind, and the route walked
// off the lip into the pit (22 of 25 lava deaths there in 8 matches).
bool bridge_seen_gone(const Fighter::Bridge& b, const ge::shooterbots::BotView& s, int me,
                      sh::Vec3f eye, const sb::NavGraph& g) {
  if (!s.world.entities[static_cast<size_t>(b.ent)].free) return false;  // sent: its place stands
  for (const int32_t n : b.nodes) {
    const sh::Vec3f o = g.nodes[static_cast<size_t>(n)].origin;
    if (dist(o, eye) > kGoneSight) continue;
    const sh::HullTrace look = sh::trace_move(s.sv, eye, {}, {}, o, sh::kTraceNoMonsters, me);
    if (look.fraction < 1) continue;
    const sh::HullTrace down =
        sh::trace_move(s.sv, o, sh::kPlayerMins, sh::kPlayerMaxs, {o.x, o.y, o.z - kGoneDrop},
                       sh::kTraceNoMonsters, me);
    if (down.fraction >= 1 || sb::over_harm(s.sv, o, o, me)) return true;
  }
  return false;
}

// A DOOR ON THE WAY (`locked`): the doors only something else opens, while they rest shut. When
// the route planned crosses one a known button opens, the button is gone to (round the door: no
// route through it meanwhile) and pressed (walked into, or shot: button_poke_cmd) before the goal,
// as a person hits the button by a shut door (dm2's yellow armour and its teleporter, behind a
// touch button's doors). A button no way reaches but through its own door (pressed from the far
// side) leaves that door off the routes a while. A door no known button opens (a trigger walked
// into opens it, or nothing does) is waited at as before (the pilot bars it after `wait_s`).
// (se-team's errands by button) one more of kind `k` (begun, open, time up, no way, round) for
// button `b`.
void count_errand(Fighter& f, int32_t b, int k) {
  if (b >= 0 && static_cast<size_t>(b) < FighterStats::kErrandButtons)
    f.stats.errand_by[static_cast<size_t>(b)][k]++;
}

bool door_resting(const Fighter& f, const ge::shooterbots::BotView& s, int ent) {
  for (size_t k = 0; k < f.locked.size(); k++)
    if (f.locked[k] == ent)
      return dist(s.world.entities[static_cast<size_t>(ent)].origin, f.locked_rest[k]) < 1;
  return false;
}

// (`errandworth`) Whether a shut door's errand pays: the way to its button (round the door), the
// press and the way from the button to the goal through the door, against the way round to the
// goal with the door shut. The route planned is the pilot's from node `k` on; its last node is
// the goal.
struct ErrandWorth {
  bool pays = true;
  double round_s = -1, errand_s = -1;  // -1: no such way
};

ErrandWorth errand_worth(Fighter& f, int32_t door, const ButtonSpot& bs, size_t k) {
  constexpr double kErrandSpare_s = 1;  // the errand wins only by this much (the door's wait)
  sb::Pilot& p = f.bot.pilot.pilot;
  const int32_t from = p.route[k];
  const int32_t goal = p.route.back();
  ErrandWorth w;
  p.shut.push_back(door);  // round it
  const sb::NavRoute round = sb::pilot_way(p, from, goal);
  const sb::NavRoute to = sb::pilot_way(p, from, bs.node);
  p.shut.pop_back();                  // and through it, once fired
  if (round.nodes.empty()) return w;  // no way but through the door: its button
  w.round_s = round.time_s;
  const sb::NavRoute on = sb::pilot_way(p, bs.node, goal);
  if (to.nodes.empty() || on.nodes.empty()) {
    w.pays = false;
    return w;
  }
  w.errand_s = to.time_s + (bs.shoot ? kButtonShot_s : kButtonPress_s) + on.time_s;
  w.pays = w.errand_s + kErrandSpare_s < w.round_s;
  return w;
}

}  // namespace

// (`bridgebutton`) The button that runs bridge `k` out (an index into `button_spots`; -1 none): one
// whose doors hold it, or that runs a bridge touching it (a group of doors moves together).
int32_t bridge_button_of(Fighter& f, size_t k) {
  Fighter::Bridge& br = f.bridges[k];
  if (br.button != -2) return br.button;
  br.button = -1;
  if (br.floor) return br.button;
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  const auto runs = [&](int ent) {
    for (size_t b = 0; b < f.button_spots.size(); b++)
      for (const int d : f.button_spots[b].doors)
        if (d == ent && f.button_spots[b].node >= 0) return static_cast<int32_t>(b);
    return int32_t{-1};
  };
  br.button = runs(br.ent);
  for (size_t j = 0; j < f.bridges.size() && br.button < 0; j++) {
    if (j == k || f.bridges[j].floor) continue;
    bool touching = false;
    for (const int32_t a : br.nodes)
      for (const int32_t b : f.bridges[j].nodes) {
        const sh::Vec3f d =
            g.nodes[static_cast<size_t>(a)].origin - g.nodes[static_cast<size_t>(b)].origin;
        touching = touching || d.x * d.x + d.y * d.y + d.z * d.z <= 48 * 48;
      }
    if (touching) br.button = runs(f.bridges[j].ent);
  }
  return br.button;
}

// Which way, units/s, the floor `me` stands on slides away level under him, or zero: a door laid
// flat over a pit, moving (e4m3's long one, that a trigger on it sends off as he steps on; a train
// rides on to a stop).
sh::Vec3f floor_goes(const ge::shooterbots::BotView& s, const sb::NavGraph& g, int me) {
  const sh::Edict& him = s.sv.edicts[static_cast<size_t>(me)];
  const int e = him.groundentity;
  if ((him.flags & sh::kFlagOnGround) == 0 || e <= s.sv.set.maxclients ||
      static_cast<size_t>(e) >= s.world.entities.size())
    return {};
  for (const sb::NavMover& m : g.movers)
    if (m.ent == e && !m.stops.empty()) return {};
  const sh::Vec3f v = s.world.entities[static_cast<size_t>(e)].velocity;
  return {v.x, v.y, 0};
}

// The bridges as seen now (fighter.hpp `Bridge`): on a change, the links onto those still in are
// shut and the way planned again.
void watch_bridges(Fighter& f, const ge::shooterbots::BotView& s, int me) {
  sb::Pilot& p = f.bot.pilot.pilot;
  p.floor_goes = p.g != nullptr ? floor_goes(s, *p.g, me) : sh::Vec3f{};
  // The doors that open only from their other side, for a match (a campaign's plan has its own).
  const bool one_way = p.g != nullptr && !p.g->one_way.empty() && !f.items_once;
  if (f.bridges.empty() && !one_way) return;
  bool changed = !f.bridges_seen;
  f.bridges_seen = true;
  // (`trapbutton`) the links through a trap's button shut but for the one it means to press
  if (f.features[sb::Feature::trapbutton] && f.trap_press != f.trap_shut_for) {
    f.trap_shut_for = f.trap_press;
    changed = true;
  }
  for (Fighter::Bridge& b : f.bridges) {
    if (b.ent < 0 || static_cast<size_t>(b.ent) >= s.world.entities.size()) continue;
    const sh::Vec3f o = s.world.entities[static_cast<size_t>(b.ent)].origin;
    bool in = false;
    if (b.floor) {
      in = dist(o, b.spawn) >= 1;  // a floor door: there only at rest
      // (`bridgeseen`) Out of sight (not sent), seen away: back once its time out is over (a
      // client keeps it where it last saw it; one stood away in a bot's mind for 48 s).
      if (f.features[sb::Feature::bridgeseen]) {
        if (in && !s.world.entities[static_cast<size_t>(b.ent)].free) b.out_since = s.sv.time;
        if (in && s.world.entities[static_cast<size_t>(b.ent)].free && b.out_since >= 0 &&
            s.sv.time - b.out_since > kFloorBack_s)
          in = false;
      }
      // (`floortrap`) or a mate just called it gone (`trap`), unseen yet
      if (f.features[sb::Feature::floortrap] && s.sv.time - f.trap_told < kTrapTold_s) in = true;
    } else {
      // A bridge: a floor only all the way out where the map drew it, and not in the last
      // moments of its wait (it goes back from under whoever is on it: dm2's red armour's).
      const bool out = dist(o, b.out_at) < 1;
      const bool down = dist(o, b.spawn) < 1;
      changed = changed || down != b.down;
      b.down = down;
      if (!out) b.out_since = -1;
      if (out && b.out_since < 0) b.out_since = s.sv.time;
      // (The margin a third of a short wait: dm2's plates over the lava stand out 3 s.)
      const double spare = std::min(kBridgeSpare_s, static_cast<double>(b.wait) / 3);
      // A pillar on its way up is walked to and onto: early, he rides it up.
      if (o.z != b.was_z) b.rising = b.out_at.z > b.spawn.z && o.z > b.was_z && !down;
      b.was_z = o.z;
      in = !(out || b.rising) || (out && b.wait > 0 && s.sv.time - b.out_since > b.wait - spare);
    }
    if (!in && f.features[sb::Feature::bridgeseen]) {
      const ge::shooter::WorldEntity& self = s.world.entities[static_cast<size_t>(me)];
      const sh::Vec3f eye{self.origin.x, self.origin.y,
                          self.origin.z + f.bot.senses.set.view_height};
      if (bridge_seen_gone(b, s, me, eye, *f.bot.pilot.pilot.g)) {
        in = true;
        f.stats.bridges_seen_gone += b.in ? 0 : 1;
      }
    }
    changed = changed || in != b.in;
    b.in = in;
  }
  if (!changed) return;
  const sb::NavGraph& g = *f.bot.pilot.pilot.g;
  std::vector<uint8_t> on(g.nodes.size(), 0);
  // (`bridgebutton`) A bridge a button runs out is a way still, unless its button is being gone
  // to (the way there kept off it): bridge_errand presses it when a route crosses it in.
  const bool buttons = f.features[sb::Feature::bridgebutton];
  for (size_t k = 0; k < f.bridges.size(); k++) {
    const Fighter::Bridge& b = f.bridges[k];
    if (!b.in || b.for_good) continue;
    // (moving, on its way out or back, it is shut: waited for, never walked onto)
    if (buttons && f.bridge_button < 0 && b.down && bridge_button_of(f, k) >= 0) continue;
    for (const int32_t n : b.nodes) on[static_cast<size_t>(n)] = 1;
  }
  std::vector<sb::NavExtraLink>& shut = f.bot.pilot.pilot.shut_links;
  shut.clear();
  for (size_t a = 0; a < g.nodes.size(); a++) {
    const sb::NavNode& n = g.nodes[a];
    for (int32_t k = 0; k < n.links; k++) {
      const sb::NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      if (on[static_cast<size_t>(l.to)] && !on[a])
        shut.push_back({static_cast<int32_t>(a), l.to, l.kind, l.time_s});
    }
  }
  for (const Fighter::Bridge& b : f.bridges)  // the walks over a pillar no longer down
    if (!b.floor && !b.down) shut.insert(shut.end(), b.under.begin(), b.under.end());
  for (const Fighter::Bridge& b : f.bridges)  // and over a floor door, there or gone for good
    if (b.for_good) {
      const std::vector<sb::NavExtraLink>& no = b.in ? b.lost : b.gone;
      shut.insert(shut.end(), no.begin(), no.end());
    }
  if (one_way) shut.insert(shut.end(), g.one_way.begin(), g.one_way.end());
  floor_trap_shut(f, shut);  // the teleporters onto a floor trap's floor while it is away
  f.goal_node = -1;          // planned again
  if (f.features[sb::Feature::bridgeseen]) f.reach_at = -1;  // and where it can get to
}

// Whether this fighter runs the doors' errands: `locked`, and its own player (a companion and
// the campaign's leader keep their own doors: companion.cpp, way_through.cpp).
bool locked_errands(const Fighter& f) {
  return f.features[sb::Feature::locked] && f.escort.leader < 0;
}

void door_errand(Fighter& f, const ge::shooterbots::BotView& s, double t, ge::ai::Why* why) {
  sb::Pilot& p = f.bot.pilot.pilot;
  p.shut.clear();
  const auto note = [&](const char* chosen, const char* because, int32_t button, int door) {
    if (!why) return;
    const ButtonSpot& bs = f.button_spots[static_cast<size_t>(button)];
    why->decide("door_errand");
    why->fact("door", door);
    why->fact("button", button);
    why->fact("button_x", bs.at.x);
    why->fact("button_y", bs.at.y);
    why->fact("button_z", bs.at.z);
    why->fact("shoot", bs.shoot ? 1 : 0);
    why->fact("goal_item", f.goal_item);
    why->choose(chosen, because);
  };
  if (f.door_button >= 0) {
    const bool open = !door_resting(f, s, f.door_ent);
    // No way to the button but through its door: that door off the routes a while.
    const bool no_way = p.mode == sb::PilotMode::idle &&
                        f.goal_node == f.button_spots[static_cast<size_t>(f.door_button)].node &&
                        p.route.empty();
    if (!open && !no_way && t < f.door_until) {
      p.shut.push_back(f.door_ent);  // round it to the button
      return;
    }
    note("end",
         open     ? "the door open"
         : no_way ? "no way to its button but through the door: the door avoided a while"
                  : "its time up, the door still shut",
         f.door_button, f.door_ent);
    (open ? f.stats.errand_open : no_way ? f.stats.errand_noway : f.stats.errand_timeup)++;
    count_errand(f, f.door_button, open ? 1 : no_way ? 3 : 2);
    if (no_way) {
      f.door_avoid = f.door_ent;
      f.door_avoid_until = t + kDoorAvoid_s;
      f.reach_at = -1;  // where it can get to, worked out again without the door
    }
    f.door_button = -1;
    f.door_ent = -1;
    f.poke = -1;
    f.goal_node = -1;  // the goal planned again, through the door now open (or round it)
  }
  if (f.door_avoid >= 0 && t < f.door_avoid_until && door_resting(f, s, f.door_avoid))
    p.shut.push_back(f.door_avoid);
  if (f.door_round >= 0 && f.goal_node == f.door_round_goal && t < f.door_round_until &&
      door_resting(f, s, f.door_round))
    p.shut.push_back(f.door_round);
  // A shut one on the route planned: its button first.
  const sb::NavGraph& g = *p.g;
  for (size_t i = p.k; i + 1 < p.route.size(); i++) {
    const sb::NavNode& n = g.nodes[static_cast<size_t>(p.route[i])];
    int32_t mover = -1;
    for (int32_t j = 0; j < n.links; j++) {
      const sb::NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(j)];
      if (l.to == p.route[i + 1]) mover = l.mover;
    }
    if (mover < 0 || !door_resting(f, s, mover)) continue;
    for (size_t b = 0; b < f.button_spots.size(); b++) {
      const ButtonSpot& bs = f.button_spots[b];
      bool opens = false;
      for (const int d : bs.doors) opens |= d == mover;
      if (!opens || bs.node < 0 || (f.reach_at >= 0 && !f.reach.reached(bs.node))) continue;
      if (f.features[sb::Feature::errandworth]) {
        const ErrandWorth w = errand_worth(f, mover, bs, i);
        if (!w.pays) {
          // Round to this goal with the door shut, the goal planned again: off its routes while
          // it is the goal (another goal weighs the door again: the quad's only way may be it).
          f.door_round = mover;
          f.door_round_goal = p.route.back();
          f.door_round_until = t + kDoorAvoid_s;
          f.stats.errand_round++;
          count_errand(f, static_cast<int32_t>(b), 4);
          f.goal_node = -1;
          p.shut.push_back(mover);
          if (why) {
            why->decide("door_errand");
            why->fact("door", mover);
            why->fact("button", static_cast<double>(b));
            why->fact("round_s", w.round_s);
            why->fact("errand_s", w.errand_s);
            why->fact("goal_item", f.goal_item);
            why->choose("round", "the way round to the goal is quicker than its button's");
          }
          return;
        }
      }
      f.door_button = static_cast<int32_t>(b);
      f.door_ent = mover;
      f.door_until = t + kDoorErrand_s;
      f.poke = f.door_button;
      f.poke_until = f.door_until;
      f.stats.door_errands++;
      count_errand(f, f.door_button, 0);
      p.shut.push_back(mover);
      note("begin", "a shut door on the route planned: its button first", f.door_button, mover);
      return;
    }
  }
}

void field_errand(Fighter& f, const ge::shooterbots::BotView& s, double t, ge::ai::Why* why) {
  if (!fields_on(f) || f.door_button >= 0 || f.goal_item < 0) return;
  const int32_t goal = f.items[static_cast<size_t>(f.goal_item)].node;
  if (goal < 0) return;
  const sb::NavField& fl = sb::nav_field(*f.fields, goal, f.bot.pilot.pilot.set.jumper);
  sb::NavFieldWay way;
  if (!sb::nav_field_way(*f.fields, fl, f.field_node, way) || way.errand < 0 ||
      static_cast<size_t>(way.errand) >= f.button_spots.size())
    return;
  const ButtonSpot& bs = f.button_spots[static_cast<size_t>(way.errand)];
  int door = -1;
  for (const int d : bs.way_doors)
    if (door < 0 && door_resting(f, s, d)) door = d;
  if (door < 0) return;  // open already: the way on goes through
  f.door_button = way.errand;
  f.door_ent = door;
  f.door_until = t + kDoorErrand_s;
  f.poke = f.door_button;
  f.poke_until = f.door_until;
  f.stats.door_errands++;
  f.stats.field_errands++;
  count_errand(f, f.door_button, 0);
  if (why) {
    why->decide("door_errand");
    why->fact("door", door);
    why->fact("button", way.errand);
    why->fact("button_x", bs.at.x);
    why->fact("button_y", bs.at.y);
    why->fact("button_z", bs.at.z);
    why->fact("shoot", bs.shoot ? 1 : 0);
    why->fact("goal_item", f.goal_item);
    why->fact("way_s", way.time_s);
    why->choose("begin", "the goal's way off its field starts with this button");
  }
}

// (`bridgebutton`) A BRIDGE'S BUTTON ON THE WAY: the route planned steps onto a bridge still in
// that a button runs out (dm2's plates over the lava, off button 145): its button first, the
// bridge kept off the way there, then across once it is out (or the errand's time is up).
void bridge_errand(Fighter& f, double t) {  // NOLINT(readability-function-cognitive-complexity)
  constexpr double kBridgeErrandMost_s = 10;
  constexpr double kButtonRunMost_s = 8;  // a bridge's button this far off (its run) is gone to
  if (!f.features[sb::Feature::bridgebutton]) return;
  if (f.bridge_button >= 0) {
    const bool out = f.bridge_k >= 0 && !f.bridges[static_cast<size_t>(f.bridge_k)].in;
    if (!out && t < f.bridge_until) return;
    f.bridge_button = -1;
    f.bridge_k = -1;
    f.poke = -1;
    f.goal_node = -1;        // the goal planned again, across the bridge now out
    f.bridges_seen = false;  // its links open again (watch_bridges)
    return;
  }
  const sb::Pilot& p = f.bot.pilot.pilot;
  for (size_t i = p.k; i + 1 < p.route.size(); i++)
    for (size_t k = 0; k < f.bridges.size(); k++) {
      const Fighter::Bridge& br = f.bridges[k];
      // Only a bridge all the way in wants its button: one out or coming out is walked over.
      if (!br.in || br.floor || !br.down) continue;
      bool onto = false, from = false;
      for (const int32_t n : br.nodes) {
        onto = onto || n == p.route[i + 1];
        from = from || n == p.route[i];
      }
      if (!onto || from) continue;
      const int32_t b = bridge_button_of(f, k);
      if (b < 0 || f.reach_at < 0) continue;
      const int32_t bn = f.button_spots[static_cast<size_t>(b)].node;
      // Worth it only when the button is near (its run within kButtonRunMost_s) and the bridge's
      // near end is reached from it before the bridge goes back (dm2's red armour's bridge: its
      // button is where the bridge is not reached from).
      if (!f.reach.reached(bn) || f.reach.cost(bn) > kButtonRunMost_s) continue;
      const sb::NavRoute back = sb::nav_route(*p.g, bn, p.route[i], f.bot.pilot.pilot.search, 1);
      if (back.nodes.empty() || back.time_s > std::max(0.5f, br.wait - 0.5f)) continue;
      f.bridge_button = b;
      f.bridge_k = static_cast<int32_t>(k);
      f.bridge_until = t + kBridgeErrandMost_s;
      f.poke = b;
      f.poke_until = f.bridge_until;
      f.stats.bridge_errands++;
      f.bridges_seen = false;  // the bridge off the way to its button (watch_bridges)
      return;
    }
}

// (`noroute`) THE GOAL NO ROUTE LEADS TO. The goal's reach (fighter.cpp, `reach`) counts links the
// pilot's plan leaves off (a jump missed twice, a gap trick given up, a door found shut), so a goal
// can be chosen that the pilot has no route to: it stood idle on `no route` until the goal changed
// (dm2's red armour's ledge, its bridge in: 38 % of the time a bot went for it). Found idle that
// way at a think (the pilot had planned and failed since the last): a bridge still in on the way
// the map would give (no link shut) whose button a way reaches is run out first, as a person hits
// the button by the pit; else the item is set aside as a goal for kNoRouteRest_s and chosen again.
void noroute_watch(Fighter& f, sh::Vec3f me, double t, int32_t no_route_to, int32_t item,
                   ge::ai::Why* why) {
  constexpr double kNoRouteRest_s = 10;  // the item set aside this long
  constexpr double kBridgeErrand_s = 8;  // a bridge's button gone for at most this long
  sb::Pilot& p = f.bot.pilot.pilot;
  if (f.bridge_button >= 0) {
    const bool out = f.bridge_k >= 0 && !f.bridges[static_cast<size_t>(f.bridge_k)].in;
    if (!out && t < f.bridge_until) return;
    f.bridge_button = -1;
    f.bridge_k = -1;
    f.poke = -1;
    f.goal_node = -1;  // the goal planned again, over the bridge now out
  }
  // A rocket arena's search (knowledge.hpp `explore_node`) to a node the pilot finds no way to:
  // another node at the next think.
  if (f.arena_round && item < 0 && no_route_to >= 0 && no_route_to == f.explore_node) {
    f.explore_node = -1;
    f.goal_node = -1;
    return;
  }
  if (item < 0 || no_route_to < 0) return;
  f.stats.noroute++;
  const sb::NavGraph& g = *p.g;
  const int32_t from = sb::nav_nearest(g, me);
  int bridges_on = 0, buttons = 0;
  size_t way_n = 0;
  const auto note = [&](const char* chosen, const char* because) {
    if (!why) return;
    why->decide("noroute");
    why->fact("item", item);
    why->fact("to", no_route_to);
    why->fact("way", static_cast<double>(way_n));
    why->fact("bridges_in", bridges_on);
    why->fact("buttons", buttons);
    why->choose(chosen, because);
  };
  if (from >= 0) {
    // The way the pilot would plan with the bridges' links open: every door it bars and every link
    // it leaves off kept (pilot_plan.cpp `plan_way`), the bridges' shut links alone lifted.
    std::vector<int32_t> barred;
    for (const int32_t b : p.barred)
      if (b >= 0) barred.push_back(b);
    for (const int32_t b : p.shut)
      if (b >= 0) barred.push_back(b);
    std::vector<sb::NavExtraLink> cut = p.cut;
    for (size_t q = 0; q < p.gaps_off.size(); q++)
      if (p.gaps_off_s[q] > p.clock_s) cut.push_back(p.gaps_off[q]);
    const sb::NavRoute way =
        sb::nav_route(g, from, no_route_to, p.search, 1, barred, cut, p.set.jumper);
    way_n = way.nodes.size();
    for (size_t k = 0; k < f.bridges.size() && !way.nodes.empty(); k++) {
      const Fighter::Bridge& br = f.bridges[k];
      if (!br.in || br.floor) continue;
      bool on = false;
      for (const int32_t n : way.nodes)
        for (const int32_t bn : br.nodes) on = on || n == bn;
      if (!on) continue;
      bridges_on++;
      for (size_t b = 0; b < f.button_spots.size(); b++) {
        const ButtonSpot& bs = f.button_spots[b];
        bool runs = false;
        for (const int d : bs.doors) runs = runs || d == br.ent;
        if (runs) buttons++;
        if (!runs || bs.node < 0 || (f.reach_at >= 0 && !f.reach.reached(bs.node))) continue;
        f.bridge_button = static_cast<int32_t>(b);
        f.bridge_k = static_cast<int32_t>(k);
        f.bridge_until = t + kBridgeErrand_s;
        f.poke = f.bridge_button;
        f.poke_until = f.bridge_until;
        f.stats.bridge_errands++;
        note("bridge", "a bridge in on the way: its button first");
        return;
      }
    }
  }
  note("set-aside", "no route and no bridge's button to run one: another goal a while");
  f.noroute_item = item;
  f.noroute_until = t + kNoRouteRest_s;
  if (f.goal_item == item) {
    f.goal_item = -1;
    f.goal_node = -1;
  }
  f.decided_at = -1e9;  // chosen again now
}

}  // namespace ge::shooterbots::fighter_parts
