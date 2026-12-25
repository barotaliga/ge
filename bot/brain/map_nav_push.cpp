// The pushes' ways in a real map's nav (map_nav_parts.hpp): a `trigger_push` by its angle and
// speed, or a jump pad aimed at its target, flown out to where it sets a player down.
//
// ge:summary The map nav's pushes: updrafts, pushes by angle, jump pads aimed at a target
// ge:keywords push_links cut_draft_falls pad_launch trigger-push jump-pad updraft map-nav
// ge:skill shooterbots bots
// ge:test tests/shooterbots_map_nav_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

#include "bot/brain/map_nav_parts.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/pmove.hpp"

namespace ge::shooterbots::map_nav_parts {

namespace {

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

// A jump pad's throw (a `trigger_push` with a `target`, Quake III Arena's): from its box's middle,
// the launch that lands on the target's origin at the top of its arc under `gravity`. False when
// the target is missing or no higher than the pad.
bool pad_launch(const std::vector<sb::EntityBlock>& blocks, const char* target, const ModelBox& box,
                float gravity, sh::Vec3f& v) {
  for (const sb::EntityBlock& d : blocks) {
    const char* dn = sb::block_value(d, "targetname");
    const char* org = sb::block_value(d, "origin");
    if (!dn || !org || std::strcmp(dn, target) != 0) continue;
    const sh::Vec3f top = origin_of(org);
    const sh::Vec3f from = (box.mins + box.maxs) * 0.5f;
    if (top.z <= from.z || gravity <= 0) return false;
    const float rise_s = std::sqrt(2 * (top.z - from.z) / gravity);
    const sh::Vec3f flat{top.x - from.x, top.y - from.y, 0};
    v = flat * (1 / rise_s);
    v.z = rise_s * gravity;
    return true;
  }
  return false;
}

}  // namespace

// Whether a push is on from the start. One with a name is taken for one turned on later, but a
// draught up in a version 38 map: there a name only lets a button take it away for good (hangar2's
// fan, whose draught is the one way up to the button that stops it), or marks one that starts off
// (flag 2).
static bool push_on(const ge::shooter::MapSpec& spec, const sb::EntityBlock& b) {
  if (!sb::block_value(b, "targetname")) return true;
  const char* flags = sb::block_value(b, "spawnflags");
  const char* angle = sb::block_value(b, "angle");
  return spec.brushes != nullptr && angle && std::atoi(angle) == -1 &&
         ((flags ? std::atoi(flags) : 0) & 2) == 0;
}

// Every push that is on from the start, and the velocity it gives whoever is in it (its speed times
// ten along its angle; straight up for -1).
struct Push {
  ModelBox box;
  sh::Vec3f v;
  bool stoppable = false;  // it has a name: a button may take it away
};
std::vector<Push> pushes_of(const ge::shooter::MapSpec& spec,
                            const std::vector<sb::EntityBlock>& blocks,
                            const sh::MoveSettings& move) {
  std::vector<Push> all;
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    if (!cn || std::strcmp(cn, "trigger_push") != 0 || !push_on(spec, b)) continue;
    const char* model = sb::block_value(b, "model");
    if (!model || model[0] != '*' || std::atoi(model + 1) <= 0) continue;
    const ModelBox box = model_box(spec, std::atoi(model + 1));
    if (!box.ok) continue;
    const bool stoppable = sb::block_value(b, "targetname") != nullptr;
    const char* target = sb::block_value(b, "target");
    sh::Vec3f thrown;
    if (target && pad_launch(blocks, target, box, move.gravity, thrown)) {
      all.push_back({box, thrown, stoppable});
      continue;
    }
    const char* av = sb::block_value(b, "angle");
    const char* sv = sb::block_value(b, "speed");
    const double angle = av ? std::atof(av) : 0;
    const float speed = 10 * (sv && std::atof(sv) > 0 ? static_cast<float>(std::atof(sv)) : 1000);
    const double a = angle * ge::core::kPi / 180;
    const sh::Vec3f v = angle == -1 ? sh::Vec3f{0, 0, speed}
                        : angle == -2
                            ? sh::Vec3f{0, 0, -speed}
                            : sh::Vec3f{static_cast<float>(ge::core::libm::cos(a)) * speed,
                                        static_cast<float>(ge::core::libm::sin(a)) * speed, 0};
    all.push_back({box, v, stoppable});
  }
  return all;
}

