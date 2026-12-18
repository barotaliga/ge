// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// Quake III Arena's bot map asked about places (q3_aas_sample.hpp): one walk of a line down the
// map's tree that both a body's line and the areas crossed ride on, the box walk that links
// entities, the face tests.
//
// ge:summary Quake III Arena's bot map asked: the line walk, a body's line, links, face tests
// ge:keywords q3 aas bot-map aas-trace trace-areas link-entity ground-face line-walk
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_aas_test.cpp
#include "shooters_edge/q3/server/q3_aas_sample.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace shooters_edge::server {

namespace {

// How far a body's line stops short of a plane it splits on, and of where it is refused.
constexpr float kSplitGap = 0.125f, kBackOff = 0.125f;
constexpr size_t kDepth = 127;

// A piece of the line still to be walked: from where to where, the plane it was cut on and the
// node it is under.
struct Piece {
  sh::Vec3f from, to;
  int32_t plane = 0, node = 1;
};

const Q3AasPlane& plane_of(const Q3Aas& aas, int32_t n) {
  static const Q3AasPlane none{};
  return n >= 0 && static_cast<size_t>(n) < aas.planes.size() ? aas.planes[static_cast<size_t>(n)]
                                                              : none;
}

// Walks `from`..`to` down the tree, the pieces nearest `from` first, and hands every piece that
// ends in a leaf (an area, or solid) to `leaf`, which returns true to stop. A body's walk keeps
// pieces off the splitting planes; the areas' walk cuts exactly. False when the walk ran too deep.
template <class Leaf>
bool walk(const Q3Aas& aas, sh::Vec3f from, sh::Vec3f to, bool body, Leaf&& leaf) {
  std::array<Piece, kDepth> stack;
  size_t depth = 0;
  stack[depth++] = Piece{from, to, 0, 1};
  while (depth > 0) {
    Piece p = stack[--depth];
    if (p.node <= 0) {
      if (leaf(p)) return true;
      continue;
    }
    if (static_cast<size_t>(p.node) >= aas.nodes.size()) return false;
    const Q3AasNode& node = aas.nodes[static_cast<size_t>(p.node)];
    const Q3AasPlane& cut = plane_of(aas, node.plane);
    float near_side = sh::dot(p.from, cut.normal) - cut.dist;
    const float far_side = sh::dot(p.to, cut.normal) - cut.dist;
    const bool ahead = body ? near_side >= 0 && far_side >= 0 : near_side > 0 && far_side > 0;
    const bool behind = body ? near_side < 0 && far_side < 0 : near_side <= 0 && far_side <= 0;
    if (ahead || behind) {
      p.node = node.child[ahead ? 0 : 1];
      if (depth + 1 >= kDepth) return false;
      stack[depth++] = p;
      continue;
    }
    float t;
    if (body) {
      if (near_side == far_side) near_side -= 0.001f;
      const float gap = near_side < 0 ? kSplitGap : -kSplitGap;
      t = (near_side + gap) / (near_side - far_side);
      t = t < 0 ? 0.001f : t > 1 ? 0.999f : t;
    } else {
      t = near_side / (near_side - far_side);
      t = std::clamp(t, 0.0f, 1.0f);
    }
    const sh::Vec3f mid{p.from.x + (p.to.x - p.from.x) * t, p.from.y + (p.to.y - p.from.y) * t,
                        p.from.z + (p.to.z - p.from.z) * t};
    const int near_child = near_side < 0 ? 1 : 0;
    if (depth + 2 >= kDepth) return false;
    stack[depth++] = Piece{mid, p.to, node.plane, node.child[1 - near_child]};
    stack[depth++] = Piece{p.from, mid, p.plane, node.child[near_child]};
  }
  return true;
}

const Q3AasAreaSettings* settings_of(const Q3Aas& aas, int32_t area) {
  return area > 0 && static_cast<size_t>(area) < aas.settings.size()
             ? &aas.settings[static_cast<size_t>(area)]
             : nullptr;
}

// Which sides of `plane` the box is on: 1 in front, 2 behind, 3 both.
int box_sides(sh::Vec3f mins, sh::Vec3f maxs, const Q3AasPlane& plane) {
  sh::Vec3f lead, tail;
  for (int i = 0; i < 3; ++i) {
    const bool down = plane.normal[i] < 0;
    lead[i] = down ? mins[i] : maxs[i];
    tail[i] = down ? maxs[i] : mins[i];
  }
  int sides = 0;
  if (sh::dot(plane.normal, lead) - plane.dist >= 0) sides |= 1;
  if (sh::dot(plane.normal, tail) - plane.dist < 0) sides |= 2;
  return sides;
}

// The areas the box touches, in the order the original's link lists hold them (last found
// first), each once.
std::vector<int32_t> touched(const Q3Aas& aas, sh::Vec3f mins, sh::Vec3f maxs) {
  std::vector<int32_t> found;
  std::array<int32_t, kDepth + 1> stack;
  size_t depth = 0;
  stack[depth++] = 1;
  while (depth > 0) {
    const int32_t at = stack[--depth];
    if (at < 0) {
      if (std::find(found.begin(), found.end(), -at) == found.end()) found.push_back(-at);
      continue;
    }
    if (at == 0 || static_cast<size_t>(at) >= aas.nodes.size()) continue;
    const Q3AasNode& node = aas.nodes[static_cast<size_t>(at)];
    const int sides = box_sides(mins, maxs, plane_of(aas, node.plane));
    if ((sides & 1) && depth < kDepth) stack[depth++] = node.child[0];
    if ((sides & 2) && depth < kDepth) stack[depth++] = node.child[1];
  }
  std::reverse(found.begin(), found.end());
  return found;
}

}  // namespace

