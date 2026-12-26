// The way through's parts (way_parts.hpp): the small reads way_init and way_plan share.
//
// ge:summary The way through's shared parts: boxes, edicts, open links, the searches past bars
// ge:keywords way_parts touches crosses link_open reach_past reach_back
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_companion_test.cpp tests/shooterbots_way_parts_test.cpp
#include "bot/brain/way_parts.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <utility>
#include "bot/brain/buttons.hpp"
#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "bot/brain/nav_breakout.hpp"
#include "bot/brain/pilot_parts.hpp"
#include "brush/map.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/map_spec.hpp"
#include "shooter/trace.hpp"
#include "shooter/usercmd.hpp"

namespace sb = ge::shooterbots;

namespace ge::shooterbots::way_parts {

double way_idle(double since, bool busy, double t) { return busy ? -1 : since < 0 ? t : since; }

bool way_forgive(WayStep& st, const NavGraph& g, int32_t from) {
  const auto in = [&](int32_t n) { return n >= 0 && static_cast<size_t>(n) < g.nodes.size(); };
  if (st.forgiven || st.left_until < kWayForever || !in(st.given_from) || !in(from)) return false;
  if (dist(g.nodes[static_cast<size_t>(from)].origin,
           g.nodes[static_cast<size_t>(st.given_from)].origin) < kWayGivenFar)
    return false;
  st.forgiven = true;
  st.left_until = -1;
  st.tries = kWayTries - 1;
  return true;
}

float dist(sh::Vec3f a, sh::Vec3f b) {
  const sh::Vec3f d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}

sh::Vec3f origin_of(const char* org) {
  char* end = nullptr;
  sh::Vec3f o;
  o.x = std::strtof(org, &end);
  o.y = std::strtof(end, &end);
  o.z = std::strtof(end, &end);
  return o;
}

int edict_of(const ge::shooterbots::BotView& s, const char* model) {
  for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.free || d.modelindex <= 0 || static_cast<size_t>(d.modelindex) >= s.models.size())
      continue;
    if (s.models[static_cast<size_t>(d.modelindex)] == model) return e;
  }
  return -1;
}

int way_edict_by_box(const ge::shooterbots::BotView& s, sh::Vec3f lo, sh::Vec3f hi) {
  const auto near = [](sh::Vec3f a, sh::Vec3f b) {
    return std::fabs(a.x - b.x) <= 2 && std::fabs(a.y - b.y) <= 2 && std::fabs(a.z - b.z) <= 2;
  };
  for (int e = s.sv.set.maxclients + 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (!d.free && near(d.absmin, lo) && near(d.absmax, hi)) return e;
  }
  return -1;
}

int32_t way_hurt_box(const sb::NavGraph& g, sh::Vec3f mins, sh::Vec3f maxs) {
  const auto near = [](sh::Vec3f a, sh::Vec3f b) {
    return std::fabs(a.x - b.x) <= 2 && std::fabs(a.y - b.y) <= 2 && std::fabs(a.z - b.z) <= 2;
  };
  for (size_t k = 0; k < g.hurt_boxes.size(); k++)
    if (near(g.hurt_boxes[k].mins, mins) && near(g.hurt_boxes[k].maxs, maxs))
      return static_cast<int32_t>(k);
  return -1;
}

// Quake's doors that touch move as one, and a group with a name opens only to what fires it: an
// unnamed leaf of a named group is as shut as its named mate (e4m1's flood gate, opened by the
// button that fires its partner, kept him pressing on it for the whole map). Each unnamed leaf
// takes its group's name. Quake II pairs doors by an explicit team instead.
void name_linked_doors(const ge::shooterbots::BotView& s, const ge::shooter::MapSpec& spec,
                       std::vector<sb::EntityBlock>& blocks) {
  if (spec.brushes && spec.brushes->family != ge::brush::Family::v29 &&
      spec.brushes->family != ge::brush::Family::bsp2)
    return;
  std::vector<size_t> door_block;
  std::vector<int> door_ent;
  for (size_t i = 0; i < blocks.size(); i++) {
    const char* dc = sb::block_value(blocks[i], "classname");
    const char* dm = sb::block_value(blocks[i], "model");
    const char* sf = sb::block_value(blocks[i], "spawnflags");
    if (!dc || !dm || std::strcmp(dc, "func_door") != 0) continue;
    if (sf && (std::atoi(sf) & 4) != 0) continue;  // marked never to link
    const int e = edict_of(s, dm);
    if (e <= 0 || static_cast<size_t>(e) >= s.sv.edicts.size()) continue;
    door_block.push_back(i);
    door_ent.push_back(e);
  }
  std::vector<size_t> group(door_block.size());
  for (size_t i = 0; i < group.size(); i++) group[i] = i;
  const auto root = [&](size_t i) {
    while (group[i] != i) i = group[i] = group[group[i]];
    return i;
  };
  constexpr float kTouch = 2;  // boxes this near count as touching
  for (size_t i = 0; i < door_ent.size(); i++)
    for (size_t j = i + 1; j < door_ent.size(); j++) {
      const sh::Edict& a = s.sv.edicts[static_cast<size_t>(door_ent[i])];
      const sh::Edict& b = s.sv.edicts[static_cast<size_t>(door_ent[j])];
      if (a.absmin.x <= b.absmax.x + kTouch && b.absmin.x <= a.absmax.x + kTouch &&
          a.absmin.y <= b.absmax.y + kTouch && b.absmin.y <= a.absmax.y + kTouch &&
          a.absmin.z <= b.absmax.z + kTouch && b.absmin.z <= a.absmax.z + kTouch)
        group[root(i)] = root(j);
    }
  std::vector<std::string> group_name(door_block.size());
  for (size_t i = 0; i < door_block.size(); i++) {
    const char* dn = sb::block_value(blocks[door_block[i]], "targetname");
    if (dn && group_name[root(i)].empty()) group_name[root(i)] = dn;
  }
  for (size_t i = 0; i < door_block.size(); i++) {
    sb::EntityBlock& b = blocks[door_block[i]];
    if (!sb::block_value(b, "targetname") && !group_name[root(i)].empty())
      b.pairs.emplace_back("targetname", group_name[root(i)]);
  }
}

// A player's box (origin at its middle, 16 across, 24 down and 32 up) touches the box.
bool touches(sh::Vec3f p, sh::Vec3f lo, sh::Vec3f hi) {
  return p.x + 16 >= lo.x && p.x - 16 <= hi.x && p.y + 16 >= lo.y && p.y - 16 <= hi.y &&
         p.z + 32 >= lo.z && p.z - 24 <= hi.z;
}

