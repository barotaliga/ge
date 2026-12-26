// THE LADDERS OF THE MAP NAV (map_nav_parts.hpp): the climbs up the version 38 maps' ladder
// brushes, the world's and those on doors that lift them into place.
//
// ge:summary The map nav's ladders: climbs up, down ladder brushes, those on doors open with them
// ge:keywords map_nav_ladders ladder_links ladder-brush climb door-ladder ladder_climb_clear
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/map_nav_parts.hpp"
#include "bot/brain/way_parts.hpp"
#include "brush/map.hpp"
#include "shooter/ladder.hpp"
#include "shooter/trace.hpp"
#include "shooter/world.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

bool ladder_climb_clear(const ge::shooter::Server& sv, ge::shooter::Vec3f lmins,
                        ge::shooter::Vec3f lmaxs, ge::shooter::Vec3f o, float face, int32_t* met) {
  constexpr float kHalf = 16.25f;  // the box's half width, and a little: pressed to the face
  sh::Vec3f at = o;
  const auto across = [&](float v, float lo, float hi) {
    return hi - lo >= 2 * kHalf ? std::clamp(v, lo + kHalf, hi - kHalf) : (lo + hi) * 0.5f;
  };
  if (face == 0.f || face == 180.f) {
    at.x = face == 0.f ? lmins.x - kHalf : lmaxs.x + kHalf;
    at.y = across(o.y, lmins.y, lmaxs.y);
  } else {
    at.y = face == 90.f ? lmins.y - kHalf : lmaxs.y + kHalf;
    at.x = across(o.x, lmins.x, lmaxs.x);
  }
  const float top = lmaxs.z - kLadderClimbClear;
  if (top <= at.z) return true;
  const sh::HullTrace tr = sh::trace_move(sv, at, sh::kPlayerMins, sh::kPlayerMaxs,
                                          {at.x, at.y, top}, sh::kTraceNoMonsters, -1);
  const bool clear = !tr.startsolid && !tr.allsolid && tr.fraction >= 1;
  if (met != nullptr) *met = clear ? -1 : tr.ent;
  return clear;
}