void q3_aas_presence_box(int32_t presence, sh::Vec3f& mins, sh::Vec3f& maxs) {
  mins = {-15, -15, -24};
  maxs = {15, 15, presence == kQ3AasPresenceStand ? 32.0f : 8.0f};
}

void q3_aas_presence_box(const Q3Aas& aas, int32_t presence, sh::Vec3f& mins, sh::Vec3f& maxs) {
  for (const Q3AasBox& b : aas.boxes) {
    if (b.presence != presence) continue;
    mins = b.mins;
    maxs = b.maxs;
    if (presence == kQ3AasPresenceCrouch) maxs.z += 4;
    return;
  }
  q3_aas_presence_box(presence, mins, maxs);
}

void q3_aas_unlink(Q3AasLinks& links, int32_t entity) {
  if (entity < 0 || static_cast<size_t>(entity) >= links.of_entity.size()) return;
  for (const int32_t area : links.of_entity[static_cast<size_t>(entity)]) {
    auto& here = links.in_area[static_cast<size_t>(area)];
    here.erase(std::remove(here.begin(), here.end(), entity), here.end());
  }
  links.of_entity[static_cast<size_t>(entity)].clear();
}

void q3_aas_link(const Q3Aas& aas, Q3AasLinks& links, int32_t entity, sh::Vec3f mins,
                 sh::Vec3f maxs) {
  if (entity < 0) return;
  if (links.in_area.size() < aas.areas.size()) links.in_area.resize(aas.areas.size());
  if (links.of_entity.size() <= static_cast<size_t>(entity))
    links.of_entity.resize(static_cast<size_t>(entity) + 1);
  q3_aas_unlink(links, entity);
  std::vector<int32_t> areas = touched(aas, mins, maxs);
  for (const int32_t area : areas) {
    if (static_cast<size_t>(area) < links.in_area.size())
      links.in_area[static_cast<size_t>(area)].push_back(entity);
  }
  links.of_entity[static_cast<size_t>(entity)] = std::move(areas);
}

void q3_aas_link_body(const Q3Aas& aas, Q3AasLinks& links, int32_t entity, sh::Vec3f mins,
                      sh::Vec3f maxs, int32_t presence) {
  sh::Vec3f lo, hi;
  q3_aas_presence_box(aas, presence, lo, hi);
  q3_aas_link(aas, links, entity, mins - hi, maxs - lo);
}