bool in_own_door(const WayStep& st, const BotView& s, sh::Vec3f p) {
  return std::any_of(st.doors.begin(), st.doors.end(), [&](int d) {
    const sh::Edict& e = s.sv.edicts[static_cast<size_t>(d)];
    return p.x + 16 > e.absmin.x && p.x - 16 < e.absmax.x && p.y + 16 > e.absmin.y &&
           p.y - 16 < e.absmax.y && p.z + 32 > e.absmin.z && p.z - 24 < e.absmax.z;
  });
}

// Where a brush entity's model stood when the map spawned it (its `origin`, else the map's own):
// a level entered again keeps its doors and buttons where they were left.
sh::Vec3f spawned_at(const sb::EntityBlock& b) {
  const char* o = sb::block_value(b, "origin");
  return o ? origin_of(o) : sh::Vec3f{};
}

// Whether locked door `k` has moved off where it stood shut (a turning bridge: turned; a bridge
// slid out of the floor, `kLockedOut`: all the way out to where the map drew it, `locked_at`, so
// one still rising or sinking again, as e2m6's pool bridges do on their clock, is still shut), or
// is gone.
bool locked_moved(const WayThrough& w, const ge::shooterbots::BotView& s, size_t k) {
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(w.locked[k])];
  const uint8_t kind = k < w.locked_turns.size() ? w.locked_turns[k] : 0;
  if (kind == kLockedUnmet)
    return std::find(w.met.begin(), w.met.end(), static_cast<int>(w.locked[k])) != w.met.end();
  if (d.free) return true;  // gone: a field turned off, a wall blown away
  // Out, or a pillar on its way up: he goes to it at once, for it stands only its wait (e2m6's
  // stair, up for ten seconds, was set out for once it stood, and sank under him near its top).
  if (kind == kLockedOut)
    return dist(d.origin, w.locked_at[k]) < 1 ||
           (d.velocity.z > 0 && d.origin.z < w.locked_at[k].z);
  if (kind == kLockedSunk) return d.origin.z < w.locked_at[k].z + 1;  // (or under, with no lip)
  if (kind == kLockedShown) return d.modelindex <= 0;
  if (kind == kLockedGone) return d.solid != sh::kSolidBsp;
  if (kind == kLockedLit) return d.solid == sh::kSolidBsp;
  if (kind == kLockedAway) return dist(d.origin, w.locked_at[k]) < 1;
  if (kind == kLockedRest) return dist(d.angles, w.locked_at[k]) < 1;
  return dist(kind != 0 ? d.angles : d.origin, w.locked_at[k]) >= 1;
}

bool off_its_stops(const ge::shooterbots::BotView& s, const WayThrough::Passing& p) {
  constexpr float kStands = 4;  // a train this near a stop of its stands there, units
  // (A train stands with its least corner on its path's.)
  const sh::WorldEntity& train = s.world.entities[static_cast<size_t>(p.train)];
  const sh::Vec3f at = train.absmin;
  return dist(at, p.rest) > kStands && dist(at, p.end) > kStands;
}

void way_note_been(const std::vector<std::string>& been, std::string_view goes, WayStep& st) {
  for (size_t k = 0; k < been.size(); k++) {
    if (goes != been[k]) continue;
    st.revisit = true;
    st.been_at = static_cast<int>(k);
  }
}

void way_note_other_door(const std::vector<std::string>& used, std::string_view to, WayStep& st) {
  const auto bare = [](std::string_view t) {
    if (!t.empty() && t[0] == '*') t.remove_prefix(1);
    return t;
  };
  const auto map_of = [&](std::string_view t) { return bare(t).substr(0, bare(t).find('$')); };
  bool other = false;
  for (const std::string& u : used) {
    if (bare(to) == bare(u)) {
      st.left_by++;
      continue;
    }
    other = other || map_of(u) == map_of(to);
  }
  if (!other || st.left_by > 0) return;
  st.revisit = false;
  st.been_at = -1;
}

bool way_inside(sh::Vec3f at, sh::Vec3f lo, sh::Vec3f hi) {
  return at.x > lo.x && at.x < hi.x && at.y > lo.y && at.y < hi.y && at.z > lo.z && at.z < hi.z;
}

bool way_strip_in_car(const std::vector<WayStep>& steps, sh::Vec3f lo, sh::Vec3f hi) {
  // Over the head of a player on the car's floor (a floor's thickness and a jump with it): one
  // lower is walked into, no ride needed.
  constexpr float kOverhead = 128;
  return std::any_of(steps.begin(), steps.end(), [&](const WayStep& st) {
    return st.kind == WayKind::exit && st.revisit && st.lo.z >= lo.z + kOverhead &&
           way_inside((st.lo + st.hi) * 0.5f, lo, hi);
  });
}

std::vector<const char*> way_open_cars(std::span<const sb::EntityBlock> blocks,
                                       const char* target) {
  std::vector<const char*> out;
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* name = sb::block_value(b, "targetname");
    const char* model = sb::block_value(b, "model");
    if (target != nullptr && cn != nullptr && name != nullptr && model != nullptr &&
        std::strcmp(cn, "func_door") == 0 && std::strcmp(name, target) == 0 &&
        map_nav_parts::start_open(b))
      out.push_back(model);
  }
  return out;
}

bool way_sends_back(std::span<const sb::EntityBlock> blocks, const char* target) {
  constexpr int kHops = 4;  // relays in a row
  for (int hop = 0; target != nullptr && hop < kHops; hop++) {
    const char* next = nullptr;
    for (const sb::EntityBlock& b : blocks) {
      const char* cn = sb::block_value(b, "classname");
      const char* name = sb::block_value(b, "targetname");
      if (cn == nullptr || name == nullptr || std::strcmp(name, target) != 0) continue;
      if (std::strcmp(cn, "target_crosslevel_trigger") == 0) return true;
      const char* on = sb::block_value(b, "target");
      // (A named trigger or a counter fires its own target when it is fired: cool1's two.)
      if (on != nullptr && std::strncmp(cn, "trigger_", 8) == 0) next = on;
    }
    target = next;
  }
  return false;
}

bool way_sent_back(std::span<const WayStep> steps) {
  bool any = false;
  for (const WayStep& st : steps) {
    if (st.sends_back && !st.done && st.node >= 0) return false;
    any = any || (st.sends_back && st.done);
  }
  return any;
}