namespace {

// THE LADDERS (`ladder_links`): every brush of ladder contents, as the box its axial sides
// bound, joined with the ladder brushes it touches into one ladder. A node standing or swimming
// beside it (from `kLadderFoot` under its foot to `kLadderMin` under its top; a ladder often runs
// on down past the floor it is climbed from), beside one face and within `kLadderBeside` of it,
// gets a link up to the nearest node standing at its top (from a step under the top to
// `kLadderAbove` over it, within `kLadderTop` across of the ladder): the climb the move makes
// facing the ladder with the view up, unproven by the nav's move (which has no ladders), timed at
// the climb's 200 units/s. One at the back of a niche as narrow as a player (ware1's out of the pit
// under its crates) has no node that near: then the nodes within `kLadderNiche` of its foot that
// his box goes straight to it from. And DOWN one: a node beside a face and well over the lowest
// node beside the same face gets a link to that, the climber's box clear all the way
// (`climbs_down`; security's shaft out of the hall is 450 units deep, a ledge at its top beside the
// ladder).
constexpr float kLadderBeside = 40, kLadderTop = 64, kLadderAbove = 64, kLadderFoot = 64;
constexpr float kLadderNiche = 88;
constexpr float kLadderMin = 48;  // a ladder this tall or more is climbed (a lower one is a step)
constexpr int32_t kLadderContents = 0x20000000;
constexpr int32_t kLadderSide = 0x8;  // a version 46 map's: a surface flag on a side

struct LadderBox {
  sh::Vec3f mins, maxs;
  int32_t door = -1;               // the door it is on, once that is open (`door_ladders`), or -1
  bool aside = false;              // that door starts open and brings it into place when it is used
  std::vector<int32_t> with = {};  // the other doors that open when it does (the lid over it)
};

// The brushes of brush models `models` of map `m`, a byte each.
std::vector<uint8_t> brushes_of(const ge::brush::Map& m, const std::vector<size_t>& models) {
  std::vector<uint8_t> in(m.brushes.size(), 0);
  std::vector<int32_t> stack;
  for (const size_t k : models) {
    if (k >= m.models.size()) continue;
    stack.assign(1, m.models[k].head_node);
    while (!stack.empty()) {
      const int32_t at = stack.back();
      stack.pop_back();
      if (at >= 0) {
        if (static_cast<size_t>(at) >= m.nodes.size()) continue;
        stack.push_back(m.nodes[static_cast<size_t>(at)].child[0]);
        stack.push_back(m.nodes[static_cast<size_t>(at)].child[1]);
        continue;
      }
      const size_t li = static_cast<size_t>(-(at + 1));
      if (li >= m.leaves.size()) continue;
      const ge::brush::Leaf& lf = m.leaves[li];
      for (uint32_t j = 0; j < lf.brushes; j++) {
        const size_t bi = static_cast<size_t>(lf.first_brush) + j;
        if (bi < m.leaf_brushes.size() && m.leaf_brushes[bi] < in.size())
          in[m.leaf_brushes[bi]] = 1;
      }
    }
  }
  return in;
}

// Whether door `b` starts open, off where the map drew it, until something fires its name.
bool drawn_aside(const sb::EntityBlock& b) {
  const char* cn = sb::block_value(b, "classname");
  return cn != nullptr && std::strcmp(cn, "func_door") == 0 && map_nav_parts::start_open(b) &&
         sb::block_value(b, "targetname") != nullptr;
}

// The brushes in the game: the world's, and those of each brush model an edict of `s` wears (a
// ladder of a model the mode never spawns, base2's trench ladder for deathmatch only, is none).
// Those of a door drawn aside are `door_ladders`'.
std::vector<uint8_t> brushes_in_game(const ge::shooterbots::BotView& s, const ge::brush::Map& m,
                                     const std::vector<sb::EntityBlock>& blocks) {
  std::vector<size_t> models{0};
  std::vector<int> aside;
  for (const sb::EntityBlock& b : blocks)
    if (const char* model = sb::block_value(b, "model"); model != nullptr && drawn_aside(b))
      aside.push_back(way_parts::edict_of(s, model));
  for (int e = 1; e < s.sv.num_edicts; e++) {
    const sh::Edict& d = s.sv.edicts[static_cast<size_t>(e)];
    if (d.free || d.modelindex <= 0 || static_cast<size_t>(d.modelindex) >= s.models.size())
      continue;
    if (std::find(aside.begin(), aside.end(), e) != aside.end()) continue;
    const std::string& name = s.models[static_cast<size_t>(d.modelindex)];
    if (name.size() < 2 || name[0] != '*') continue;
    const size_t k = static_cast<size_t>(std::atoi(name.c_str() + 1));
    models.push_back(k);
  }
  return brushes_of(m, models);
}

// Whether brush `b` is a ladder: by its contents, but in a version 46 map by a side's surface flag
// (there the contents bit says only that light passes, as through every window and grate).
bool ladder_brush(const ge::brush::Map& m, const ge::brush::Brush& b) {
  if (m.family != ge::brush::Family::v46) return (b.contents & kLadderContents) != 0;
  for (uint32_t k = 0; k < b.sides; k++) {
    const size_t si = static_cast<size_t>(b.first_side) + k;
    if (si < m.brush_sides.size() && (m.brush_sides[si].flags & kLadderSide) != 0) return true;
  }
  return false;
}

std::vector<LadderBox> ladder_boxes(const ge::brush::Map& m, const std::vector<uint8_t>& in) {
  std::vector<LadderBox> boxes;
  for (size_t bi = 0; bi < m.brushes.size(); bi++) {
    const ge::brush::Brush& b = m.brushes[bi];
    if (!in[bi] || !ladder_brush(m, b)) continue;
    LadderBox box{{-1e9f, -1e9f, -1e9f}, {1e9f, 1e9f, 1e9f}};
    for (uint32_t k = 0; k < b.sides; k++) {
      const size_t si = static_cast<size_t>(b.first_side) + k;
      if (si >= m.brush_sides.size()) break;
      const size_t pi = m.brush_sides[si].plane;
      if (pi >= m.planes.size()) continue;
      const ge::brush::Plane& pl = m.planes[pi];
      for (int i = 0; i < 3; i++) {
        if (pl.n[i] == 1) box.maxs[i] = std::min(box.maxs[i], pl.d);
        if (pl.n[i] == -1) box.mins[i] = std::max(box.mins[i], -pl.d);
      }
    }
    bool ok = true;
    for (int i = 0; i < 3; i++) ok = ok && box.mins[i] > -1e8f && box.maxs[i] < 1e8f;
    if (ok && box.mins.x < box.maxs.x && box.mins.y < box.maxs.y && box.mins.z < box.maxs.z)
      boxes.push_back(box);
  }
  // Brushes that touch are one ladder (a tall one is built of several).
  for (bool joined = true; joined;) {
    joined = false;
    for (size_t i = 0; i < boxes.size() && !joined; i++)
      for (size_t j = i + 1; j < boxes.size() && !joined; j++) {
        bool meet = true;
        for (int k = 0; k < 3; k++)
          meet = meet && boxes[i].mins[k] <= boxes[j].maxs[k] + 1 &&
                 boxes[j].mins[k] <= boxes[i].maxs[k] + 1;
        if (!meet) continue;
        for (int k = 0; k < 3; k++) {
          boxes[i].mins[k] = std::min(boxes[i].mins[k], boxes[j].mins[k]);
          boxes[i].maxs[k] = std::max(boxes[i].maxs[k], boxes[j].maxs[k]);
        }
        boxes.erase(boxes.begin() + static_cast<std::ptrdiff_t>(j));
        joined = true;
      }
  }
  return boxes;
}

// The ladders on doors that slide up out of the floor when they are opened (ware1's, out of the
// tracks' bed up to the hall over them), each where its door stands open: climbed once it is. And
// those on doors drawn aside (hangar2's, let down in the water), each where the map drew it. A
// lid the same name opens is no roof over one (hangar2's hatch in the cellar's ceiling).
std::vector<LadderBox> door_ladders(const ge::shooterbots::BotView& s, const ge::brush::Map& m,
                                    const std::vector<sb::EntityBlock>& blocks) {
  constexpr float kLip = 8;  // a door's lip unless it says, units
  std::vector<LadderBox> out;
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    const char* an = sb::block_value(b, "angle");
    const char* model = sb::block_value(b, "model");
    const bool aside = drawn_aside(b);
    if (!cn || std::strcmp(cn, "func_door") != 0 || !model || model[0] != '*') continue;
    if (!aside && (map_nav_parts::start_open(b) || !an || std::atoi(an) != -1)) continue;
    const size_t k = static_cast<size_t>(std::atoi(model + 1));
    const int e = way_parts::edict_of(s, model);
    if (e < 0 || k == 0 || k >= m.models.size()) continue;
    const ge::brush::Model& bm = m.models[k];
    const char* lp = sb::block_value(b, "lip");
    const float lip = lp ? static_cast<float>(std::atof(lp)) : kLip;
    const float up =
        aside ? 0 : s.sv.edicts[static_cast<size_t>(e)].origin.z + bm.maxs[2] - bm.mins[2] - lip;
    std::vector<int32_t> with;
    const char* name = sb::block_value(b, "targetname");
    for (const sb::EntityBlock& o : blocks) {
      const char* oc = sb::block_value(o, "classname");
      const char* on = sb::block_value(o, "targetname");
      const char* om = sb::block_value(o, "model");
      if (name && on && om && oc && std::strcmp(oc, "func_door") == 0 &&
          std::strcmp(on, name) == 0 && !map_nav_parts::start_open(o))
        if (const int32_t oe = way_parts::edict_of(s, om); oe >= 0 && oe != e) with.push_back(oe);
    }
    for (LadderBox L : ladder_boxes(m, brushes_of(m, {k}))) {
      L.mins.z += up;
      L.maxs.z += up;
      L.door = e;
      L.aside = aside;
      L.with = with;
      out.push_back(L);
    }
  }
  return out;
}

