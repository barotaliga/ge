// A unit of Quake II's campaign played through (q2_unit.hpp).
//
// voice: agent (a lab's harness: its errors land in the lab's report; docs/architecture.md § Player
// text).
//
// ge:summary Quake II's unit played through: maps chained on one runner, the way, the record
// ge:keywords run_q2_unit q2 unit intermission map-change leader keys objectives digest
// ge:skill shooter bots
// ge:test tests/shooters_edge_q2_unit_test.cpp
#include "bot/q2/runs/q2_unit.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>

#include "bot/brain/blow_look.hpp"
#include "bot/brain/buttons.hpp"
#include "bot/brain/companion.hpp"
#include "bot/brain/features.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/shot_dodge.hpp"
#include "bot/brain/way_body.hpp"
#include "bot/brain/way_book.hpp"
#include "bot/brain/way_chart.hpp"
#include "bot/brain/way_flood.hpp"
#include "bot/brain/way_parts.hpp"
#include "bot/runs/pilot_run.hpp"
#include "shooterbots/aim.hpp"
#include "shooterbots/bot_arsenal.hpp"
#include "shooterbots/traits.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/games/q2/bots/q2_arsenal.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/server/messages.hpp"

namespace sb = ge::shooterbots;

namespace shooters_edge::bots {

namespace {

namespace sv = shooters_edge::server;

constexpr int kHz = 1000 / kPilotMsec;  // the rules' frames a second
constexpr int32_t kLava = 8;            // a liquid's contents (Q2Player::water_type)
constexpr double kPinned_s = 5;         // and one held fast by a train or a door for this long
constexpr double kCrushGap_s = 1;  // its crushes no further apart (a train's come twice a second)
constexpr double kBurned_s = 6;    // a god this long in lava is given a new start
constexpr int kSampleEvery = kHz / 5;  // frames between the track's points (0.2 s)

uint64_t fold(uint64_t h, uint32_t w) { return (h ^ w) * 1099511628211ull; }

uint64_t fold_f(uint64_t h, float f) {
  uint32_t b;
  std::memcpy(&b, &f, 4);
  return fold(h, b);
}

uint64_t fold_frame(uint64_t h, const sv::RulesCommon& s) {
  uint64_t t;
  std::memcpy(&t, &s.sv.time, 8);
  h = fold(fold(h, static_cast<uint32_t>(t)), static_cast<uint32_t>(t >> 32));
  const sv::WorldEntity& d = s.world.entities[1];
  h = fold_f(fold_f(fold_f(h, d.origin.x), d.origin.y), d.origin.z);
  h = fold_f(fold_f(h, d.view_angles.x), d.view_angles.y);
  h = fold_f(h, d.health);
  return fold(h, static_cast<uint32_t>(s.sv.num_edicts));
}

// The map name a level change asks for, as the loader reads it: no unit mark, no spawn point.
std::string bare(const std::string& asked) {
  std::string m = asked;
  if (!m.empty() && m[0] == '*') m.erase(0, 1);
  if (const size_t d = m.find('$'); d != std::string::npos) m.resize(d);
  return m;
}

// The start he comes in at on `to` from the map `from`: the one named after it, else the one
// `from`'s change to `to` names, the change its chart leads to when several do (mine2 names three
// ways into mine3 and none after itself: he was put in a corner shut off until the bridge falls).
// With several and a chart that leads by none of them, `from` as it is: the map's own start.
std::string place_in(const UnitOptions& opt, const std::string& from, const std::string& to) {
  void* const ctx = opt.gear_ctx != nullptr ? opt.gear_ctx : opt.load_ctx;
  constexpr float kChartNear = 256;  // the chart's way out is one of them this near it
  const std::vector<Q2ComingIn> ins = q2_coming_in(opt.load, ctx, from, to);
  const auto same = [&](const Q2ComingIn& in) { return in.place == from; };
  if (ins.empty() || std::any_of(ins.begin(), ins.end(), same)) return from;
  std::vector<std::string> faults;
  const std::vector<sb::ChartStop> stops = sb::way_chart_read(sb::built_in_way("q2", from), faults);
  if (ins.size() == 1) return ins.front().place;
  if (stops.empty()) return from;
  const auto off = [&](const Q2ComingIn& in) {
    const sh::Vec3f& e = stops.back().at;
    const float x = in.at.x - e.x, y = in.at.y - e.y, z = in.at.z - e.z;
    return x * x + y * y + z * z;
  };
  const auto best = std::min_element(ins.begin(), ins.end(),
                                     [&](const auto& a, const auto& b) { return off(a) < off(b); });
  return off(*best) < kChartNear * kChartNear ? best->place : from;
}

// A pilot with no way to his goal this long forgets the links he gave up on, s.
constexpr double kForgetFailed_s = 3;

// What he is shooting out of his way (way_break): its entity row and since when, and those he
// has given up on.
struct Breaking {
  int at = -1;
  double held_since = 0;          // his keys down and hardly moving since then
  double since = 0, last = -1e9;  // when he began on it, and when he last was at it
  struct Left {
    int thing;
    bool body;
    ge::shooter::Vec3f from;
  };
  std::vector<Left> left;  // shot at too long, and where he stood
};

// A bot of the party: the leader first, then his partners (UnitOptions::partners).
struct Bot {
  Fighter f;
  WayThrough way;
  Wedge wedge;
  Breaking breaking;
  sh::MoveCmd cmds[3];
  // His own packets' count: one count shared by a party read as two packets lost each time, and the
  // two older commands were run again with the new one, three moves a frame for each of them.
  uint32_t sequence = 0;
  sb::BlowKick blow;           // which side he is hit from
  double no_route_since = -1;  // the pilot with a goal and no way to it since, s
};

struct OnMap {
  std::unique_ptr<MapNav> nav;
  std::vector<Bot> bots;
  sb::Party party;  // the map's work split among them (party.hpp)
  std::vector<sb::PartyMember> members;
};

bool enter(OnMap& m, const sv::RulesRunner& r, const sv::MapSpec& map, const UnitOptions& opt,
           int entered, const std::vector<std::string>& been, const std::vector<std::string>& used,
           UnitMap& um, std::string& error) {
  const sv::RulesCommon& s = *r;
  m.nav = std::make_unique<MapNav>();
  m.nav->hatch_drops = true;  // its floor doors open drops, its flooded ways are swum in a breath
  m.nav->move = q2_nav_move(0);
  // The map's own pull (space's 100): its jumps are proven at it.
  m.nav->move.gravity = s.sv.set.move.gravity;
  m.nav->hatch_drops = true;  // the campaign's floor doors open drops (map_nav.hpp)
  if (!build_map_nav(s, map, built_map_book(), "info_player_start", *m.nav, error,
                     q2_campaign_nav_settings()))
    return false;
  MapNav& nav = *m.nav;
  um.name = map.name;
  um.lo = nav.graph.lo;
  um.hi = nav.graph.hi;
  for (const sb::NavNode& n : nav.graph.nodes) um.nodes.push_back(n.origin);
  const std::string entities = map.entities.empty() ? map.brushes->entity_text : map.entities;
  sv::MapSpec spec = map;
  spec.entities = entities;
  const int n = 1 + static_cast<int>(opt.partners.size());
  m.bots.clear();
  m.bots.resize(static_cast<size_t>(n));
  m.party = {};
  m.members.clear();
  for (int k = 0; k < n; k++) {
    Bot& b = m.bots[static_cast<size_t>(k)];
    Fighter& f = b.f;
    const sb::AimSkill skill = k == 0 ? opt.skill : opt.partners[static_cast<size_t>(k) - 1];
    f.features = sb::features_of(skill);
    fighter_init(f, nav.graph, s, k, entities.c_str(), skill,
                 sb::traits_of(skill, sb::Temper::balanced), kHz,
                 opt.seed + 31u * static_cast<uint32_t>(entered) + 7919u * static_cast<uint32_t>(k),
                 q2_arsenal(opt.pack));
    sb::exits_init(f, nav.graph, s, entities.c_str(), &spec);  // the exits' boxes from the map's
    f.bot.yaw = s.world.entities[static_cast<size_t>(k) + 1].view_angles.y;
    f.bot.pilot.world = &nav.world;
    if (nav.swim.leading > 0) f.swim = &nav.swim;
    f.trap = &nav.trap;
    f.wet = &nav.wet;
    f.dry_pockets = false;                    // the way through leaves a pocket by its doors
    f.bot.pilot.pilot.set.under_plat = true;  // a raised lift is waited for out from under it
    f.bot.pilot.pilot.set.board_free = true;  // the movers are in none of the guards' traces
    f.bot.pilot.pilot.set.swim_waits = opt.swim_waits;  // a parked lift waited for in the water
    // The way through keeps its own doors and buttons (way_through.hpp), not `locked`'s.
    f.features.set(sb::Feature::locked, false);
    f.features.set(sb::Feature::pressface, true);  // a button set in a wall, from its face
    f.features.set(sb::Feature::shotplace, true);  // a shot button, from where it is seen
    f.range_fall = true;                           // weapons judged for monsters at range
    f.items_once = true;
    f.ledge_guard = true;                    // a fall off a climb costs the whole climb
    f.bot.pilot.pilot.set.lip_walk = 0.5f;   // a beam walked, not run
    f.bot.pilot.pilot.set.fall_walk = 0.6f;  // and an open climb, whose turns a run misses
    hunt_init(f, s);
    b.way.been = been;
    b.way.used = used;
    b.way.complete = opt.complete;
    b.way.complete_until = s.sv.time + opt.map_seconds * 0.75;
    if (opt.complete) way_complete_init(f, nav, s, spec);
    way_init(b.way, f, nav, s, spec);
    if (opt.plan && k == 0) b.way.log = &um.plan;
    if (opt.complete) way_chart_load(b.way, f, nav, "q2", map.name, opt.ways);
    if (!opt.beside || k > 0) m.members.push_back({&b.way, k + 1, true});
  }
  for (const WayStep& st : m.bots[0].way.steps) {
    if (way_exit(st)) um.exits.push_back((st.lo + st.hi) * 0.5f);
    if (st.kind == WayKind::key) {
      um.keys++;
      um.keys_at.push_back((st.lo + st.hi) * 0.5f);
    }
  }
  return true;
}

// GLASS IN HIS WAY: a pane that breaks (a `func_explosive` that takes blows) stops him as a wall
// does, though his nav, built of the world's brushes, runs through it. The nearest live one within
// `kBreakReach` that his eye sees is shot: the view on its nearest point, fire held. Barrels are
// left alone (their blast hurts him), and a crate a trigger blows up. A body lying as scenery
// (`misc_deadsoldier`) is solid to him too, and his nav runs over it: one within `kBodyReach` that
// his box, carried `kBodyAhead` along the move he means, would meet is shot to pieces (base2's by
// the south pool held him against it for good; base3's behind a wall beside his way, shot at from
// where he stood, held him there for good). True while he shoots.
// So is a mad prisoner (`misc_insane`) who stands where he means to walk: lab's keeps to a doorway
// 32 units from its jambs for good, and nobody can pass him.
// And a dead monster caught on the edge of the lift he rides, half over its shaft (bunk1's, by the
// doorway halfway up: the lift met it and turned back each time, for good).
// One shot at for kBreakGiveUp_s that still stands (a body some weapon will not mark) is let be
// for good, and he steps round it (base2's by the trench, the second time through). A pane is let
// be from there only: his eye saw it where his gun, held lower, met the sill, and kBreakAgain off
// he shoots at it again (city2's low window by the pipes, given up on from the floor under it).
// None of it with a monster in his sight to fight (`in_fight`), unless the thing holds him: bunk1's
// panes in its guard room had him stood still five seconds each, three soldiers' guns on him.
constexpr float kBreakReach = 192;
constexpr float kBurstReach = 448;
constexpr float kBodyReach = 80;
constexpr float kBodyAhead = 32;
constexpr double kBreakGiveUp_s = 5;
constexpr double kBreakGap_s = 0.5;  // off it for longer he begins anew
constexpr float kBreakAgain = 64;
constexpr float kBodyStep = 18;      // a step he walks up, units
constexpr float kBodyHeld = 40;      // slower than this with his keys down, units a second
constexpr double kBodyHeld_s = 0.6;  // for this long: he hangs on what lies there
constexpr float kOnLift = 8;         // his feet this near a lift's top: he rides it

// Whether a monster he aims at is in his sight.
bool in_fight(const Fighter& f, const sv::RulesCommon& s) {
  if (!f.bot.aiming || f.bot.target <= s.sv.set.maxclients) return false;
  return std::any_of(f.bot.senses.contacts.begin(), f.bot.senses.contacts.end(),
                     [&](const sb::Contact& c) { return c.ent == f.bot.target && c.visible; });
}

// Whether the weapon in the player's hand bursts where it lands.
bool throws_blasts(const sv::Q2Server& q, int slot) {
  const int w = q.players[static_cast<size_t>(slot)].hand.weapon;
  return w == int(sv::SqWeapon::hand_grenade) || w == int(sv::SqWeapon::grenade_launcher) ||
         w == int(sv::SqWeapon::rocket_launcher) || w == int(sv::SqWeapon::phalanx) ||
         w == int(sv::SqWeapon::bfg);
}

// One with barrels before it is shot at from out of their blast, as far off as kBurstReach: too
// near, he backs off first (power1's wall behind five of them).
bool way_break(const sv::Q2Server& q, const sv::RulesCommon& s, int ent, Breaking& br, double now,
               const Fighter& f, sh::MoveCmd& cmd) {
  const sh::Vec3f me = s.world.entities[static_cast<size_t>(ent)].origin;
  const sh::Vec3f eye = me + sh::Vec3f{0, 0, 22};
  // Where the move he means carries his box (the keys on his view's yaw).
  const sh::ViewAxes ax = sh::angle_vectors({0, cmd.angles.y, 0});
  sh::Vec3f wish = ax.forward * cmd.forward + ax.right * cmd.side;
  wish.z = 0;
  const bool moving = sh::normalize(wish) > 0;
  const sh::Vec3f run = s.world.entities[static_cast<size_t>(ent)].velocity;
  if (!moving || run.x * run.x + run.y * run.y > kBodyHeld * kBodyHeld) br.held_since = now;
  const bool held = now - br.held_since > kBodyHeld_s;
  if (in_fight(f, s) && !held) return false;
  const sh::Vec3f ahead = me + wish * kBodyAhead;
  const sh::Vec3f box_lo{std::min(me.x, ahead.x) - 16, std::min(me.y, ahead.y) - 16, me.z - 24};
  const sh::Vec3f box_hi{std::max(me.x, ahead.x) + 16, std::max(me.y, ahead.y) + 16, me.z + 32};
  const sv::Q2Entity* lift = nullptr;  // the one he stands on
  for (const sv::Q2Entity& e : q.entities)
    if (e.classname == "func_plat" && !e.gone && me.x > e.origin.x + e.mins.x &&
        me.x < e.origin.x + e.maxs.x && me.y > e.origin.y + e.mins.y &&
        me.y < e.origin.y + e.maxs.y && std::abs(me.z - 24 - (e.origin.z + e.maxs.z)) < kOnLift)
      lift = &e;
  const auto caught = [&](const sv::Q2Entity& e) {
    if (lift == nullptr || !e.box || e.gone || e.health > 0 || !e.classname.starts_with("monster_"))
      return false;
    const sh::Vec3f lo = lift->origin + lift->mins, hi = lift->origin + lift->maxs;
    return e.origin.x + e.maxs.x > lo.x && e.origin.x + e.mins.x < hi.x &&
           e.origin.y + e.maxs.y > lo.y && e.origin.y + e.mins.y < hi.y &&
           e.origin.z + e.maxs.z > hi.z + kOnLift;
  };
  int best = -1;
  float nearest = kBurstReach;
  sh::Vec3f aim;
  bool among = false;  // barrels before it, and he in their blast
  for (size_t i = 0; i < q.entities.size(); i++) {
    const sv::Q2Entity& e = q.entities[i];
    const bool prisoner = e.classname == "misc_insane" && e.box && !e.gone && e.health > 0;
    const bool body = prisoner || (e.classname == "misc_deadsoldier" && e.box && !e.gone);
    // One only named (a crate a trigger blows up, base3's by its first hall) takes no blows.
    const bool named_only = (e.spawnflags & 1) == 0 && !e.targetname.empty();
    if (std::any_of(br.left.begin(), br.left.end(), [&](const Breaking::Left& l) {
          return l.thing == static_cast<int>(i) &&
                 (l.body || sh::length(l.from - me) < kBreakAgain);
        }))
      continue;
    const bool stuck = caught(e);
    if (!body && !stuck &&
        (e.classname != "func_explosive" || e.gone || e.hidden || !e.solid || e.health <= 0 ||
         e.health >= sb::kToughPane || named_only))
      continue;
    const sh::Vec3f lo = e.origin + e.mins, hi = e.origin + e.maxs;
    // A dead soldier low enough to step onto is walked over, as people do, unless he hangs on it
    // (base1: he stopped four seconds on each to shoot it apart, a live soldier firing at him).
    if (body && !prisoner && !stuck && !held && hi.z - (me.z - 24) <= kBodyStep) continue;
    // (One he is at stays his over the commands his keys are up for: he took his launcher out
    // again.)
    const bool at_it = static_cast<int>(i) == br.at && now - br.last < kBreakGap_s;
    if (body && !at_it &&
        (!moving || box_hi.x <= lo.x || box_lo.x >= hi.x || box_hi.y <= lo.y || box_lo.y >= hi.y ||
         box_hi.z <= lo.z || box_lo.z >= hi.z))
      continue;  // not in the way he means to go
    // Its nearest point to his eye, kept 4 units inside its edges so the line meets its face.
    const auto in = [](float v, float a, float b) {
      return std::clamp(v, std::min(a + 4, (a + b) * 0.5f), std::max(b - 4, (a + b) * 0.5f));
    };
    const sh::Vec3f p{in(eye.x, lo.x, hi.x), in(eye.y, lo.y, hi.y), in(eye.z, lo.z, hi.z)};
    const float d = sh::length(p - eye);
    if (d >= nearest || (body && d >= kBodyReach)) continue;
    sh::Vec3f way = p - eye;
    sh::normalize(way);
    const ge::classic::Q2Trace t =
        sv::map_trace(q, eye, {}, {}, p + way * 8,
                      sh::kSqSolid | sh::kSqWindow | (body ? sh::kSqMonster : 0) |
                          (stuck ? sh::kSqMonster | sh::kSqDeadMonster : 0),
                      -1);
    if (t.fraction >= 1 || t.entity != sv::map_row(static_cast<int>(i))) continue;  // not seen
    bool blast = false;
    if (!sb::burst_before(f, s, ent, eye, p, blast) && d >= kBreakReach) continue;
    among = blast;
    best = static_cast<int>(i);
    nearest = d;
    aim = p;
  }
  if (best < 0) return false;
  if (best != br.at || now - br.last > kBreakGap_s) {
    br.at = best;
    br.since = now;
  } else if (now - br.since > kBreakGiveUp_s) {
    const bool pane = q.entities[static_cast<size_t>(best)].classname == "func_explosive";
    br.left.push_back({best, !pane, me});
    br.at = -1;
    return false;
  }
  br.last = now;
  float yaw = 0, pitch = 0;
  sh::aim_angles(eye, aim, yaw, pitch);
  cmd.angles = {pitch, yaw, 0};
  cmd.forward = cmd.side = 0;
  if (among) {
    if (!sb::step_off_bursts(f, s, ent, cmd)) return false;
    cmd.buttons &= ~sh::kButtonAttack;
    return true;
  }
  // Not with a launcher in hand: its blast this near throws him off what he stands on (mine4's
  // ledge over the lava, a dead soldier lying on it). The first weapon, which he always has.
  if (throws_blasts(q, ent - 1)) {
    cmd.impulse = 1;
    cmd.buttons &= ~sh::kButtonAttack;
    return true;
  }
  // And the one in hand kept: the fight's own choice had the launcher out again before a shot was
  // fired, back and forth till the crate was given up on (fact1's, a gladiator behind them).
  cmd.impulse = 0;
  cmd.buttons |= sh::kButtonAttack;
  return true;
}

// What the level counts: its objectives, secrets and monsters.
void count(const sv::Q2Server& q, UnitMap& um) {
  um.goals = q.goals;
  um.goals_found = q.goals_found;
  um.secrets = q.secrets;
  um.secrets_found = q.secrets_found;
  um.monsters = q.monsters_total;
  um.killed = q.monsters_killed;
}

// The party's lines for the frames file (UnitOptions::frames), read to see what holds someone.
void write_frames(std::FILE* out, const UnitMap& um, double t, const sv::RulesCommon& s,
                  const std::vector<Bot>& bots) {
  for (size_t k = 0; k < bots.size(); k++) {
    const sv::WorldEntity& e = s.world.entities[k + 1];
    const Bot& b = bots[k];
    const sh::MoveCmd& c = b.cmds[2];
    const sb::Pilot& p = b.f.bot.pilot.pilot;
    std::fprintf(
        out,
        "%s %.1f b%zu at %.0f %.0f %.0f v %.0f %.0f %.0f hp %.0f cmd %.0f %.0f %d %d %d %d "
        "%s %zu/%zu goal %d swim %d by %s | %s | want %.0f %.1f %.1f %s | next",
        um.name.c_str(), t, k, static_cast<double>(e.origin.x), static_cast<double>(e.origin.y),
        static_cast<double>(e.origin.z), static_cast<double>(e.velocity.x),
        static_cast<double>(e.velocity.y), static_cast<double>(e.velocity.z),
        static_cast<double>(e.health), static_cast<double>(c.angles.x),
        static_cast<double>(c.angles.y), c.forward, c.side, c.up, c.buttons,
        sb::pilot_mode_name(p.mode), p.k, p.route.size(), b.f.goal_node, b.f.swimming ? 1 : 0,
        b.f.keys_by, p.because != nullptr ? p.because : "", p.wanted[0], p.wanted[1], p.wanted[2],
        (e.flags & sh::kFlagOnGround) != 0 ? "ground" : "air");
    for (size_t i = p.k; p.g != nullptr && i < p.route.size() && i < p.k + 3; i++) {
      const sh::Vec3f& o = p.g->nodes[static_cast<size_t>(p.route[i])].origin;
      std::fprintf(out, " (%.0f %.0f %.0f)", static_cast<double>(o.x), static_cast<double>(o.y),
                   static_cast<double>(o.z));
    }
    if (b.f.lost_to >= 0 && p.g != nullptr) {  // off the graph or in a pool: the node he makes for
      const sh::Vec3f& o = p.g->nodes[static_cast<size_t>(b.f.lost_to)].origin;
      std::fprintf(out, " | lost to (%.0f %.0f %.0f) reach %d of %zu", static_cast<double>(o.x),
                   static_cast<double>(o.y), static_cast<double>(o.z), b.f.reach_n,
                   p.g->nodes.size());
    }
    std::fputc('\n', out);
  }
}

}  // namespace

UnitReport run_q2_unit(const UnitOptions& opt) {
  UnitReport r;
  if (opt.load == nullptr) {
    r.error = "run_q2_unit: no map loader; next: pass UnitOptions::load";
    return r;
  }
  std::unique_ptr<std::FILE, int (*)(std::FILE*)> frames_out(
      opt.frames.empty() ? nullptr : std::fopen(opt.frames.c_str(), "a"), &std::fclose);
  if (!opt.frames.empty() && frames_out == nullptr) {
    r.error = "run_q2_unit: cannot write the frames file " + opt.frames +
              "; next: pass --frames=<a path in a folder that exists>";
    return r;
  }
  // He takes a turned view as his own (the start spot's angle, a teleport's), as the window's
  // player does: else the spot's turn stays added to every view he sends, and his moves and shots
  // go that much off the way he means.
  // Gear on arrival, worked out first: the loader keeps only the map it read last.
  sv::SqBody gear;
  if (!opt.before.empty() &&
      !q2_arrival_body(opt.load, opt.gear_ctx != nullptr ? opt.gear_ctx : opt.load_ctx, opt.pack,
                       opt.game_skill, opt.before, gear, r.gear, r.error)) {
    r.error = "run_q2_unit: gear on arrival: " + r.error;
    return r;
  }
  // He comes in at the start named after `first`'s `$`, as by the exit that names it.
  std::string place;
  if (const size_t d = opt.first.find('$'); d != std::string::npos)
    place = place_in(opt, opt.first.substr(d + 1), bare(opt.first));
  sv::Q2ServerOptions so;
  so.clients_take_view = true;
  so.pack = opt.pack;
  sv::RulesRunner rules = sv::q2_runner(sv::make_q2_server(so));
  rules.console("deathmatch 0");
  // A party plays co-op (the rules' `coop` 1), each bot a client of its own.
  rules.console(opt.partners.empty() ? "coop 0" : "coop 1");
  rules.console("skill " + std::to_string(opt.game_skill));
  sv::MapSpec map;
  if (!opt.load(opt.load_ctx, bare(opt.first), map, r.error)) {
    r.error = "run_q2_unit: " + opt.first + ": " + r.error;
    return r;
  }
  if (!rules.start(map, r.error)) {
    r.error = "run_q2_unit: " + opt.first + ": " + r.error;
    return r;
  }
  if (opt.first.find('$') != std::string::npos) sv::q2_of(rules)->spawn_name = place;
  rules.connect(0, "player", false, false);
  for (size_t k = 0; k < opt.partners.size(); k++)
    rules.connect(static_cast<int>(k) + 1, "partner" + std::to_string(k + 1), false, false);
  const int n = 1 + static_cast<int>(opt.partners.size());
  std::vector<sh::Packet> packets(static_cast<size_t>(n));
  sv::Q2Server* q = sv::q2_of(rules);
  // The gun centred, as `sebot` holds it on a server (bot/q2/squad_q2.cpp).
  for (size_t k = 0; k < static_cast<size_t>(n); k++) q->clients[k].userinfo = {{"hand", "2"}};
  if (!opt.before.empty()) {  // he arrives with it, his best weapon in hand
    sv::Q2Player& p = q->players[0];
    p.body = gear;
    p.health = static_cast<float>(gear.health);
    sv::sq_choose(p.hand, p.body, sv::sq_best_weapon(p.body));
    r.arrived = q2_gear_text(p.body, opt.pack);
  }
  uint64_t h = 1469598103934665603ull;
  // The maps played before this one, the last one last: on the first, those a playthrough plays
  // before it (`before`) and the one `first` names after its `$` (a start as if arrived from there,
  // `base2$base1`), then each one he leaves.
  std::vector<std::string> been = opt.before;
  std::map<std::string, std::vector<std::string>> used;  // the exits taken, by map
  if (const size_t d = opt.first.find('$'); d != std::string::npos) {
    std::erase(been, opt.first.substr(d + 1));
    been.push_back(opt.first.substr(d + 1));
  }
  if (!opt.from.empty()) been.push_back(opt.from);
  for (int mi = 0; mi < opt.maps; mi++) {
    OnMap m;
    UnitMap um;
    if (!enter(m, rules, map, opt, mi, been, used[map.name], um, r.error)) {
      r.error = "run_q2_unit: " + map.name + ": " + r.error;
      return r;
    }
    for (int k = 0; k < n; k++) q->players[static_cast<size_t>(k)].god = opt.god;
    for (int k = 0; k < n; k++) {
      const sv::SqBody& body = q->players[static_cast<size_t>(k)].body;
      bool& carried = m.bots[static_cast<size_t>(k)].way.keys_carried;
      for (int i = 0; i < sv::kSqItemCount; i++)
        carried = carried || (sv::kSqItems[i].kind == sv::SqKind::key && body.counts[i] > 0);
    }
    um.party.assign(static_cast<size_t>(n) - 1, {});
    const int helped = q->help_changed;
    const int frames = static_cast<int>(opt.map_seconds * kHz);
    int frame = 0;
    bool changed = false, died = false;
    int health =
        q->world.entities[1].health > 0 ? static_cast<int>(q->world.entities[1].health) : 0;
    std::vector<bool> took(m.bots[0].way.steps.size(), false);
    sb::PartyOptions people;
    int64_t helper_near = 0, helper_counted = 0;
    std::vector<sb::PartyHeld> held(static_cast<size_t>(n)), held_after = held;
    sb::PartyHealTally heals;
    std::vector<sb::PartyStrand> strands(static_cast<size_t>(n));
    std::vector<double> burning_s(static_cast<size_t>(n), -1);  // in lava since (-1 out of it)
    std::vector<double> pinned_s(static_cast<size_t>(n), -1);   // held up a mover since (-1: not)
    std::vector<sb::PartyDoorOut> door_outs(static_cast<size_t>(n));
    std::vector<const sb::Fighter*> lift_fighters(static_cast<size_t>(n));
    std::vector<int> lift_ents(static_cast<size_t>(n));
    std::vector<uint8_t> lift_hold;
    for (; frame < frames && !changed; frame++) {
      const sv::RulesCommon& s = *rules;
      const double t = s.sv.time;
      // The party splits the map's work between the bots (party.hpp).
      if (n > 1) {
        for (sb::PartyMember& pm : m.members)
          pm.alive = s.world.entities[static_cast<size_t>(pm.ent)].health > 0;
        if (opt.beside) {  // round him, a person's stand-in (party.hpp)
          people.humans.assign(1, s.world.entities[1].origin);
          people.facing.assign(1, s.world.entities[1].view_angles.y);
          people.leash = sb::kPartyLeash;
          people.exit_held = true;
          const sb::PartyHeld lh = sb::party_held(s, 1);
          people.health.assign(1, lh.health);
          people.armour.assign(1, lh.armour);
        }
        sb::party_share(m.party, m.members, *m.nav, s, people);
      }
      for (int k = 0; k < n; k++) {
        Bot& b = m.bots[static_cast<size_t>(k)];
        const int me = k + 1;
        const int64_t plans = b.way.stats.plans;
        const int left =
            opt.beside && opt.share_heals && k > 0 ? sb::party_leave_items(b.f, s, me, people) : 0;
        way_plan(b.way, b.f, *m.nav, s, me, t);
        if (b.way.boxed) way_break_out(b.way, *m.nav, s, me, t);
        if (left > 0 && b.way.stats.plans != plans) um.helper_left_items++;
        if (opt.beside && k > 0 && sb::party_stay(b.f, *m.nav, s, me, people) &&
            b.way.stats.plans != plans)
          um.helper_stays++;
        b.cmds[0] = b.cmds[1];
        b.cmds[1] = b.cmds[2];
        // A view the rules turned (a spawn, a teleporter) is his to start from.
        const bool forced = q->players[static_cast<size_t>(k)].forced;
        if (forced) b.f.bot.yaw = s.sv.edicts[static_cast<size_t>(me)].v_angle.y;
        // A pilot with no way to the goal the way through found one to has given up on a link it
        // needs (a jump missed twice, out of the water or under a monster): after a while those
        // links are forgotten and tried again, as a person tries a jump once more.
        {
          sb::Pilot& pp = b.f.bot.pilot.pilot;
          if (pp.mode == sb::PilotMode::idle && pp.route.empty() && !pp.failed.empty()) {
            if (b.no_route_since < 0) b.no_route_since = t;
            if (t - b.no_route_since >= kForgetFailed_s) {
              pp.failed.clear();
              pp.cut.clear();
              b.no_route_since = -1;
              um.forgot++;
            }
          } else {
            b.no_route_since = -1;
          }
        }
        const sv::Q2Player& him = q->players[static_cast<size_t>(k)];
        sh::Vec3f hit_from;  // as his client's view, kicked, tells him
        if (b.blow.read(him.health + float(him.body.armour_count),
                        s.world.entities[static_cast<size_t>(me)].origin,
                        s.world.entities[static_cast<size_t>(me)].velocity, him.view_angles.y,
                        him.seen.kick, hit_from))
          b.f.hurt_from.push_back(hit_from);
        b.cmds[2] = fighter_command(b.f, s, k, kPilotMsec);
        const sh::MoveCmd his = b.cmds[2];
        way_dive(b.way, *m.nav, s, me, b.cmds[2]);
        way_reach_in(b.way, *m.nav, s, me, b.cmds[2]);
        // Not on a jump's run or in the air: shooting turns him off it and stops him short (lab's
        // broken walk over the pool, a pane behind him in sight: he fell in for good).
        const sb::PilotMode at = b.f.bot.pilot.pilot.mode;
        const bool leaping =
            at == sb::PilotMode::run_up || at == sb::PilotMode::jump || at == sb::PilotMode::air;
        if (!leaping && way_break(*q, s, me, b.breaking, t, b.f, b.cmds[2])) {
          um.breaks++;
          b.f.bot.yaw = b.cmds[2].angles.y;  // he turned to it: his keys follow his view
        } else if (b.f.stepped_clear) {
          // Out of the way of a train first (mover_dodge.hpp): what he was at waits.
        } else if (way_flood_out(b.way, *m.nav, s, me, b.cmds[2]) ||
                   way_touch(b.way, s, me, b.cmds[2]) || way_take(b.way, b.f, s, me, b.cmds[2])) {
          um.touches++;
          b.f.bot.yaw = b.cmds[2].angles.y;  // he turned to it: his keys follow his view
        } else if (!way_body(b.way.body, b.f, s, me, t, b.cmds[2])) {
          // A climber is held to the ladder by his pilot: a shove aside takes him off it.
          const sb::Pilot& bp = b.f.bot.pilot.pilot;
          if (!bp.climbing) unwedge(b.wedge, b.f, s, me, t, b.cmds[2], way_held(bp), &b.way);
          if (way_edge(*m.nav, b.f, s, me, b.cmds[2])) um.edges++;
          way_hold_on_mover(b.way, m.nav->graph, b.f, s, me, b.cmds[2]);
        }
        if (opt.beside && k > 0 && sb::party_give_way(*m.nav, s, me, people.humans, b.cmds[2]))
          um.helper_gave_way++;
        if (opt.beside && k > 0 && exits_keep_off(b.f, s, me, b.cmds[2])) um.helper_exits_turned++;
        // Out of the field of a door he holds open (party.hpp).
        if (opt.beside && k > 0) {
          sb::PartyDoorOut& dout = door_outs[static_cast<size_t>(k)];
          const int64_t was = dout.steps;
          sb::party_clear_door(dout, b.f, me, *m.nav, s, b.cmds[2]);
          um.helper_door_steps += dout.steps - was;
        }
        beams_keep(b.f.beams, s, me, t, his, b.cmds[2]);
        // Stuck where nothing leads out: a new start, as a person asks for one (party.hpp).
        if (opt.beside && opt.unstick && k > 0 &&
            sb::party_stranded(strands[static_cast<size_t>(k)], b.f, *m.nav, s, me, t, people)) {
          rules.client_command(k, "kill");
          um.helper_strand_kills++;
        }
        // The leader where his way ran out (party.hpp). Alone his death ends the map: left there.
        if (opt.unstick && k == 0 && n > 1 &&
            sb::party_leader_stranded(strands[0], b.way.boxed_at, s, me, t)) {
          rules.client_command(k, "kill");
          um.leader_strand_kills++;
        }
        // A new start is a mortal one (the kill takes god off): his god is given back.
        if (q->players[static_cast<size_t>(k)].alive)
          q->players[static_cast<size_t>(k)].god = opt.god;
        // God in lava burns for good (boss1's pit, fact2's pool: no way out of either); a person
        // dies in it and comes back, so after kBurned_s of it he does too. Alone his death ends the
        // map: left as he is.
        const bool burning = opt.god && n > 1 && s.sv.edicts[static_cast<size_t>(me)].health > 0 &&
                             q->players[static_cast<size_t>(k)].water_level > 0 &&
                             (q->players[static_cast<size_t>(k)].water_type & kLava) != 0;
        double& since = burning_s[static_cast<size_t>(k)];
        since = !burning ? -1 : since < 0 ? t : since;
        if (burning && t - since >= kBurned_s) {
          rules.client_command(k, "kill");
          um.lava_kills++;
          since = -1;
        }
        // A mover that would have crushed him is held up by a god for good (mine4's digging train;
        // its ore carts, two run together, a leader in both: 90 s): spared kPinned_s on end, he
        // starts anew too.
        {
          const sv::Q2Player& qp = q->players[static_cast<size_t>(k)];
          double& pin = pinned_s[static_cast<size_t>(k)];
          const bool held_fast =
              opt.god && n > 1 && qp.alive && q->level_time - qp.crush_spared_at <= kCrushGap_s;
          pin = !held_fast ? -1 : pin < 0 ? t : pin;
          if (held_fast && t - pin >= kPinned_s) {
            rules.client_command(k, "kill");
            um.pinned_kills++;
            pin = -1;
          }
        }
        // A turned view is taken as sent, whatever else turned him this step: the rules let go of
        // the turn only when the command's view is the one they set (a helper at a co-op spot
        // facing back, else ever turned half round from what he sends).
        if (forced) b.cmds[2].angles = s.sv.edicts[static_cast<size_t>(me)].v_angle;
        // The intermission: a button now and then leaves for the next map.
        if (q->intermission_at > 0) b.cmds[2].buttons = (frame & 8) ? sh::kButtonAttack : 0;
        sh::Packet& pk = packets[static_cast<size_t>(k)];
        pk.client = k;
        pk.sequence = ++b.sequence;
        for (int i = 0; i < 3; i++) pk.cmds[i] = b.cmds[i];
      }
      // A lift taken one at a time (party.hpp): the others hold back from it.
      if (n > 1 && opt.lift_turns) {
        for (int k = 0; k < n; k++) {
          lift_fighters[static_cast<size_t>(k)] = &m.bots[static_cast<size_t>(k)].f;
          lift_ents[static_cast<size_t>(k)] = k + 1;
        }
        sb::party_lift_turns(lift_fighters, lift_ents, *m.nav, s, lift_hold);
        for (int k = 0; k < n; k++) {
          if (!lift_hold[static_cast<size_t>(k)]) continue;
          sb::party_hold_back(m.bots[static_cast<size_t>(k)].cmds[2]);
          packets[static_cast<size_t>(k)].cmds[2] = m.bots[static_cast<size_t>(k)].cmds[2];
          um.lift_holds++;
        }
      }
      for (int k = 0; opt.beside && k < n; k++)
        held[static_cast<size_t>(k)] = sb::party_held(s, k + 1);
      rules.frame(packets.data(), n);
      sv::clear_frame(rules.common->out);
      if (opt.beside) {  // what heals, taken by whom (party.hpp)
        for (int k = 0; k < n; k++) held_after[static_cast<size_t>(k)] = sb::party_held(s, k + 1);
        sb::party_heal_tally(heals, held, held_after);
      }
      h = fold_frame(h, s);
      const int now =
          s.world.entities[1].health > 0 ? static_cast<int>(s.world.entities[1].health) : 0;
      if (now < health) um.damage += health - now;
      health = now;
      for (size_t k = 0; k < took.size(); k++) {
        bool done = false;  // taken by any bot of the party
        for (const Bot& b : m.bots) done = done || (k < b.way.steps.size() && b.way.steps[k].done);
        const WayStep& st = m.bots[0].way.steps[k];
        if (st.kind == WayKind::key && done && !took[k]) {
          took[k] = true;
          um.keys_taken++;
          um.took_keys.push_back(st.name);
        }
      }
      for (int k = 1; opt.beside && k < n && q->intermission_at <= 0; k++) {  // a helper's
        const sv::WorldEntity& d = s.world.entities[static_cast<size_t>(k) + 1];
        const sv::WorldEntity& lead = s.world.entities[1];
        if (d.health <= 0 || lead.health <= 0) continue;
        const sh::Vec3f dd = d.origin - lead.origin;
        const float apart = sh::length(dd);
        helper_near += apart <= sb::kPartyLeash ? 1 : 0;
        helper_counted++;
        um.helper_farthest = std::max(um.helper_farthest, apart);
      }
      if (frame % kSampleEvery == 0) {
        um.track.push_back(s.world.entities[1].origin);
        if (frames_out != nullptr)
          write_frames(frames_out.get(), um, static_cast<double>(frame) / kHz, s, m.bots);
        for (int k = 1; k < n; k++)
          um.party[static_cast<size_t>(k) - 1].push_back(
              s.world.entities[static_cast<size_t>(k) + 1].origin);
      }
      // The game's last exit (rboss's: the end's movie, then nothing) asks for no map: the game
      // over is the way out.
      if (!s.pending_map.empty() || q->game_over) changed = true;
      // Dead alone (god mode keeps off all but a killbox; co-op brings him back), he would lie
      // there for the rest of the map's time, a gib with his box in the floor: the map ends with
      // his death, said as such (biggun's base blown up round him read as "the time ran out" ten
      // minutes later).
      if (!changed && n == 1 && now <= 0 && q->intermission_at <= 0) {
        died = true;
        frame++;
        break;
      }
    }
    um.seconds = static_cast<double>(frame) / kHz;
    um.leader_healed = heals.person_healed;
    um.helper_heal_needed = heals.health_in_need;
    um.helper_armour_needed = heals.armour_in_need;
    um.helper_near_share =
        helper_counted > 0 ? static_cast<double>(helper_near) / static_cast<double>(helper_counted)
                           : 0;
    um.way = m.bots[0].way.stats;
    um.shoves = 0;
    for (const Bot& b : m.bots) um.shoves += b.wedge.shoves;
    um.shares = m.party.stats.shares;
    for (const Bot& b : m.bots) um.left_to_mates += b.way.mates_skipped;
    um.helps = q->help_changed - helped;
    count(*q, um);
    // (`plan`) The monsters still alive when the map ended, by where they stand and the model
    // they wear: what a 100% run left.
    if (opt.plan) {
      const sv::RulesCommon& s = *rules;
      for (int k = s.sv.set.maxclients + 1; k < s.sv.num_edicts; k++) {
        const sh::Edict& d = s.sv.edicts[static_cast<size_t>(k)];
        if (d.free || d.health <= 0 || d.solid != sh::kSolidSlidebox) continue;
        const int mdl = d.modelindex;
        const std::string model = mdl > 0 && static_cast<size_t>(mdl) < s.models.size()
                                      ? s.models[static_cast<size_t>(mdl)]
                                      : std::string("?");
        char line[192];
        std::snprintf(line, sizeof line, "left alive: %d %s at %.0f %.0f %.0f", k, model.c_str(),
                      d.origin.x, d.origin.y, d.origin.z);
        um.plan.emplace_back(line);
      }
    }
    if (!changed) {
      if (died) {
        const sh::Vec3f at = rules->world.entities[1].origin;
        char line[96];
        std::snprintf(line, sizeof line, "he died at %.0f %.0f %.0f", at.x, at.y, at.z);
        um.end = line;
      } else {
        um.end = "the time ran out";
      }
      r.maps.push_back(std::move(um));
      break;
    }
    const std::string asked = rules->pending_map;
    um.finished = true;
    um.next = asked;
    um.end = asked.empty() ? std::string("the exit, the game's end") : "the exit, to " + asked;
    if (!q->next_unit && std::find(been.begin(), been.end(), bare(asked)) != been.end())
      for (const WayStep& st : m.bots[0].way.steps)
        um.back = um.back || (way_exit(st) && !st.revisit &&
                              std::find(been.begin(), been.end(), bare(st.name)) == been.end());
    if (um.back) um.end = "the way back, to " + asked;
    r.maps.push_back(std::move(um));
    if (q->next_unit || asked.empty() || asked[0] == '*') {
      r.unit_done = true;
      r.out_to = bare(asked);
      break;
    }
    been.push_back(map.name);
    // With the place it leads to, as the map's own exits name theirs: `jail4$jail3b`.
    used[map.name].push_back(q->next_spawn.empty() ? asked : asked + '$' + q->next_spawn);
    if (!opt.load(opt.load_ctx, bare(asked), map, r.error)) {
      r.error = "run_q2_unit: " + asked + ": " + r.error;
      return r;
    }
    if (!rules.start(map, r.error)) {
      r.error = "run_q2_unit: " + asked + ": " + r.error;
      return r;
    }
  }
  r.digest = h;
  r.ok = true;
  return r;
}

}  // namespace shooters_edge::bots