bool way_back_first(const WayStep& a, double a_cost, const WayStep& b, double b_cost, int back_to) {
  if (a.been_at == b.been_at) return a_cost < b_cost;
  if (back_to >= 0 && (a.been_at == back_to || b.been_at == back_to)) return a.been_at == back_to;
  return a.been_at < b.been_at;
}

bool train_passing(const WayThrough& w, const ge::shooterbots::BotView& s, int32_t ent) {
  return std::any_of(w.passing.begin(), w.passing.end(), [&](const WayThrough::Passing& p) {
    return p.door == ent && off_its_stops(s, p);
  });
}

int32_t way_link_mover(const NavGraph& g, int32_t a, int32_t b) {
  const NavNode& n = g.nodes[static_cast<size_t>(a)];
  for (int32_t k = 0; k < n.links; k++) {
    const NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
    if (l.to == b) return l.mover;
  }
  return -1;
}

bool shuts_first(WayThrough& w, const ge::shooterbots::BotView& s, size_t k, bool moved, float t,
                 sh::Vec3f self) {
  constexpr float kBriefest_s = 15;  // one that stands open longer is no such door
  constexpr float kRun = 260;        // units/s along a way half as long again as the straight line
  constexpr float kWayLonger = 1.5f;
  constexpr float kBeside = 128;  // this near it he goes for it whatever is left
  if (k < w.locked_turns.size() && w.locked_turns[k] != 0) return false;
  const int32_t ent = w.locked[k];
  auto b = std::find_if(w.openings.begin(), w.openings.end(),
                        [&](const auto& x) { return x.ent == ent; });
  if (b == w.openings.end()) {
    if (!moved) return false;
    w.openings.push_back({ent, t, 0, 0});
    return false;
  }
  if (!moved) {
    if (b->since >= 0) {
      b->open_s = std::max(b->open_s, t - b->since);
      b->shuts++;
    }
    b->since = -1;
    return false;
  }
  if (b->since < 0) b->since = t;
  if (b->shuts < 2 || b->open_s > kBriefest_s) return false;
  const sh::Edict& d = s.sv.edicts[static_cast<size_t>(ent)];
  // By its box in the world: a view need not give a brush model's own size.
  const float far = dist((d.absmin + d.absmax) * 0.5f, self);
  return far > kBeside && far * kWayLonger / kRun > b->open_s - (t - b->since);
}

// Every node a player at `from` gets to past no door in `barred` (nav_reach with the doors), on
// the links his `jumper` takes (no rocket jump without a launcher: base1's exit, reached by one
// down the lift's shaft, stood him still at the start with no route the pilot would take).
// A link from `a` to `b` goes through the wall from `lo` to `hi`: it passes the wall's middle on
// its thin axis (x or y), the line meets the wall's width there, and a player at either end
// stands at the wall's height (a drop through a hidden lift's doorway starts level with it).
bool crosses(sh::Vec3f a, sh::Vec3f b, sh::Vec3f lo, sh::Vec3f hi) {
  const bool thin_x = hi.x - lo.x <= hi.y - lo.y;
  const float a0 = thin_x ? a.x : a.y, b0 = thin_x ? b.x : b.y;
  const float l0 = thin_x ? lo.x : lo.y, h0 = thin_x ? hi.x : hi.y;
  // Over the wall's middle on its thin axis (a node in front of its face, in the slab the nav
  // gives the mover, is still this side of it).
  const float mid = (l0 + h0) * 0.5f;
  if (!((a0 < mid && b0 >= mid) || (a0 > mid && b0 <= mid))) return false;
  const float t = (mid - a0) / (b0 - a0);
  const float across = thin_x ? a.y + (b.y - a.y) * t : a.x + (b.x - a.x) * t;
  const float l1 = thin_x ? lo.y : lo.x, h1 = thin_x ? hi.y : hi.x;
  if (across < l1 - 15 || across > h1 + 15) return false;
  const auto level = [&](float z) { return z + 32 >= lo.z && z - 24 <= hi.z; };
  return level(a.z) || level(b.z);
}

// The links shut while the doors in `barred` stand shut: those crossing a secret wall among them.
void shut_crossings(WayThrough& w, const std::vector<int32_t>& barred, size_t links) {
  w.link_shut.assign(links, 0);
  int32_t most = -1;
  for (const int32_t b : barred) most = std::max(most, b);
  std::vector<uint8_t> shut(static_cast<size_t>(most + 1), 0);
  for (const int32_t b : barred)
    if (b >= 0) shut[static_cast<size_t>(b)] = 1;
  for (const WayThrough::Crossing& c : w.crossings)
    if (c.door >= 0 && c.door <= most && shut[static_cast<size_t>(c.door)])
      w.link_shut[static_cast<size_t>(c.link)] = 1;
  for (const int32_t li : w.hatch_shut) w.link_shut[static_cast<size_t>(li)] = 1;
  for (const int32_t li : w.closed_shut) w.link_shut[static_cast<size_t>(li)] = 1;
}

bool span_up(const ge::shooterbots::BotView& s, const MapNav::Hatch& h) {
  constexpr float kAlmost = 3;  // turned this near all the way, degrees
  return dist(s.sv.edicts[static_cast<size_t>(h.door)].angles, h.rest) < kAlmost;
}

void way_trap_floor(WayThrough& w, const std::vector<sb::NavBridge>& bridges, int e) {
  for (const sb::NavBridge& br : bridges)
    if (br.ent == e && !w.locked_at.empty()) {
      w.locked_at.back() = br.out_at;
      w.locked_turns.back() = kLockedOut;
      for (const int32_t n : br.nodes) w.node_door[static_cast<size_t>(n)] = e;
    }
}

void way_car_shut(WayThrough& w, sb::Pilot& p) {
  w.car_shut.clear();
  sb::pilot_cars_away(p, nullptr, &w.car_shut);
  w.hatch_shut.insert(w.hatch_shut.end(), w.car_shut.begin(), w.car_shut.end());
}

void way_car_calls(WayThrough& w, const std::vector<sb::EntityBlock>& blocks,
                   const ge::shooterbots::BotView& s, const sb::EntityBlock& car, int e) {
  const char* name = sb::block_value(car, "targetname");
  if (name == nullptr) return;
  for (const sb::EntityBlock& t : blocks) {
    const char* cn = sb::block_value(t, "classname");
    const char* target = sb::block_value(t, "target");
    const char* model = sb::block_value(t, "model");
    if (cn == nullptr || target == nullptr || model == nullptr ||
        std::strcmp(cn, "func_button") != 0 || std::strcmp(target, name) != 0)
      continue;
    if (const int button = edict_of(s, model); button >= 0)
      w.car_calls.push_back({e, button, spawned_at(t)});
  }
}