// Whether edict `e` is a leaf that turns off its hole when its name is fired, shut until then.
bool turning_lid(const ge::shooterbots::BotView& s, const std::vector<sb::EntityBlock>& blocks,
                 int32_t e) {
  if (e <= 0) return false;
  return std::any_of(blocks.begin(), blocks.end(), [&](const sb::EntityBlock& b) {
    const char* cn = sb::block_value(b, "classname");
    const char* model = sb::block_value(b, "model");
    return cn != nullptr && model != nullptr && std::strcmp(cn, "func_door_rotating") == 0 &&
           !map_nav_parts::start_open(b) && sb::block_value(b, "targetname") != nullptr &&
           way_parts::edict_of(s, model) == e;
  });
}

// The face of ladder `L` that `o` is beside, within `near` of it, as the heading into it, or -1.
float face_beside(const LadderBox& L, sh::Vec3f o, float near) {
  const float ox = o.x < L.mins.x ? L.mins.x - o.x : o.x > L.maxs.x ? o.x - L.maxs.x : 0;
  const float oy = o.y < L.mins.y ? L.mins.y - o.y : o.y > L.maxs.y ? o.y - L.maxs.y : 0;
  if ((ox > 0) == (oy > 0) || ox + oy > near) return -1;
  return ox > 0 ? (o.x < L.mins.x ? 0.f : 180.f) : (o.y < L.mins.y ? 90.f : 270.f);
}