std::vector<int32_t> q3_aas_box_areas(const Q3Aas& aas, sh::Vec3f mins, sh::Vec3f maxs,
                                      size_t most) {
  std::vector<int32_t> areas = touched(aas, mins, maxs);
  if (areas.size() > most) areas.resize(most);
  return areas;
}

Q3AasHit q3_aas_trace(const Q3Aas& aas, sh::Vec3f from, sh::Vec3f to, int32_t presence,
                      const Q3AasLinks* links, int32_t pass) {
  Q3AasHit hit;
  hit.fraction = 0;  // a walk that runs too deep answers an empty stop at the start
  bool stopped = false;
  // The body cannot go on into this piece's leaf: stop it at the piece's start.
  auto refuse = [&](const Piece& p, int32_t area) {
    sh::Vec3f dir{};
    sh::Vec3f end = p.from;
    if (p.from == from) {
      hit.start_solid = true;
      hit.fraction = 0;
    } else {
      hit.start_solid = false;
      dir = to - from;
      const float gone = sh::length(p.from - from);
      hit.fraction = gone / sh::normalize(dir);
      end = sh::mad(end, -kBackOff, dir);
    }
    hit.end = end;
    hit.entity = 0;
    hit.area = area;
    hit.plane = p.plane;
    if (sh::dot(dir, plane_of(aas, hit.plane).normal) > 0) hit.plane ^= 1;
    stopped = true;
  };
  // An entity linked into `area` across the piece: the nearest one that stops the body.
  auto blocked = [&](const Piece& p, int32_t area) {
    if (!links || !links->clip || pass < 0) return false;
    if (static_cast<size_t>(area) >= links->in_area.size()) return false;
    sh::Vec3f mins, maxs;
    q3_aas_presence_box(aas, presence, mins, maxs);
    Q3AasEntityHit best;
    bool any = false;
    const auto& here = links->in_area[static_cast<size_t>(area)];
    for (auto e = here.rbegin(); e != here.rend(); ++e) {
      if (*e == pass) continue;
      Q3AasEntityHit h;
      if (!links->clip(links->world, *e, p.from, mins, maxs, p.to, h)) continue;
      if (h.fraction < best.fraction) {
        best = h;
        any = true;
      }
    }
    if (!any) return false;
    hit.start_solid = best.start_solid;
    hit.entity = best.entity;
    hit.end = best.end;
    hit.area = 0;
    hit.plane = 0;
    if (!hit.start_solid) hit.fraction = sh::length(hit.end - from) / sh::length(to - from);
    stopped = true;
    return true;
  };
  const bool whole = walk(aas, from, to, true, [&](const Piece& p) {
    if (p.node == 0) {
      refuse(p, 0);
      return true;
    }
    const int32_t area = -p.node;
    const Q3AasAreaSettings* s = settings_of(aas, area);
    if (!s || !(s->presence & presence)) {
      refuse(p, area);
      return true;
    }
    if (blocked(p, area)) return true;
    hit.last_area = area;
    return false;
  });
  if (!whole && !stopped) return Q3AasHit{false, 0, {}, 0, 0, 0, 0};
  if (!stopped) {
    hit.start_solid = false;
    hit.fraction = 1;
    hit.end = to;
    hit.entity = hit.area = hit.plane = 0;
  }
  return hit;
}

std::vector<Q3AasCrossing> q3_aas_trace_areas(const Q3Aas& aas, sh::Vec3f from, sh::Vec3f to,
                                              size_t most) {
  std::vector<Q3AasCrossing> out;
  if (most == 0) return out;
  walk(aas, from, to, false, [&](const Piece& p) {
    if (p.node == 0) return false;
    out.push_back({-p.node, p.from});
    return out.size() >= most;
  });
  return out;
}