// A push's ways (`trigger_push`): from each node in its brush (walked into, as a teleporter's) to
// the node where it throws him: up (angle -1), the nearest node standing over its top within
// kPushLand across; across (a heading), the nearest beyond its far face. e3m5 starts under one
// ("Jump up here"), the only way out of its first room.
std::vector<sb::NavExtraLink> push_links(const sb::NavGraph& g, const ge::shooter::MapSpec& spec,
                                         const std::vector<sb::EntityBlock>& blocks,
                                         const sh::MoveWorld& world, const sh::MoveSettings& move) {
  constexpr float kPushLand = 256;
  constexpr float kPushOver = 160;   // its landing at most this far over its top, units
  constexpr float kPushJump = 44;    // a standing jump's rise (its apex near 45), near enough
  constexpr float kPushMiddle = 20;  // an updraft's middle: this far in from its sides, units
  constexpr float kPushDown = 64;    // a flight's landing node at most this far from where it lands
  constexpr float kStepHeightNav = 32;  // and within this of its height, units
  std::vector<sb::NavExtraLink> out;
  const std::vector<Push> all = pushes_of(spec, blocks, move);
  const auto in_push = [&](sh::Vec3f o) {
    for (size_t k = 0; k < all.size(); k++) {
      const ModelBox& p = all[k].box;
      if (o.x + 16 > p.mins.x && o.x - 16 < p.maxs.x && o.y + 16 > p.mins.y &&
          o.y - 16 < p.maxs.y && o.z + 32 > p.mins.z && o.z - 24 < p.maxs.z)
        return static_cast<int>(k);
    }
    return -1;
  };
  // Where a player let go in push `self` at `start` comes down, carried on through every push he
  // flies into (e3m5's tube up into a draft south, into another, then a long fall onto the far
  // ledge, 800 units on): false when he falls back into `self` (an updraft's top, left by the
  // keys, not by the draft) or is still in the air after kFlight_s.
  constexpr int kFlightSteps = 400;
  constexpr float kMaxVelocity = 2000;  // sv_maxvelocity's default, units/s  // ~5 s of 13 ms moves
  const auto fly = [&](size_t self, sh::Vec3f start, sh::Vec3f& at, float& secs) {
    sh::MoveState st;
    st.origin = start;
    st.maxspeed = move.maxspeed;
    sh::MoveCmd c;
    c.msec = 13;
    bool out_of_self = false;
    for (int i = 0; i < kFlightSteps; i++) {
      const int in = in_push(st.origin);
      if (in >= 0) {
        if (static_cast<size_t>(in) == self && out_of_self) return false;
        st.velocity = all[static_cast<size_t>(in)].v;
        st.ground = -1;
      }
      // The server bounds every component to sv_maxvelocity: a push's 10000 units/s flies 2000.
      for (float* c3 : {&st.velocity.x, &st.velocity.y, &st.velocity.z})
        *c3 = std::clamp(*c3, -kMaxVelocity, kMaxVelocity);
      if (in < 0 || static_cast<size_t>(in) != self) out_of_self = true;
      sh::player_move(st, c, move, world);
      if (st.ground >= 0 && in_push(st.origin) < 0) {
        at = st.origin;
        secs = static_cast<float>(i + 1) * 0.013f;
        return true;
      }
    }
    return false;
  };
  for (const sb::EntityBlock& b : blocks) {
    const char* cn = sb::block_value(b, "classname");
    if (!cn || std::strcmp(cn, "trigger_push") != 0 || !push_on(spec, b)) continue;
    const char* model = sb::block_value(b, "model");
    if (!model || model[0] != '*' || std::atoi(model + 1) <= 0) continue;
    const ModelBox box = model_box(spec, std::atoi(model + 1));
    if (!box.ok) continue;
    const char* av = sb::block_value(b, "angle");
    const double angle = av ? std::atof(av) : 0;
    const char* target = sb::block_value(b, "target");
    sh::Vec3f thrown;
    const bool pad = target && pad_launch(blocks, target, box, move.gravity, thrown);
    if (!pad && angle == -2) continue;  // down: no way anywhere new
    const bool up = !pad && angle == -1;
    const double a = angle * ge::core::kPi / 180;
    float dx = up ? 0.0f : static_cast<float>(ge::core::libm::cos(a));
    float dy = up ? 0.0f : static_cast<float>(ge::core::libm::sin(a));
    if (pad) {  // across toward where it throws him
      sh::Vec3f flat{thrown.x, thrown.y, 0};
      if (sh::normalize(flat) > 0) {
        dx = flat.x;
        dy = flat.y;
      }
    }
    const sh::Vec3f mid = (box.mins + box.maxs) * 0.5f;
    // Where he leaves it.
    const sh::Vec3f exit = up ? sh::Vec3f{mid.x, mid.y, box.maxs.z}
                              : sh::Vec3f{mid.x + dx * (box.maxs.x - box.mins.x) * 0.5f,
                                          mid.y + dy * (box.maxs.y - box.mins.y) * 0.5f, mid.z};
    int32_t land = -1;
    float land_d = kPushLand;
    size_t self = 0;  // this push in `all`
    while (self + 1 < all.size() &&
           (all[self].box.mins.x != box.mins.x || all[self].box.mins.y != box.mins.y ||
            all[self].box.mins.z != box.mins.z))
      self++;
    // Flown: the node where the flight comes down.
    sh::Vec3f down{0, 0, 0};
    float flight_s = 0;
    const sh::Vec3f from = up ? sh::Vec3f{mid.x, mid.y, box.mins.z + 24} : mid;
    const bool flown = fly(self, from, down, flight_s);
    if (flown) {
      float best = kPushDown;
      for (size_t n = 0; n < g.nodes.size(); n++) {
        const sh::Vec3f o = g.nodes[n].origin;
        if (g.nodes[n].swim || o.z > down.z + kStepHeightNav || o.z < down.z - kStepHeightNav)
          continue;
        const float d =
            std::sqrt((o.x - down.x) * (o.x - down.x) + (o.y - down.y) * (o.y - down.y));
        if (d < best) {
          land = static_cast<int32_t>(n);
          best = d;
        }
      }
    }
    const bool guess = land < 0;  // not flown, or no floor where it comes down
    for (size_t n = 0; guess && n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      if (g.nodes[n].swim) continue;
      const bool inside = o.x + 16 > box.mins.x && o.x - 16 < box.maxs.x && o.y + 16 > box.mins.y &&
                          o.y - 16 < box.maxs.y && o.z + 32 > box.mins.z && o.z - 24 < box.maxs.z;
      if (inside) continue;
      // A floor up at its top: not one beside it below, nor one far over it (e3m5's air tube's
      // landing is the ledge at its top, not the roof a floor above).
      if (up && (o.z < box.maxs.z - 64 || o.z > box.maxs.z + kPushOver)) continue;
      const float ex = o.x - exit.x, ey = o.y - exit.y, ez = o.z - exit.z;
      const float d = std::sqrt(ex * ex + ey * ey + ez * ez);
      if (!up && ex * dx + ey * dy < 0) continue;  // ahead of its face only
      if (d < land_d) {
        land = static_cast<int32_t>(n);
        land_d = d;
      }
    }
    if (land < 0) continue;
    const float height = up ? box.maxs.z - box.mins.z : 0.0f;
    // An updraft is walked into from its middle: the walk's end is what he steers for on the way
    // up, and one by its edge held him under the lip of e3m5's tube top, the draft pinning him to
    // the roof beside the opening for the whole map. Its edge only when its middle holds none.
    const auto middle = [&](sh::Vec3f o) {
      return o.x >= box.mins.x + kPushMiddle && o.x <= box.maxs.x - kPushMiddle &&
             o.y >= box.mins.y + kPushMiddle && o.y <= box.maxs.y - kPushMiddle;
    };
    bool any_middle = false, jump_middle = false;  // stood in, jumped into from under it
    for (size_t n = 0; up && n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      if (g.nodes[n].swim || static_cast<int32_t>(n) == land || !middle(o)) continue;
      any_middle |= o.z + 32 >= box.mins.z && o.z - 24 <= box.maxs.z;
      jump_middle |= o.z + 32 < box.mins.z && o.z + 32 + kPushJump >= box.mins.z;
    }
    // The draught takes him straight up from where he steps into it, whatever he presses: under a
    // ceiling's edge it holds him there (hangar2's fan shaft, walked into from its south side: half
    // a minute at its lip). Only from where nothing is over him, when there is such a place.
    const auto held_under = [&](sh::Vec3f o) {
      return up && o.z < box.maxs.z &&
             sh::player_trace(world, o, {o.x, o.y, box.maxs.z}).fraction < 1;
    };
    const auto steps_in = [&](sh::Vec3f o) {
      return o.x + 16 >= box.mins.x && o.x - 16 <= box.maxs.x && o.y + 16 >= box.mins.y &&
             o.y - 16 <= box.maxs.y && o.z + 32 >= box.mins.z && o.z - 24 <= box.maxs.z;
    };
    const bool any_clear = up && std::ranges::any_of(g.nodes, [&](const sb::NavNode& n) {
                             return !n.swim && &n != &g.nodes[static_cast<size_t>(land)] &&
                                    steps_in(n.origin) && (!any_middle || middle(n.origin)) &&
                                    !held_under(n.origin);
                           });
    for (size_t n = 0; n < g.nodes.size(); n++) {
      const sh::Vec3f o = g.nodes[n].origin;
      if (g.nodes[n].swim || static_cast<int32_t>(n) == land) continue;
      if (any_clear && steps_in(o) && held_under(o)) continue;
      if (o.x + 16 < box.mins.x || o.x - 16 > box.maxs.x || o.y + 16 < box.mins.y ||
          o.y - 16 > box.maxs.y || o.z - 24 > box.maxs.z)
        continue;
      if (any_middle && o.z + 32 >= box.mins.z && !middle(o)) continue;
      if (o.z + 32 < box.mins.z) {
        // Under it, out of reach standing: a standing jump into it from a node well inside its
        // plan (e3m5's "Jump up here"), the push carrying him on to the landing.
        if (!up || o.z + 32 + kPushJump < box.mins.z || o.x < box.mins.x + 8 ||
            o.x > box.maxs.x - 8 || o.y < box.mins.y + 8 || o.y > box.maxs.y - 8 ||
            (jump_middle && !middle(o)))
          continue;
        sb::NavExtraLink e{static_cast<int32_t>(n), land, sb::NavKind::jump, 1.5f + height / 400};
        e.updraft = true;
        out.push_back(e);
        continue;
      }
      sb::NavExtraLink e{static_cast<int32_t>(n), land, sb::NavKind::walk, 1.0f + height / 400};
      e.teleport = true;  // walked into, then carried
      out.push_back(e);
    }
  }
  return out;
}

