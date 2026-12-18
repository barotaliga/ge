// THE LIMP BODY'S SKIN, MEASURED (v_ragdoll): what the death labs read off the window's bodies.
// Each body's mesh as its skin is posed now against its model's first frame: the worst edge's
// length times its length there, and how many edges are past 1.5 times (torn-looking sheets);
// whether its bones are the model's own (ragdoll_rigs.hpp) or the table's generic shape; and for
// every model that falls, what its frames gave (its parts and bones, or why none).
//
// ge:summary Lab helper: a limp body's skin stretch and whether its bones came from its frames
// ge:keywords ragdoll skin-stretch limp-body derived-bones rig se-deaths se-q2-deaths
// ge:skill shooter labs
// ge:test tests/shooters_edge_ragdolls_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "lab/lab.hpp"
#include "ragdoll/shapes.hpp"
#include "ragdoll/skin.hpp"
#include "shooters_edge/client/world_models.hpp"

namespace shooters_edge::labs {

struct LimpSkin {
  double stretch = -1;  // the worst edge, times its first frame's length; -1: no body
  int past = 0;         // edges past 1.5 times
  int bones = 0;
  int derived = -1;  // 1: the model's own bones; 0: the table's shape
  // How far the skin's lowest point lies under the body's lowest ball (its bottom): the skin
  // poking through the floor it lies on, m.
  double sunk = 0;
};

// The last whole body of `r` measured (a torn or burst one is skipped).
inline LimpSkin limp_skin(const client::Ragdolls& r) {
  LimpSkin out;
  std::vector<ge::core::Vec3> at;
  for (const client::Ragdoll& b : r.bodies) {
    if (b.mesh == nullptr || b.burst || b.gore || b.mesh->positions.empty()) continue;
    const std::vector<float>& rest = b.mesh->positions[0];
    if (rest.size() != b.skin.verts.size() * 3) continue;
    at.resize(b.skin.verts.size());
    ge::ragdoll::pose_skin(b.body, b.skin, at, {});
    const std::vector<uint32_t>& tri = b.mesh->indices;
    double worst = 0;
    int past = 0;
    for (size_t i = 0; i + 2 < tri.size(); i += 3)
      for (size_t e = 0; e < 3; e++) {
        const uint32_t u = tri[i + e], v = tri[i + (e + 1) % 3];
        if (u > v) continue;  // a shared edge once
        const double rx = rest[u * 3] - rest[v * 3], ry = rest[u * 3 + 1] - rest[v * 3 + 1],
                     rz = rest[u * 3 + 2] - rest[v * 3 + 2];
        const double r0 = std::sqrt(rx * rx + ry * ry + rz * rz);
        if (r0 < 1e-4) continue;
        const double dx = at[u].x - at[v].x, dy = at[u].y - at[v].y, dz = at[u].z - at[v].z;
        const double k = std::sqrt(dx * dx + dy * dy + dz * dz) / r0;
        worst = std::max(worst, k);
        past += k > 1.5 ? 1 : 0;
      }
    double skin_low = 1e30, ball_low = 1e30;
    for (const ge::core::Vec3& p : at) skin_low = std::min(skin_low, p.y);
    for (int32_t i = 0; i < b.body.points; i++)
      ball_low = std::min(ball_low, b.body.at[size_t(i)].y - b.body.radius[size_t(i)]);
    out.sunk = std::max(0.0, ball_low - skin_low);
    out.stretch = worst;
    out.past = past;
    out.bones = b.body.bones;
    out.derived = b.shape == &ge::ragdoll::biped() || b.shape == &ge::ragdoll::quadruped() ? 0 : 1;
  }
  return out;
}

// What each model that falls got from its frames.
inline std::vector<std::string> rig_notes(const client::WorldModels& m) {
  std::vector<std::string> out;
  for (const client::ModelKind& k : m.kinds)
    if (const ge::ragdoll::Rig* rig = client::rig_now(k.rig); rig != nullptr)
      out.push_back(k.path + ": " +
                    (rig->derived ? std::to_string(rig->parts) + " parts, " +
                                        std::to_string(rig->shape.bones) + " bones"
                                  : std::string("not derived (") + rig->why + ")"));
  return out;
}

// Every rig the models' read started, waited for: the deaths a lab films fall on them.
inline void wait_for_rigs(const client::WorldModels& m) {
  for (const client::ModelKind& k : m.kinds)
    if (k.rig.valid()) k.rig.wait();
}

// The metrics `<id>.skin-stretch`, `.skin-edges-past-1.5`, `.bones`, `.skin-under-balls`,
// `.derived` (none with no
// body), and a note for each rig.
inline void report_limp(ge::lab::Lab& lab, const std::string& id, const LimpSkin& s,
                        const std::vector<std::string>& rigs) {
  if (s.stretch >= 0) {
    lab.metric(id + ".skin-stretch", s.stretch, "x", ge::lab::Det::measured);
    lab.metric(id + ".skin-edges-past-1.5", s.past, "count", ge::lab::Det::measured);
    lab.metric(id + ".bones", s.bones, "count", ge::lab::Det::measured);
    lab.metric(id + ".skin-under-balls", s.sunk, "m", ge::lab::Det::measured);
    lab.metric(id + ".derived", s.derived, "bool", ge::lab::Det::measured);
  }
  for (const std::string& r : rigs) lab.note("rig: " + r);
}

}  // namespace shooters_edge::labs