bool way_car_called(const WayThrough& w, const ge::shooterbots::BotView& s, int e) {
  return std::any_of(w.car_calls.begin(), w.car_calls.end(), [&](const WayThrough::CarCall& c) {
    return c.car == e && dist(s.sv.edicts[static_cast<size_t>(c.button)].origin, c.at) >= 1;
  });
}

void way_car_back(WayThrough& w, const sb::NavGraph& g, int32_t from, const sb::NavJumper& jumper) {
  w.car_back.clear();
  if (w.car_shut.empty() || from < 0) return;
  // Where he gets to with every elevator's car left where it stands (its nodes barred).
  std::vector<int32_t> bar = w.barred;
  for (const int32_t li : w.car_shut) {
    const int32_t car = g.nodes[static_cast<size_t>(g.links[static_cast<size_t>(li)].to)].mover;
    if (std::find(bar.begin(), bar.end(), car) == bar.end()) bar.push_back(car);
  }
  ge::ai::Search walked;
  reach_past(g, from, bar, w.node_door, jumper, walked, &w);
  for (const int32_t li : w.car_shut) {
    // The node the link leaves: the last whose links start at or before it.
    size_t lo = 0, hi = g.nodes.size();
    while (hi - lo > 1) {
      const size_t mid = (lo + hi) / 2;
      (g.nodes[mid].first_link <= li ? lo : hi) = mid;
    }
    if (!walked.reached(static_cast<int32_t>(lo))) w.car_back.push_back(li);
  }
  shut_crossings(w, w.barred, g.links.size());  // the crossings as the plan's own again
}

void way_one_sided(WayThrough& w, const sb::NavGraph& g) {
  constexpr float kField = 4;  // a trigger's field reaches this far past its box, units
  w.one_sided.clear();
  for (size_t k = 0; k < w.locked.size() && k < w.locked_back.size(); k++) {
    if (w.locked_back[k] <= 0) continue;
    const int e = w.locked[k];
    const auto door = std::find_if(g.movers.begin(), g.movers.end(),
                                   [&](const sb::NavMover& m) { return m.ent == e; });
    if (door == g.movers.end()) continue;
    // The way through it lies along the thinner of its two sides.
    const auto part = [&](const sh::Vec3f& v) {
      return door->absmax.x - door->absmin.x < door->absmax.y - door->absmin.y ? v.x : v.y;
    };
    const float lo = part(door->absmin), hi = part(door->absmax);
    bool triggers = false, others = false, below = false, above = false;
    for (const WayStep& st : w.steps) {
      if (std::find(st.doors.begin(), st.doors.end(), e) == st.doors.end()) continue;
      (st.kind == WayKind::trigger ? triggers : others) = true;
      below = below || part(st.lo) - kField < lo;
      above = above || part(st.hi) + kField > hi;
    }
    if (!triggers || others || below == above) continue;
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const sb::NavNode& n = g.nodes[a];
      const float at = part(n.origin);
      if (below ? at < hi : at > lo) continue;  // on its triggers' side, or in it
      for (int32_t i = n.first_link; i < n.first_link + n.links; i++) {
        const sb::NavLink& l = g.links[static_cast<size_t>(i)];
        if (l.mover == e || g.nodes[static_cast<size_t>(l.to)].mover == e) w.one_sided.push_back(i);
      }
    }
  }
}

bool is_wall(const WayThrough& w, int32_t e) {
  for (const int x : w.walls)
    if (x == e) return true;
  return false;
}

// A shut door whose own button's place is on its top (a lift at rest, called from on it): the
// pilot takes him onto it.
bool is_lift(const WayThrough& w, const Fighter& f, int32_t e) {
  for (const WayStep& st : w.steps)
    if (st.kind == WayKind::button && st.node >= 0 && !w.on_top.empty() &&
        w.on_top[static_cast<size_t>(st.node)] &&
        f.button_spots[static_cast<size_t>(st.button)].node == st.node)
      for (const int d : st.doors)
        if (d == e) return true;
  return false;
}

// Whether link `li` is open to him past the doors in `barred` (after shut_crossings).
// The doors barred, by their number: 1 shut, 2 shut but for its top (a lift called from on it: a
// plat that waits for a trigger up top took him down into e1m3's pit by a ride that never came).
// A wall is told by its crossings alone (shut_crossings).
std::vector<uint8_t> shut_doors(const std::vector<int32_t>& barred, const WayThrough* w) {
  int32_t most = -1;
  for (const int32_t b : barred) most = std::max(most, b);
  std::vector<uint8_t> shut(static_cast<size_t>(most + 1), 0);
  for (const int32_t b : barred)
    if (b >= 0 && !(w && is_wall(*w, b))) shut[static_cast<size_t>(b)] = 1;
  if (w)
    for (const int x : w->lifts)
      if (x >= 0 && x <= most && shut[static_cast<size_t>(x)]) shut[static_cast<size_t>(x)] = 2;
  return shut;
}

bool link_open(const sb::NavGraph& g, size_t li, const std::vector<uint8_t>& shut,
               const std::vector<int32_t>& node_door, const sb::NavJumper& jumper,
               const WayThrough* w) {
  const sb::NavLink& l = g.links[li];
  if (!jumper.takes(l)) return false;
  if (w && !w->link_shut.empty() && w->link_shut[li]) return false;
  const int32_t mv = g.nodes[static_cast<size_t>(l.to)].mover;
  const int32_t in = mv >= 0 ? mv : node_door[static_cast<size_t>(l.to)];  // or a bridge's
  // Standing on a shut door's top (a lift at rest, its button beside him) is no way through it.
  const bool on_top = w && !w->on_top.empty() && w->on_top[static_cast<size_t>(l.to)];
  for (const int32_t e : {l.mover, in}) {
    const uint8_t v =
        e >= 0 && static_cast<size_t>(e) < shut.size() ? shut[static_cast<size_t>(e)] : 0;
    if (v == 1 || (v == 2 && !on_top)) return false;
  }
  return true;
}