std::vector<sb::NavBox> narrow_drafts(const ge::shooter::MapSpec& spec,
                                      const std::vector<sb::EntityBlock>& blocks,
                                      const sh::MoveSettings& move) {
  constexpr float kNarrow = 40;  // as wide as twice an updraft's middle, or less: units
  std::vector<sb::NavBox> out;
  for (const Push& p : pushes_of(spec, blocks, move)) {
    const sh::Vec3f size = p.box.maxs - p.box.mins;
    if (p.v.z > 0 && p.v.x == 0 && p.v.y == 0 && (size.x <= kNarrow || size.y <= kNarrow))
      out.push_back({p.box.mins, p.box.maxs});
  }
  return out;
}

int64_t cut_draft_falls(sb::NavGraph& g, const ge::shooter::MapSpec& spec,
                        const std::vector<sb::EntityBlock>& blocks, const sh::MoveSettings& move) {
  constexpr float kFall = 40;          // a way down this much or more is a fall
  constexpr float kHoldsUp_ups = 300;  // a draft up at this speed or more throws a faller back
  const std::vector<Push> all = pushes_of(spec, blocks, move);
  const auto in_draft = [&](sh::Vec3f from, sh::Vec3f to) {
    if (from.z - to.z < kFall) return false;
    return std::any_of(all.begin(), all.end(), [&](const Push& p) {
      return !p.stoppable && p.v.z >= kHoldsUp_ups && from.z - 24 >= p.box.maxs.z &&
             to.z - 24 < p.box.maxs.z && to.x + 16 > p.box.mins.x && to.x - 16 < p.box.maxs.x &&
             to.y + 16 > p.box.mins.y && to.y - 16 < p.box.maxs.y;
    });
  };
  std::vector<sb::NavLink> links;
  links.reserve(g.links.size());
  int64_t cut = 0;
  for (sb::NavNode& n : g.nodes) {
    const auto first = static_cast<int32_t>(links.size());
    for (int32_t k = 0; k < n.links; k++) {
      const sb::NavLink& l = g.links[static_cast<size_t>(n.first_link) + static_cast<size_t>(k)];
      if (in_draft(n.origin, g.nodes[static_cast<size_t>(l.to)].origin)) {
        cut++;
        continue;
      }
      links.push_back(l);
    }
    n.first_link = first;
    n.links = static_cast<int32_t>(links.size()) - first;
  }
  g.links = std::move(links);
  return cut;
}
}  // namespace ge::shooterbots::map_nav_parts