// Whether his box goes straight from `o` to the foot of ladder `L`, facing `face` into it.
bool straight_to_foot(const ge::shooter::Server& sv, const LadderBox& L, sh::Vec3f o, float face) {
  constexpr float kOff = 16.25f;  // the box's half width, and a little
  sh::Vec3f to = o;
  if (face == 0.f || face == 180.f) {
    to.x = face == 0.f ? L.mins.x - kOff : L.maxs.x + kOff;
    to.y = std::clamp(o.y, L.mins.y, L.maxs.y);
  } else {
    to.y = face == 90.f ? L.mins.y - kOff : L.maxs.y + kOff;
    to.x = std::clamp(o.x, L.mins.x, L.maxs.x);
  }
  const sh::HullTrace tr =
      sh::trace_move(sv, o, sh::kPlayerMins, sh::kPlayerMaxs, to, sh::kTraceNoMonsters, -1);
  return !tr.startsolid && tr.fraction >= 1;
}

// The climbs DOWN ladder `L` (one of the world's), added to `out`.
void climbs_down(const ge::shooterbots::BotView& s, const sb::NavGraph& g, const LadderBox& L,
                 std::vector<sb::NavExtraLink>& out) {
  constexpr float kDeep = 128;  // a shorter way down is dropped
  constexpr float kNear = 56;   // the shaft's ledge and floor beside it, units
  constexpr float kFoot = 24;   // a node's height over the floor he comes down to, units
  struct Beside {
    int32_t node;
    float face;
  };
  std::vector<Beside> by;
  for (size_t n = 0; n < g.nodes.size(); n++) {
    const sh::Vec3f o = g.nodes[n].origin;
    if (o.z < L.mins.z - kLadderFoot || o.z > L.maxs.z) continue;
    if (const float face = face_beside(L, o, kNear); face >= 0)
      by.push_back({static_cast<int32_t>(n), face});
  }
  const auto at = [&](const Beside& b) { return g.nodes[static_cast<size_t>(b.node)].origin; };
  for (const Beside& a : by) {
    if (g.nodes[static_cast<size_t>(a.node)].swim) continue;
    const Beside* low = nullptr;
    float low_d = 1e30f;
    for (const Beside& b : by) {
      if (b.face != a.face || at(a).z - at(b).z < kDeep) continue;
      const float d = sh::length(sh::Vec3f{at(b).x - at(a).x, at(b).y - at(a).y, 0});
      const float higher = low != nullptr ? at(b).z - at(*low).z : -1e30f;
      if (higher > kFoot || (higher >= -kFoot && d >= low_d)) continue;
      low = &b;
      low_d = d;
    }
    if (low == nullptr) continue;
    // Clear from his ledge down to the foot, pressed to the face.
    LadderBox run = L;
    run.maxs.z = at(a).z + kLadderClimbClear;
    if (!ladder_climb_clear(s.sv, run.mins, run.maxs, at(*low), a.face, nullptr)) continue;
    sb::NavExtraLink e{a.node, low->node, sb::NavKind::walk,
                       1.0f + (at(a).z - at(*low).z) / sh::kLadderSpeed};
    e.ladder = true;
    e.face = a.face;
    out.push_back(e);
  }
}

