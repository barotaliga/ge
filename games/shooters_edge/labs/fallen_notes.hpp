// WHAT THE DEATH LABS SAY OF A FALLEN BODY (client/figures/fallen.hpp), whichever game's it is:
// read off the bodies after every frame drawn.
//
// - THE SKIN: the worst any edge of a whole body's mesh is stretched against the pose it fell in.
// - THE GROUND: how far its deepest vertex lies under the lowest ball of its flesh, which rests on
//   the ground.
// - LIFE: once down, a dead body only slows. The most its speed (what its parts do about its own
//   middle left in) went up between two frames with no blow, after its first landing; and when the
//   last of it lay still.
//
//   FallenNotes notes;
//   ... each frame: note_fallen(bodies, notes);
//   report_fallen(lab, "soldier.death", notes);
//
// ge:summary The death labs' numbers of a fallen body: skin stretch, sink, stirring, time to rest
// ge:keywords ragdoll fallen lab note_fallen report_fallen skin-stretch rest-time makeup_notes
// ge:skill labs shooter
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "lab/lab.hpp"
#include "shooters_edge/client/figures/fallen_shape.hpp"
#include "shooters_edge/client/world/world_models.hpp"

namespace shooters_edge::labs {

struct FallenNotes {
  uint32_t body = 0;  // the serial of the body followed: the first whole one seen
  double born = 0;
  std::vector<double> edges;  // its mesh's edges in the pose it fell in, m
  double stretch = 0, sunk = 0;
  double still_s = -1;  // from its fall until it lay still; -1: it never did
  double landed_s = -1, speed = 0, stirred = 0;
  int32_t bodies = 0, pieces = 0;  // the most lying at once, and the most pieces of them
};

inline double edge_length(const ge::core::Vec3& a, const ge::core::Vec3& b) {
  const double x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
  return std::sqrt(x * x + y * y + z * z);
}

inline void note_fallen(const client::FallenBodies& f, FallenNotes& n) {
  int32_t bodies = 0, pieces = 0;
  const client::Fallen* own = nullptr;
  for (const client::Fallen& b : f.bodies) {
    if (!b.used) continue;
    ++bodies;
    for (int32_t p = 0; p < b.corpse.parts; ++p) pieces += b.corpse.island[size_t(p)] == p ? 1 : 0;
    if (n.body == 0) n.body = b.serial, n.born = b.born_t;
    if (b.serial == n.body) own = &b;
  }
  n.bodies = std::max(n.bodies, bodies);
  n.pieces = std::max(n.pieces, pieces);
  if (own == nullptr) return;
  const client::Fallen& b = *own;
  const double age = f.t - n.born;
  for (const client::FallenEvent& e : f.events)
    if (e.body == b.serial && e.kind == ge::ragdoll::Event::landed && n.landed_s < 0)
      n.landed_s = age;
  const double speed = client::fallen_speed(b);
  if (n.landed_s >= 0 && age > n.landed_s && f.t - b.blows_t > 0.2)
    n.stirred = std::max(n.stirred, speed - n.speed);
  n.speed = speed;
  if (speed > 0) n.still_s = -1;
  if (speed <= 0 && n.still_s < 0) n.still_s = age;
  if (b.cut != 0) return;  // whole bodies only: a torn one's triangles are others

  client::FallenShape shape;
  client::FallenPose pose;
  client::cut_fallen(b, shape);
  client::carry_fallen(b, shape, pose);
  const std::vector<uint32_t>& tri = b.makeup->tris;
  const bool first = n.edges.empty();
  size_t k = 0;
  for (size_t i = 0; i + 2 < tri.size(); i += 3)
    for (size_t e = 0; e < 3; ++e, ++k) {
      const double now = edge_length(pose.at[tri[i + e]], pose.at[tri[i + (e + 1) % 3]]);
      if (first) n.edges.push_back(now);
      if (n.edges[k] > 0.01) n.stretch = std::max(n.stretch, now / n.edges[k]);
    }
  if (speed > 0) return;
  double low = 1e30, ball = 1e30;
  for (size_t v = 0; v < pose.normal.size(); ++v) low = std::min(low, pose.at[v].y);
  for (int32_t p = 0; p < b.corpse.parts; ++p) {
    const ge::ragdoll::FleshPart& at = b.corpse.part[size_t(p)];
    const ge::ragdoll::Solid& solid = b.corpse.body->part[size_t(p)];
    for (int32_t i = 0; i < solid.balls; ++i)
      ball = std::min(
          ball, at.at.p.y + ge::core::rotate(at.at.q, solid.ball[size_t(i)]).y - solid.ball_r);
  }
  n.sunk = std::max(0.0, ball - low);
}

// Every figure's bones, waited for, and what became of them, a line each.
inline std::vector<std::string> makeup_notes(const client::WorldModels& m) {
  std::vector<std::string> out;
  for (const client::ModelKind& k : m.kinds) {
    if (!k.makeup.valid()) continue;
    k.makeup.wait();
    const auto made = client::makeup_now(k.makeup);
    out.push_back("bones: " + k.path + ": " +
                  (made ? std::to_string(made->hide.skeleton.parts) + " parts" : "none"));
  }
  return out;
}

inline void report_fallen(ge::lab::Lab& lab, const std::string& id, const FallenNotes& n) {
  if (n.body == 0) return;
  const auto put = [&](const char* name, double v, const char* unit) {
    lab.metric(id + name, v, unit, ge::lab::Det::measured);
  };
  put(".bodies", n.bodies, "count");
  put(".body-pieces", n.pieces, "count");
  put(".still-after", n.still_s, "s");
  put(".stirred", n.stirred, "m/s");
  put(".skin-stretch", n.stretch, "x");
  put(".skin-under-flesh", n.sunk, "m");
}

}  // namespace shooters_edge::labs