void reach_past(const sb::NavGraph& g, int32_t from, const std::vector<int32_t>& barred,
                const std::vector<int32_t>& node_door, const sb::NavJumper& jumper,
                ge::ai::Search& search, WayThrough* w) {
  if (w) shut_crossings(*w, barred, g.links.size());
  search.reset(g.nodes.size());
  if (from < 0) return;
  const std::vector<uint8_t> shut = shut_doors(barred, w);
  search.seed(from);
  search.run_all([&](int32_t a) {
    const sb::NavNode& n = g.nodes[static_cast<size_t>(a)];
    for (int32_t k = 0; k < n.links; k++) {
      const size_t li = static_cast<size_t>(n.first_link) + static_cast<size_t>(k);
      if (!link_open(g, li, shut, node_door, jumper, w)) continue;
      const sb::NavLink& l = g.links[li];
      const double cost = search.cost(a) + l.time_s;
      if (search.improves(l.to, cost)) search.reach(l.to, cost, a);
    }
  });
}

// The nodes he gets back to `to` from, on the open links (the reverse of reach_past, the crossings
// as reach_past last left them): `w.returns`.
void reach_back(const sb::NavGraph& g, int32_t to, const std::vector<int32_t>& barred,
                const std::vector<int32_t>& node_door, const sb::NavJumper& jumper, WayThrough& w) {
  const size_t nn = g.nodes.size();
  if (w.rev_first.size() != nn + 1) {  // the incoming links of each node, built once
    w.rev_first.assign(nn + 1, 0);
    for (const sb::NavLink& l : g.links) w.rev_first[static_cast<size_t>(l.to) + 1]++;
    for (size_t n = 0; n < nn; n++) w.rev_first[n + 1] += w.rev_first[n];
    w.rev_link.assign(g.links.size(), 0);
    std::vector<int32_t> fill(w.rev_first.begin(), w.rev_first.end() - 1);
    for (size_t a = 0; a < nn; a++) {
      const sb::NavNode& n = g.nodes[a];
      for (int32_t k = 0; k < n.links; k++) {
        const int32_t li = n.first_link + k;
        w.rev_link[static_cast<size_t>(
            fill[static_cast<size_t>(g.links[static_cast<size_t>(li)].to)]++)] = li;
      }
    }
    w.rev_from.assign(g.links.size(), 0);
    for (size_t a = 0; a < nn; a++) {
      const sb::NavNode& n = g.nodes[a];
      for (int32_t k = 0; k < n.links; k++)
        w.rev_from[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)] =
            static_cast<int32_t>(a);
    }
  }
  w.returns.assign(nn, 0);
  if (to < 0) return;
  const std::vector<uint8_t> shut = shut_doors(barred, &w);
  for (const int32_t li : w.car_back)  // open on the way back (way_car_back), shut again after
    if (!w.link_shut.empty()) w.link_shut[static_cast<size_t>(li)] = 0;
  if (w.link_shut.empty() && !w.one_sided.empty()) w.link_shut.assign(g.links.size(), 0);
  std::vector<int32_t> closed;  // and these shut, till the way back is known
  for (const int32_t li : w.one_sided)
    if (!std::exchange(w.link_shut[static_cast<size_t>(li)], uint8_t{1})) closed.push_back(li);
  w.back_stack.clear();
  w.returns[static_cast<size_t>(to)] = 1;
  w.back_stack.push_back(to);
  while (!w.back_stack.empty()) {
    const int32_t b = w.back_stack.back();
    w.back_stack.pop_back();
    for (int32_t r = w.rev_first[static_cast<size_t>(b)];
         r < w.rev_first[static_cast<size_t>(b) + 1]; r++) {
      const int32_t li = w.rev_link[static_cast<size_t>(r)];
      const int32_t a = w.rev_from[static_cast<size_t>(li)];
      if (w.returns[static_cast<size_t>(a)]) continue;
      if (!link_open(g, static_cast<size_t>(li), shut, node_door, jumper, &w)) continue;
      w.returns[static_cast<size_t>(a)] = 1;
      w.back_stack.push_back(a);
    }
  }
  for (const int32_t li : closed) w.link_shut[static_cast<size_t>(li)] = 0;
  for (const int32_t li : w.car_back)
    if (!w.link_shut.empty()) w.link_shut[static_cast<size_t>(li)] = 1;
}

// What his way to `node` looks like from where he stands, for the plan's log: the fighter's and the
// pilot's state, what a straight trace to the next node meets, the next links.
// The first link of `nodes` the pilot's own plan leaves off, and why: a door it takes for shut or
// waited at too long, a link shut (`shut_links`) or cut.
static std::string pilot_refuses(const sb::Pilot& p, const sb::NavGraph& g,
                                 const std::vector<int32_t>& nodes) {
  const auto in = [](const std::vector<sb::NavExtraLink>& l, int32_t a, int32_t b) {
    return std::any_of(l.begin(), l.end(),
                       [&](const sb::NavExtraLink& e) { return e.from == a && e.to == b; });
  };
  for (size_t i = 0; i + 1 < nodes.size(); i++) {
    const int32_t a = nodes[i], b = nodes[i + 1];
    const sb::NavNode& n = g.nodes[static_cast<size_t>(a)];
    int32_t mover = -1;
    for (int32_t k = 0; k < n.links; k++)
      if (const sb::NavLink& l =
              g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
          l.to == b)
        mover = l.mover;
    const bool shut = std::find(p.shut.begin(), p.shut.end(), mover) != p.shut.end();
    const bool waited = std::find(p.barred, p.barred + 4, mover) != p.barred + 4;
    const char* why = mover >= 0 && shut       ? "its door shut"
                      : mover >= 0 && waited   ? "its door waited at too long"
                      : in(p.shut_links, a, b) ? "shut"
                      : in(p.failed, a, b)     ? "missed twice"
                      : in(p.cut, a, b)        ? "cut"
                                               : nullptr;
    if (why == nullptr) continue;
    const sh::Vec3f to = g.nodes[static_cast<size_t>(b)].origin;
    char line[160];
    std::snprintf(line, sizeof line,
                  "the pilot leaves off link %zu of %zu, %.0f %.0f %.0f to %.0f %.0f %.0f "
                  "(mover %d): %s; ",
                  i, nodes.size(), static_cast<double>(n.origin.x), static_cast<double>(n.origin.y),
                  static_cast<double>(n.origin.z), static_cast<double>(to.x),
                  static_cast<double>(to.y), static_cast<double>(to.z), mover, why);
    return line;
  }
  return "";
}