// The climb up ladder `L` (one of the world's) from node `a`, facing `face`, left SIDEWAYS: a
// ladder that goes on up past the floor beside it into a wall has no floor at its top (cool1's, out
// of the bottom of its shaft: the ledge is 36 under the top, a step to the right). He lets go
// `kLeaveOver` above that floor, his box clear up to there, across to it and down on it. `to` is -1
// where there is none.
sb::NavExtraLink climb_aside(const ge::shooterbots::BotView& s, const sb::NavGraph& g,
                             const LadderBox& L, int32_t a, float face) {
  constexpr float kLeaveOver = 44;  // let go this far over the floor beside it, units
  constexpr float kHangs = 12;      // his feet this far under the ladder's top still hang on it
  constexpr float kReach = 48;      // across to a node, in the fall from there
  constexpr float kOff = 16.25f;    // the box's half width, and a little
  const auto at = [&](int32_t n) { return g.nodes[static_cast<size_t>(n)].origin; };
  const sh::Vec3f o = at(a);
  sb::NavExtraLink e{a, -1, sb::NavKind::walk, 0};
  e.ladder = true;
  e.face = face;
  float best = kReach * kReach;
  for (size_t b = 0; b < g.nodes.size(); b++) {
    const sh::Vec3f t = g.nodes[b].origin;
    const float up = t.z + kLeaveOver;
    if (g.nodes[b].swim || t.z < o.z + kLadderMin || up + sh::kPlayerMins.z > L.maxs.z - kHangs)
      continue;
    sh::Vec3f hung{(L.mins.x + L.maxs.x) / 2, (L.mins.y + L.maxs.y) / 2, up};
    if (face == 0.f || face == 180.f)
      hung.x = face == 0.f ? L.mins.x - kOff : L.maxs.x + kOff;
    else
      hung.y = face == 90.f ? L.mins.y - kOff : L.maxs.y + kOff;
    const float d = (t.x - hung.x) * (t.x - hung.x) + (t.y - hung.y) * (t.y - hung.y);
    if (d >= best) continue;
    const auto clear = [&](sh::Vec3f from, sh::Vec3f to) {
      const sh::HullTrace tr = sh::trace_move(s.sv, from, sh::kPlayerMins, sh::kPlayerMaxs, to,
                                              sh::kTraceNoMonsters, -1);
      return !tr.startsolid && !tr.allsolid && tr.fraction >= 1;
    };
    const sh::Vec3f over{t.x, t.y, up};
    if (!clear({hung.x, hung.y, o.z}, hung) || !clear(hung, over) ||
        !clear(over, t + sh::Vec3f{0, 0, 1}))
      continue;
    best = d;
    e.to = static_cast<int32_t>(b);
    e.leave_z = up;
    e.time_s = 1.0f + (up - o.z) / sh::kLadderSpeed;
  }
  return e;
}

// The swim nodes beside ladder `L` a swimmer takes it from: beside each face, the highest there are
// (a byte a node). The ones under them swim up to those.
std::vector<uint8_t> highest_swum(const sb::NavGraph& g, const LadderBox& L) {
  constexpr float kLevel = 8;  // nodes of one height, units
  std::vector<uint8_t> out(g.nodes.size(), 0);
  const auto face_of = [&](size_t n) {
    const sh::Vec3f o = g.nodes[n].origin;
    if (!g.nodes[n].swim || o.z < L.mins.z - kLadderFoot || o.z > L.maxs.z - kLadderMin) return -1;
    return static_cast<int>(face_beside(L, o, kLadderBeside));
  };
  float high[4] = {-1e30f, -1e30f, -1e30f, -1e30f};  // by the face, a quarter turn each
  for (size_t n = 0; n < g.nodes.size(); n++)
    if (const int f = face_of(n); f >= 0)
      high[f / 90] = std::max(high[f / 90], g.nodes[n].origin.z);
  for (size_t n = 0; n < g.nodes.size(); n++)
    if (const int f = face_of(n); f >= 0 && g.nodes[n].origin.z >= high[f / 90] - kLevel)
      out[n] = 1;
  return out;
}

}  // namespace