bool q3_aas_inside_face(const Q3Aas& aas, const Q3AasFace& face, sh::Vec3f normal, sh::Vec3f point,
                        float slack) {
  for (int32_t i = 0; i < face.edge_count; ++i) {
    const size_t slot = static_cast<size_t>(face.first_edge) + static_cast<size_t>(i);
    if (slot >= aas.edge_index.size()) return false;
    const int32_t e = aas.edge_index[slot];
    const size_t edge = static_cast<size_t>(std::abs(e));
    if (edge >= aas.edges.size()) return false;
    const int32_t* v = aas.edges[edge].v;
    const sh::Vec3f a = aas.corners[static_cast<size_t>(v[e < 0 ? 1 : 0])];
    const sh::Vec3f b = aas.corners[static_cast<size_t>(v[e < 0 ? 0 : 1])];
    // The plane through the edge and the normal: the point must be on its inner side.
    const sh::Vec3f inward = sh::cross(b - a, normal);
    if (sh::dot(point - a, inward) < -slack) return false;
  }
  return true;
}

int32_t q3_aas_ground_face(const Q3Aas& aas, int32_t area, sh::Vec3f point) {
  if (area <= 0 || static_cast<size_t>(area) >= aas.areas.size()) return -1;
  const Q3AasArea& a = aas.areas[static_cast<size_t>(area)];
  for (int32_t i = 0; i < a.face_count; ++i) {
    const int32_t f =
        std::abs(aas.face_index[static_cast<size_t>(a.first_face) + static_cast<size_t>(i)]);
    const Q3AasFace& face = aas.faces[static_cast<size_t>(f)];
    if (!(face.flags & kQ3AasFaceGround)) continue;
    const float up = plane_of(aas, face.plane).normal.z < 0 ? -1.0f : 1.0f;
    if (q3_aas_inside_face(aas, face, {0, 0, up}, point, 0.01f)) return f;
  }
  return -1;
}

int32_t q3_aas_hit_face(const Q3Aas& aas, const Q3AasHit& hit) {
  if (hit.start_solid) return -1;
  if (hit.last_area < 0 || static_cast<size_t>(hit.last_area) >= aas.areas.size()) return -1;
  const Q3AasArea& a = aas.areas[static_cast<size_t>(hit.last_area)];
  for (int32_t i = 0; i < a.face_count; ++i) {
    const int32_t f =
        std::abs(aas.face_index[static_cast<size_t>(a.first_face) + static_cast<size_t>(i)]);
    const Q3AasFace& face = aas.faces[static_cast<size_t>(f)];
    // Only a face on the plane the line stopped on (either facing) can hold its end.
    if ((face.plane | 1) != (hit.plane | 1)) continue;
    if (q3_aas_inside_face(aas, face, plane_of(aas, face.plane).normal, hit.end, 0.01f)) return f;
  }
  return -1;
}

int32_t q3_aas_presence_at(const Q3Aas& aas, sh::Vec3f point) {
  const Q3AasAreaSettings* s = settings_of(aas, q3_aas_area_at(aas, point));
  return s ? s->presence : kQ3AasPresenceNone;
}

int32_t q3_aas_way_area_index(const Q3Aas& aas, const sh::Vec3f* point) {
  auto areas_before = [&](int32_t cluster) {
    int32_t n = 0;
    for (int32_t c = 0; c < cluster && static_cast<size_t>(c) < aas.clusters.size(); ++c)
      n += aas.clusters[static_cast<size_t>(c)].way_area_count;
    return n;
  };
  if (!point) return areas_before(static_cast<int32_t>(aas.clusters.size()));
  const Q3AasAreaSettings* s = settings_of(aas, q3_aas_area_at(aas, *point));
  if (!s || s->way_count == 0) return 0;
  int32_t cluster = s->cluster, at = s->cluster_area;
  if (cluster < 0) {
    // A portal counts in its front cluster.
    const Q3AasPortal& portal = aas.portals[static_cast<size_t>(-cluster)];
    cluster = portal.front;
    at = portal.cluster_area[0];
  }
  return areas_before(cluster) + at;
}

}  // namespace shooters_edge::server