void say_way(WayThrough& w, const Fighter& f, const sb::NavGraph& g,
             const ge::shooterbots::BotView& s, int me, sh::Vec3f self, int32_t node,
             const char* what) {
  // Where the way he could not take goes from here: its next links.
  ge::ai::Search rs;
  const sb::NavRoute route = sb::nav_route(g, sb::nav_nearest(g, self), node, rs, 1, w.barred);
  const sb::Pilot& pl = f.bot.pilot.pilot;
  char head[200];
  std::snprintf(head, sizeof head,
                "  %s (fight %s, pilot %s, goal %d, route %zu at %zu, wait %.1f, lost %d); "
                "the way: ",
                what, fight_mode_name(f.mode), sb::pilot_mode_name(pl.mode), f.goal_node,
                pl.route.size(), pl.k, static_cast<double>(pl.wait_s), f.lost_to);
  std::string line = head;
  // The way his own search takes, which knows more of what is shut than the plain route above.
  std::vector<int32_t> own;
  for (int32_t n = w.search.reached(node) ? node : -1; n >= 0 && own.size() < g.nodes.size();
       n = w.search.prev(n))
    own.push_back(n);
  std::reverse(own.begin(), own.end());
  line += pilot_refuses(pl, g, own);
  if (route.nodes.size() > 1) {
    const sh::Vec3f to = g.nodes[static_cast<size_t>(route.nodes[1])].origin;
    const sh::HullTrace tr = sh::trace_move(s.sv, self, {-16, -16, -24}, {16, 16, 32}, to, 0, me);
    char tb[160];
    const sh::Edict* be = tr.ent > 0 ? &s.sv.edicts[static_cast<size_t>(tr.ent)] : nullptr;
    const sh::Edict& me_e = s.sv.edicts[static_cast<size_t>(me)];
    std::snprintf(tb, sizeof tb,
                  "[blocked: frac %.2f ent %d model %d solid %d start %d; vel %.0f %.0f %.0f "
                  "flags %d ground %d mt %d] ",
                  static_cast<double>(tr.fraction), tr.ent, be ? be->modelindex : -1,
                  be ? static_cast<int>(be->solid) : -1, tr.startsolid ? 1 : 0,
                  static_cast<double>(me_e.velocity.x), static_cast<double>(me_e.velocity.y),
                  static_cast<double>(me_e.velocity.z), static_cast<int>(me_e.flags),
                  me_e.groundentity, static_cast<int>(me_e.movetype));
    line += tb;
  }
  for (size_t i = 0; i < route.nodes.size() && i < 10; i++) {
    const sb::NavNode& nd = g.nodes[static_cast<size_t>(route.nodes[i])];
    char part[96];
    std::snprintf(part, sizeof part, "(%.0f %.0f %.0f m%d) ", nd.origin.x, nd.origin.y, nd.origin.z,
                  nd.mover);
    line += part;
    if (i + 1 < route.nodes.size())
      for (int32_t k = 0; k < nd.links; k++) {
        const sb::NavLink& l = g.links[static_cast<size_t>(nd.first_link) + static_cast<size_t>(k)];
        if (l.to != route.nodes[i + 1]) continue;
        // The mover named by its edict, as the node's is (`m`).
        line += std::string(sb::nav_kind_name(l.kind)) +
                (l.mover >= 0 ? "/mover " + std::to_string(l.mover) + " " : " ");
        break;
      }
  }
  w.log->push_back(line);
}

int32_t way_shot_spot(WayThrough& w, const NavGraph& g, const ge::shooterbots::BotView& s, int e,
                      const std::function<bool(int32_t)>& reach, double t, float off) {
  const auto k = static_cast<size_t>(e);
  if (e < 0 || k >= w.prey_spot.size() || k >= s.sv.edicts.size()) return -1;
  if (t - w.prey_spot_at[k] < kWayShotSpotAgain_s) {
    const int32_t n = w.prey_spot[k];
    return n >= 0 && reach(n) ? n : -1;
  }
  w.prey_spot_at[k] = t;
  w.prey_spot[k] = -1;
  const sh::Edict& d = s.sv.edicts[k];
  // One that flies (jail1's flyers, Quake's scrags) is fought where it comes, not chased from
  // spot to spot over the map: he followed one off the cell block's edge for a minute. Flying is
  // its flag, or (Quake II's view has none) no floor within 48 units under its feet.
  if ((d.flags & (sh::kFlagFly | sh::kFlagSwim)) != 0) return -1;
  const sh::Vec3f feet = d.origin + sh::Vec3f{0, 0, d.mins.z};
  if (sh::trace_move(s.sv, d.origin, {}, {}, feet - sh::Vec3f{0, 0, 48}, sh::kTraceNoMonsters, e)
          .fraction >= 1)
    return -1;
  const sh::Vec3f at = d.origin + (d.mins + d.maxs) * 0.5f;  // its middle
  std::vector<std::pair<float, int32_t>> near;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    if (g.nodes[n].stop >= 0) continue;  // a moving platform's top: it carries him off
    const sh::Vec3f o = g.nodes[n].origin;
    const float dx = o.x - at.x, dy = o.y - at.y, dz = o.z - at.z;
    const float dd = dx * dx + dy * dy + dz * dz;
    if (dd < kWayShotSpot * kWayShotSpot && dd >= off * off && reach(static_cast<int32_t>(n)))
      near.push_back({dd, static_cast<int32_t>(n)});
  }
  std::sort(near.begin(), near.end());
  for (size_t i = 0; i < near.size() && i < static_cast<size_t>(kWayShotSpotTries); i++) {
    const sh::Vec3f eye = g.nodes[static_cast<size_t>(near[i].second)].origin + sh::Vec3f{0, 0, 22};
    if (sh::trace_move(s.sv, eye, {}, {}, at, sh::kTraceNoMonsters, -1).fraction >= 1) {
      w.prey_spot[k] = near[i].second;
      break;
    }
  }
  return w.prey_spot[k];
}

void way_button_nodes(WayThrough& w, const Fighter& f, double t) {
  if (w.complete) return;
  for (WayStep& st : w.steps) {
    if (st.kind != WayKind::button || st.done || st.button < 0 ||
        static_cast<size_t>(st.button) >= f.button_spots.size())
      continue;
    if (st.node < 0 || w.search.reached(st.node)) {
      st.away_since = -1;
      continue;
    }
    if (st.away_since < 0) st.away_since = t;
    if (t - st.away_since < kWayButtonAway_s) continue;
    // Only one that opens a door worth opening (`WayThrough::gain`), or that is fired at: a shot
    // costs no way there, and what it moves may be no door (e2m5's stair out of the wall).
    bool worth = f.button_spots[static_cast<size_t>(st.button)].shoot;
    for (const int d : st.doors)
      for (size_t k = 0; k < w.locked.size() && k < w.gain.size(); k++)
        worth = worth || (w.locked[k] == d && w.gain[k] > 0);
    if (!worth) continue;
    for (const int32_t n : f.button_spots[static_cast<size_t>(st.button)].press_nodes)
      if (w.search.reached(n)) {
        st.node = n;
        st.away_since = -1;
        break;
      }
  }
}