namespace map_nav_parts {

std::vector<sb::NavExtraLink> ladder_links(const ge::shooterbots::BotView& s, const sb::NavGraph& g,
                                           const ge::brush::Map& m,
                                           const std::vector<sb::EntityBlock>& blocks,
                                           std::vector<int32_t>& doors,
                                           std::vector<MapNav::LidClimb>& lids, bool swimmers) {
  constexpr float kOverhead = 64;  // a door's ladder reaches at most this over the floor it goes to
  std::vector<sb::NavExtraLink> out;
  std::vector<LadderBox> all = ladder_boxes(m, brushes_in_game(s, m, blocks));
  const std::vector<LadderBox> on_doors = door_ladders(s, m, blocks);
  all.insert(all.end(), on_doors.begin(), on_doors.end());
  for (const LadderBox& L : on_doors)
    if (L.aside && std::find(doors.begin(), doors.end(), L.door) == doors.end())
      doors.push_back(L.door);
  for (const LadderBox& L : all) {
    if (L.maxs.z - L.mins.z < kLadderMin) continue;
    if (L.door < 0 && !swimmers) climbs_down(s, g, L, out);
    const std::vector<uint8_t> top = swimmers ? highest_swum(g, L) : std::vector<uint8_t>{};
    // The climb from node `a`, facing `face`, given its link: whether there is one.
    const auto climb = [&](size_t a, float face) {
      const sh::Vec3f o = g.nodes[a].origin;
      int32_t met = -1, lid = -1;
      if (!ladder_climb_clear(s.sv, L.mins, L.maxs, o, face, &met) &&
          std::find(L.with.begin(), L.with.end(), met) == L.with.end()) {
        // (A lid that opens with the ladder's door is out of the way by then.)
        if (!turning_lid(s, blocks, met)) return false;
        lid = met;
      }
      int32_t best = -1;
      float best_d = 1e30f;
      for (size_t b = 0; b < g.nodes.size(); b++) {
        const sb::NavNode& nb = g.nodes[b];
        const sh::Vec3f t = nb.origin;
        const float under = L.door >= 0 ? kOverhead : 18;
        if (nb.swim || t.z < L.maxs.z - under || t.z > L.maxs.z + kLadderAbove) continue;
        if (L.door >= 0 || lid >= 0) {  // over it and on, the way he faces on it
          const float on = face == 0.f     ? t.x - L.maxs.x
                           : face == 90.f  ? t.y - L.maxs.y
                           : face == 180.f ? L.mins.x - t.x
                                           : L.mins.y - t.y;
          if (on < -sh::kPlayerMaxs.x) continue;
        }
        const float tx = t.x < L.mins.x ? L.mins.x - t.x : t.x > L.maxs.x ? t.x - L.maxs.x : 0;
        const float ty = t.y < L.mins.y ? L.mins.y - t.y : t.y > L.maxs.y ? t.y - L.maxs.y : 0;
        if (tx > kLadderTop || ty > kLadderTop) continue;
        const float d = (t.x - o.x) * (t.x - o.x) + (t.y - o.y) * (t.y - o.y);
        if (d < best_d) {
          best_d = d;
          best = static_cast<int32_t>(b);
        }
      }
      if (best < 0) return false;
      const float rise = g.nodes[static_cast<size_t>(best)].origin.z - o.z;
      sb::NavExtraLink e{static_cast<int32_t>(a), best, sb::NavKind::walk, 0.5f + rise / 200.f};
      e.ladder = true;
      e.face = face;
      e.mover = L.door;
      if (lid >= 0)
        lids.push_back({e, lid});
      else
        out.push_back(e);
      return true;
    };
    bool climbed = false;
    for (size_t a = 0; a < g.nodes.size(); a++) {
      const sh::Vec3f o = g.nodes[a].origin;
      if (swimmers && !top[a]) continue;
      if (o.z < L.mins.z - kLadderFoot || o.z > L.maxs.z - kLadderMin) continue;
      // Beside one face, and which way it faces (the heading into the ladder).
      const float face = face_beside(L, o, kLadderBeside);
      if (face >= 0 && climb(a, face)) climbed = true;
    }
    // None to its top: up it to a floor beside it.
    for (size_t a = 0; a < g.nodes.size() && !climbed && L.door < 0; a++) {
      const sh::Vec3f o = g.nodes[a].origin;
      if (swimmers && !top[a]) continue;
      if (o.z < L.mins.z - kLadderFoot || o.z > L.maxs.z - kLadderMin) continue;
      const float face = face_beside(L, o, kLadderBeside);
      if (face < 0) continue;
      if (const sb::NavExtraLink e = climb_aside(s, g, L, static_cast<int32_t>(a), face); e.to >= 0)
        out.push_back(e);
    }
    for (size_t a = 0; a < g.nodes.size() && !climbed && !swimmers && L.door < 0; a++) {
      const sh::Vec3f o = g.nodes[a].origin;
      if (g.nodes[a].swim || std::fabs(o.z + sh::kPlayerMins.z - L.mins.z) > kLadderFoot) continue;
      const float face = face_beside(L, o, kLadderNiche);
      if (face >= 0 && straight_to_foot(s.sv, L, o, face)) climb(a, face);
    }
  }
  return out;
}

}  // namespace map_nav_parts

}  // namespace ge::shooterbots