int32_t way_dry_node(const NavGraph& g, std::span<const uint8_t> wet, int32_t n, sh::Vec3f at,
                     const std::function<bool(int32_t)>& reach) {
  const auto is_wet = [&](size_t k) { return k < wet.size() && wet[k] != 0; };
  if (n < 0 || !is_wet(static_cast<size_t>(n))) return n;
  int32_t best = -1;
  float best_d = kWayDryShot;
  for (size_t k = 0; k < g.nodes.size(); k++) {
    if (is_wet(k) || !reach(static_cast<int32_t>(k))) continue;
    const float d = dist(g.nodes[k].origin, at);
    if (d < best_d) {
      best_d = d;
      best = static_cast<int32_t>(k);
    }
  }
  return best;
}

void way_leave_prey(WayThrough& w, std::span<const std::pair<int, int32_t>> preys, int left,
                    double t) {
  const auto e = static_cast<size_t>(left);
  if (left < 0 || e >= w.prey_tries.size() || e >= w.prey_left.size()) return;
  w.prey_tries[e]++;
  w.prey_left[e] = w.prey_tries[e] >= kWayTries ? kWayForever : t + kWayRetry_s;
  if (w.prey_tries[e] >= kWayTries) w.stats.given_up++;
  int32_t at = -1;
  for (const auto& [o, n] : preys) at = o == left ? n : at;
  if (at < 0) return;
  for (const auto& [o, n] : preys) {
    const auto k = static_cast<size_t>(o);
    if (o != left && n == at && k < w.prey_left.size())
      w.prey_left[k] = std::max(w.prey_left[k], t + kWayRetry_s);
  }
}

bool way_button_opens(std::span<const WayStep> steps, int door) {
  for (const WayStep& st : steps)
    if (st.kind == WayKind::button && !st.done && !st.ever)
      for (const int d : st.doors)
        if (d == door) return true;
  return false;
}

bool way_down_a_drop(const sb::NavGraph& g, const ge::ai::Search& search, int32_t node) {
  constexpr float kJumpedUp = 60;  // a drop this deep is not jumped back up, units
  size_t steps = 0;
  for (int32_t n = node, p = search.prev(n); p >= 0 && steps < g.nodes.size();
       n = p, p = search.prev(n), steps++) {
    const float down =
        g.nodes[static_cast<size_t>(p)].origin.z - g.nodes[static_cast<size_t>(n)].origin.z;
    if (down <= kJumpedUp) continue;
    const sb::NavLink* l = sb::pilot_parts::link_of(g, p, n);
    if (l != nullptr && l->kind == sb::NavKind::drop) return true;
  }
  return false;
}

bool way_door_coming(std::span<const WayStep> steps, std::span<const sb::NavMover> movers, int door,
                     double t) {
  constexpr double kUnderWay_s = 8;  // a lift's ride and its door, from the press
  const auto lift = [&](int e) {
    return std::any_of(movers.begin(), movers.end(), [&](const sb::NavMover& m) {
      return m.ent == e && sb::ridden(m) && !sb::moving_platform(m);
    });
  };
  return std::any_of(steps.begin(), steps.end(), [&](const WayStep& st) {
    return st.kind == WayKind::button && t - st.pressed_at <= kUnderWay_s && !lift(door) &&
           std::find(st.doors.begin(), st.doors.end(), door) != st.doors.end() &&
           std::any_of(st.doors.begin(), st.doors.end(), lift);
  });
}

bool way_waits_at(const sb::Pilot& p, int32_t door) {
  if (p.g == nullptr || p.k + 1 >= p.route.size()) return false;
  if (std::find(std::begin(p.barred), std::end(p.barred), door) != std::end(p.barred)) return true;
  if (p.mode != sb::PilotMode::wait || p.wait_s < kWayFoundIn_s) return false;
  const sb::NavLink* l = sb::pilot_parts::link_of(*p.g, p.route[p.k], p.route[p.k + 1]);
  return l != nullptr && l->mover == door;
}

}  // namespace ge::shooterbots::way_parts

namespace ge::shooterbots {

int64_t way_break_out(WayThrough& w, MapNav& nav, const ge::shooterbots::BotView& s, int me,
                      double t) {
  w.boxed = false;
  NavGraph& g = nav.graph;
  std::vector<uint8_t> reached(g.nodes.size(), 0);
  int32_t any = 0;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    reached[n] = w.search.reached(static_cast<int32_t>(n)) ? 1 : 0;
    any += reached[n];
  }
  if (any == 0) return 0;  // off the graph (in the air, in a liquid): nothing to leave from
  if (const int64_t in = nav_wade(g, nav.wade_links, nav.shallow, reached); in > 0) {
    if (w.log)
      w.log->push_back("  boxed in: the shallow slime is waded, " + std::to_string(in) +
                       " steps down into it open");
    w.rev_first.clear();  // the incoming links built again (`reach_back`)
    w.plan_at = -1;
    w.broke_out += in;
    return in;
  }
  // Each stretch of the flight clear in the live world, its doors and plats where they stand.
  const auto clear = [&](sh::Vec3f a, sh::Vec3f b) {
    const sh::HullTrace tr =
        sh::trace_move(s.sv, a, {-16, -16, -24}, {16, 16, 32}, b, sh::kTraceNoMonsters, me);
    if (tr.startsolid) return false;
    if (tr.fraction >= 1 || tr.ent <= 0) return true;
    // (A turning wheel's blade is gone a moment on: mine1's drill, in the hole of its bowl.)
    return length(s.sv.edicts[static_cast<size_t>(tr.ent)].avelocity) > 0;
  };
  // Proven at the server's gravity (the graph's at the game's usual: e1m8's is an eighth of it,
  // and its ledges are reached by its long jumps only).
  sh::MoveSettings move = nav.move;
  move.gravity = s.sv.set.move.gravity;
  // A jump rises jump_speed^2 / 2g (36 at the usual 800, 364 at e1m8's 100): the heights tried
  // up go with it, a margin under the top.
  NavBreakoutSettings set;
  constexpr float kJumpSpeed = 270, kRiseMargin = 0.8f;
  if (move.gravity > 0)
    set.up = std::max(set.up, kRiseMargin * kJumpSpeed * kJumpSpeed / (2 * move.gravity));
  // The steps left out of reach (a button, a key, a trigger) tried first.
  std::vector<int32_t> wanted;
  for (const WayStep& st : w.steps)
    if (!st.done && st.node >= 0 && !reached[static_cast<size_t>(st.node)] &&
        (st.kind == WayKind::button || st.kind == WayKind::key || st.kind == WayKind::trigger))
      wanted.push_back(st.node);
  set.wanted = wanted;
  // More landings toward each the oftener none was found: the same few again find none again.
  constexpr int kMostTurns = 3;
  set.wanted_tries <<= std::min(w.boxed_turns, kMostTurns);
  const NavBreakout b = nav_break_out(nav.world, move, g, reached, nav.trap, clear, set);
  if (w.log) {
    char line[320];
    std::snprintf(
        line, sizeof line,
        "  boxed in at %.1f s: %d floor nodes reached, %d not; the nearest not reached "
        "%.0f across (%.0f %.0f %.0f to %.0f %.0f %.0f); %d landings tried (%d toward %zu "
        "steps out of reach) in %d proofs, %zu ways out",
        t, b.reached, b.unreached, static_cast<double>(b.nearest),
        static_cast<double>(b.nearest_from.x), static_cast<double>(b.nearest_from.y),
        static_cast<double>(b.nearest_from.z), static_cast<double>(b.nearest_to.x),
        static_cast<double>(b.nearest_to.y), static_cast<double>(b.nearest_to.z), b.tried,
        b.wanted_tried, wanted.size(), b.proofs, b.links.size());
    w.log->push_back(line);
    // The links out that are shut to him, one for each mover and place that shuts them: where to
    // look for what holds him in.
    int told = 0;
    std::vector<std::array<int, 6>> said;
    for (size_t n = 0; n < g.nodes.size() && told < 24; n++) {
      const NavNode& at = g.nodes[n];
      for (int32_t k = 0; reached[n] && k < at.links && told < 24; k++) {
        const NavLink& l = g.links[static_cast<size_t>(at.first_link) + static_cast<size_t>(k)];
        if (reached[static_cast<size_t>(l.to)]) continue;
        const NavNode& to = g.nodes[static_cast<size_t>(l.to)];
        const std::array<int, 6> what{static_cast<int>(l.kind),
                                      l.mover,
                                      to.mover,
                                      static_cast<int>(to.origin.x / 256),
                                      static_cast<int>(to.origin.y / 256),
                                      static_cast<int>(to.origin.z / 64)};
        if (std::find(said.begin(), said.end(), what) != said.end()) continue;
        said.push_back(what);
        std::snprintf(line, sizeof line,
                      "    shut: %s from %.0f %.0f %.0f to %.0f %.0f %.0f (mover %d, in %d)",
                      nav_kind_name(l.kind), static_cast<double>(at.origin.x),
                      static_cast<double>(at.origin.y), static_cast<double>(at.origin.z),
                      static_cast<double>(to.origin.x), static_cast<double>(to.origin.y),
                      static_cast<double>(to.origin.z), l.mover, to.mover);
        w.log->push_back(line);
        told++;
      }
    }
    // And, when no way out was found, what he still has to do and what each step waits for.
    for (size_t k = 0; b.links.empty() && k < w.steps.size(); k++) {
      const WayStep& st = w.steps[k];
      if (st.done) continue;
      // A pressed button says no trigger box: where its node stands.
      const sh::Vec3f at =
          st.node >= 0 && length(st.lo) == 0 ? g.nodes[static_cast<size_t>(st.node)].origin : st.lo;
      std::snprintf(line, sizeof line,
                    "    undone: %s '%s' at %.0f %.0f %.0f node %d%s%s, %zu doors, target '%s'%s%s",
                    way_kind_name(st.kind), st.name.c_str(), static_cast<double>(at.x),
                    static_cast<double>(at.y), static_cast<double>(at.z), st.node,
                    st.node >= 0 && reached[static_cast<size_t>(st.node)] ? " reached" : "",
                    st.left_until > t ? " left" : "", st.doors.size(), st.target.c_str(),
                    st.gate.empty() ? "" : ", waits for ",
                    st.gate.empty() ? "" : st.gate.front().c_str());
      w.log->push_back(line);
    }
  }
  if (b.links.empty()) {
    w.boxed_turns++;
    return 0;
  }
  w.boxed_turns = 0;
  // A way out that leads to nothing he can do yet: the next step on is looked for soon, not half a
  // minute later (e1m8's ledge in the pyramid: four searches one after another, two minutes).
  constexpr double kNext_s = 5;
  w.boxed_at = t - kWayBoxed_s + kNext_s;
  nav_append_links(g, b.links);
  w.rev_first.clear();  // the incoming links built again (`reach_back`)
  w.plan_at = -1;
  w.broke_out += static_cast<int64_t>(b.links.size());
  return static_cast<int64_t>(b.links.size());
}

void way_waits_ride(WayThrough& w, const sb::Pilot& p, sh::Vec3f self, double t) {
  if (way_parts::dist(self, w.still_at) > kWayStill) w.ride_waited = 0;
  const auto comes_by = [&](size_t k) {
    if (p.g == nullptr || k + 1 >= p.route.size()) return false;
    const sb::NavNode& n = p.g->nodes[static_cast<size_t>(p.route[k])];
    for (int32_t i = 0; i < n.links; i++) {
      const sb::NavLink& l = p.g->links[static_cast<size_t>(n.first_link) + static_cast<size_t>(i)];
      if (l.to != p.route[k + 1] || l.mover < 0) continue;
      const auto m = std::find_if(p.g->movers.begin(), p.g->movers.end(),
                                  [&](const sb::NavMover& x) { return x.ent == l.mover; });
      return m != p.g->movers.end() && sb::moving_platform(*m) && m->calls.empty();
    }
    return false;
  };
  const bool waits =
      (p.mode == sb::PilotMode::wait || p.lift_braked) && (comes_by(p.k) || comes_by(p.k + 1));
  if (!waits) {
    w.ride_tick = -1;
    return;
  }
  const double ran = w.ride_tick >= 0 ? t - w.ride_tick : 0;
  w.ride_tick = t;
  if (w.ride_waited + ran > kWayRideWait_s) return;
  w.ride_waited += ran;
  w.step_since += ran;
  w.prey_since += ran;
  w.explore_since += ran;
  if (w.still_since >= 0) w.still_since += ran;
  w.prey_tick = w.prey_tick >= 0 ? w.prey_tick + ran : -1;
}

}  // namespace ge::shooterbots
