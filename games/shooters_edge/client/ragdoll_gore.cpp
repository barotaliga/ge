// Bodies torn from their own models (r_gore): the cut, the pieces made limp bodies, the cap model
// and its frames (ragdoll_gore.hpp).
//
// ge:summary r_gore: a limp body torn into limp pieces, their skins and caps, the cap model
// ge:keywords r_gore gore tear_ragdoll gore_cap_model write_caps pieces caps flesh bone
// ge:skill shooter morph
// ge:test tests/shooters_edge_ragdolls_test.cpp
#include "shooters_edge/client/ragdoll_gore.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "core/math.hpp"
#include "ragdoll/head.hpp"
#include "ragdoll/skin.hpp"
#include "shooters_edge/app/corpse_burst.hpp"
#include "shooters_edge/app/gore_cut.hpp"

namespace shooters_edge::client {

namespace {

namespace rg = ge::ragdoll;
namespace gr = ge::render;
namespace fx = shooters_edge::effects;
using Vec3 = ge::core::Vec3;

Vec3 sub(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 add(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 mul(const Vec3& a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 cross(const Vec3& a, const Vec3& b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
double length(const Vec3& a) { return ge::core::hypot(ge::core::hypot(a.x, a.y), a.z); }

// The cap model's layers down its skin, and each corner's layer in a unit's five triangles (rim 0,
// flesh 1, bone 2, marrow 3), in app/gore_cut.cpp's order for one cap edge.
constexpr float kLayerV[4] = {0.12f, 0.42f, 0.72f, 0.92f};
constexpr uint8_t kUnitLayers[15] = {0, 0, 1, 0, 1, 1, 1, 1, 2, 1, 2, 2, 2, 2, 3};
constexpr uint32_t kCapSkinW = 32, kCapSkinH = 16;

double hash01(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7FEB352Du;
  x ^= x >> 15;
  x *= 0x846CA68Bu;
  x ^= x >> 16;
  return double(x) / 4294967296.0;
}

// The colour of the cap's skin at row `y` (sRGB): skin's edge and fat, muscle, bone, marrow.
void cap_texel(uint32_t x, uint32_t y, uint8_t out[4]) {
  const double n = hash01(x * 131u + y * 977u + 7u);
  double c[3];
  if (y == 0) {
    c[0] = 140, c[1] = 62, c[2] = 52;  // the skin's cut edge
  } else if (y < 4) {
    c[0] = 220, c[1] = 185, c[2] = 118;  // fat
  } else if (y < 10) {
    const double streak = hash01(x * 37u + 11u);  // muscle runs in fibres
    c[0] = 118 + 40 * streak, c[1] = 18 + 12 * streak, c[2] = 16 + 8 * streak;
  } else if (y < 13) {
    c[0] = 222, c[1] = 212, c[2] = 186;  // bone
  } else {
    c[0] = 92, c[1] = 14, c[2] = 12;  // marrow
  }
  for (int k = 0; k < 3; ++k) out[k] = uint8_t(std::clamp(c[k] * (0.85 + 0.3 * n), 0.0, 255.0));
  out[3] = 255;
}

// The bone of `bones` whose length passes nearest `p`.
int nearest_bone(const rg::Body& body, const std::array<bool, rg::kMaxBones>& bones,
                 const Vec3& p) {
  int best = -1;
  double best_d = 1e300;
  for (int k = 0; k < body.bones; ++k) {
    if (!bones[size_t(k)]) continue;
    const Vec3& a = body.at[body.bone[size_t(k)].a];
    const Vec3& b = body.at[body.bone[size_t(k)].b];
    const Vec3 ab = sub(b, a);
    const double l2 = dot(ab, ab);
    const double s = l2 > 0 ? std::clamp(dot(sub(p, a), ab) / l2, 0.0, 1.0) : 0.0;
    const double d = length(sub(p, add(a, mul(ab, s))));
    if (d < best_d) best_d = d, best = k;
  }
  return best < 0 ? 0 : best;
}

// `p` held by bone `k` alone, where it is now.
rg::Bound rigid(const rg::Body& body, int k, const Vec3& p) {
  const rg::BoneFrame f = rg::bone_frame(body, k);
  const Vec3 d = sub(p, f.origin);
  rg::Bound out;
  out.count = 1;
  out.bone[0] = uint8_t(k);
  out.weight[0] = 1;
  out.local[0] = {dot(d, f.axis), dot(d, f.front), dot(d, f.side)};
  return out;
}

// The bones of `b` that `bones` marks as a body of their own: their points, the links, folds,
// twists and ties among them, each as it lies. `bone_at` is where each bone of `b` went. The rest
// of `b` is left behind: kept in the piece it would be swept and solved at every step, seen by
// nobody, and its weight and its way would drag on the piece as if they still hung together.
rg::Body part_of(const rg::Body& b, const std::array<bool, rg::kMaxBones>& bones,
                 std::array<uint8_t, rg::kMaxBones>& bone_at) {
  rg::Body out;
  out.s = b.s;
  out.height = b.height;
  out.t_s = b.t_s;
  std::array<int32_t, rg::kMaxPoints> point_at{};
  point_at.fill(-1);
  for (int32_t k = 0; k < b.bones; ++k) {
    if (!bones[size_t(k)]) continue;
    const rg::BonePoints& bp = b.bone[size_t(k)];
    point_at[bp.a] = point_at[bp.b] = point_at[bp.front] = point_at[bp.side] = 0;
    for (int j = 0; j < bp.probes; ++j) point_at[bp.probe[size_t(j)]] = 0;
  }
  for (int32_t i = 0; i < b.points; ++i) {
    if (point_at[size_t(i)] < 0) continue;
    const auto from = size_t(i), to = size_t(out.points);
    point_at[from] = out.points++;
    out.at[to] = b.at[from];
    out.last[to] = b.last[from];
    out.inv_mass[to] = b.inv_mass[from];
    out.radius[to] = b.radius[from];
    out.touch_at[to] = b.touch_at[from];
    out.touch_n[to] = b.touch_n[from];
  }
  const auto in = [&](uint8_t i) { return point_at[i] >= 0; };
  const auto at = [&](uint8_t i) { return uint8_t(point_at[i]); };
  for (int32_t k = 0; k < b.bones; ++k) {
    if (!bones[size_t(k)]) continue;
    const auto from = size_t(k), to = size_t(out.bones);
    bone_at[from] = uint8_t(out.bones++);
    rg::BonePoints bp = b.bone[from];
    bp.a = at(bp.a), bp.b = at(bp.b), bp.front = at(bp.front), bp.side = at(bp.side);
    for (int j = 0; j < bp.probes; ++j) bp.probe[size_t(j)] = at(bp.probe[size_t(j)]);
    out.bone[to] = bp;
    out.shape[to] = b.shape[from];
    out.turn[to] = b.turn[from];
    out.capsule[to] = b.capsule[from];
  }
  for (int32_t l = 0; l < b.links; ++l) {
    rg::Link link = b.link[size_t(l)];
    if (!in(link.a) || !in(link.b)) continue;
    link.a = at(link.a), link.b = at(link.b);
    out.link[size_t(out.links++)] = link;
  }
  for (int32_t k = 0; k < b.folds; ++k) {
    rg::Fold f = b.fold[size_t(k)];
    bool all = true;
    for (uint8_t* i : {&f.root, &f.joint, &f.far, &f.front, &f.child_front, &f.child_side}) {
      all = all && in(*i);
      if (all) *i = at(*i);
    }
    if (all) out.fold[size_t(out.folds++)] = f;
  }
  for (int32_t k = 0; k < b.twists; ++k) {
    rg::Twist w = b.twist[size_t(k)];
    if (!bones[w.parent] || !bones[w.child]) continue;
    w.parent = bone_at[w.parent], w.child = bone_at[w.child];
    out.twist[size_t(out.twists++)] = w;
  }
  for (int32_t k = 0; k < b.ties; ++k) {
    rg::TieLink tie = b.tie[size_t(k)];
    if (!bones[tie.bone_a] || !bones[tie.bone_b]) continue;
    tie.bone_a = bone_at[tie.bone_a], tie.bone_b = bone_at[tie.bone_b];
    out.tie[size_t(out.ties++)] = tie;
  }
  return out;
}

// Piece `p` of `cut` made a limp body from `b`: its own bones alone, its skin bound to them, its
// caps.
Ragdoll make_piece(const Ragdoll& b, const fx::GoreCut& cut, int p, double t) {
  Ragdoll q = b;
  const fx::GorePiece& piece = cut.piece[size_t(p)];
  std::array<bool, rg::kMaxBones> bones{};
  bool any = false;
  for (int k = 0; k < b.body.bones && size_t(k) < cut.bone_piece.size(); ++k)
    if (cut.bone_piece[size_t(k)] == p) bones[size_t(k)] = any = true;
  if (!any) {  // a sliver with no bone of its own rides the bone nearest it
    Vec3 mid{0, 0, 0};
    int n = 0;
    for (size_t v = 0; v < piece.role.size(); ++v)
      if (piece.role[v] == fx::GoreRole::own) mid = add(mid, piece.at[v]), ++n;
    std::array<bool, rg::kMaxBones> all{};
    all.fill(true);
    bones[size_t(nearest_bone(b.body, all, mul(mid, 1.0 / std::max(n, 1))))] = true;
  }
  // Its body: those bones alone.
  std::array<uint8_t, rg::kMaxBones> bone_at{};
  q.body = part_of(b.body, bones, bone_at);
  std::array<bool, rg::kMaxBones> all_of_it{};
  all_of_it.fill(true);
  q.ground_s = q.rest_s = 0;
  // Its skin: its own vertices by their own bones' shares, the rest held where the cut put them.
  q.skin.verts.assign(piece.role.size(), rg::Bound{});
  for (size_t v = 0; v < piece.role.size(); ++v) {
    rg::Bound out;
    out.count = 0;
    if (piece.role[v] == fx::GoreRole::own && v < b.skin.verts.size()) {
      const rg::Bound& was = b.skin.verts[v];
      double sum = 0;
      for (int k = 0; k < was.count; ++k)
        if (bones[was.bone[k]]) {
          out.bone[out.count] = bone_at[was.bone[k]];
          out.weight[out.count] = was.weight[k];
          out.local[out.count] = was.local[k];
          out.normal[out.count] = was.normal[k];
          sum += was.weight[k];
          ++out.count;
        }
      for (int k = 0; k < out.count; ++k) out.weight[k] /= sum;
    }
    q.skin.verts[v] =
        out.count > 0 ? out
                      : rigid(q.body, nearest_bone(q.body, all_of_it, piece.at[v]), piece.at[v]);
  }
  q.cap_bound.clear();
  for (const fx::GoreCapVert& c : piece.cap) {
    const rg::Bound& near = q.skin.verts[std::min<size_t>(c.near, q.skin.verts.size() - 1)];
    q.cap_bound.push_back(rigid(q.body, near.bone[0], c.at));
  }
  q.cap_tris.assign(piece.cap_tris.begin(),
                    piece.cap_tris.begin() +
                        std::ptrdiff_t(std::min<size_t>(piece.cap_tris.size(), kGoreCapVerts)));
  q.gore = true;
  q.torn_from = b.gore ? b.torn_from : b.entity;
  if (b.shape != nullptr) {
    const int32_t head = b.gore ? b.head : rg::head_bone(*b.shape, b.body, {0, 1, 0});
    q.head = head >= 0 && bones[size_t(head)] ? bone_at[size_t(head)] : -1;
  }
  q.burst = true;  // its entity, if it keeps one, draws it no more: the gore pass does
  q.torn_t = t;
  q.written = 0;
  q.cap_slot = ~0u;
  return q;
}

// The push a torn-off piece takes at `at` from `hit`, by the damage `damage` that burst the body.
Vec3 piece_push(const LimpBlow& hit, double damage, const Vec3& at) {
  const double speed = fx::burst_speed(damage) * kGorePushShare;
  Vec3 way{hit.dir[0], hit.dir[1], hit.dir[2]};
  if (hit.blast) {
    way = sub(at, Vec3{hit.at[0], hit.at[1], hit.at[2]});
    way.y += 0.35 * length(way);
  }
  const double l = length(way);
  return l > 1e-9 ? mul(way, speed / l) : Vec3{0, speed, 0};
}

}  // namespace

gr::MorphModel gore_cap_model() {
  gr::MorphModel m;
  m.uv.resize(size_t(kGoreCapVerts) * 2);
  m.indices.resize(kGoreCapVerts);
  for (uint32_t v = 0; v < kGoreCapVerts; ++v) {
    const uint32_t unit = v / 15, k = v % 15;
    m.uv[size_t(v) * 2] = float(std::fmod(unit * 0.137 + (k % 3) * 0.11, 1.0));
    m.uv[size_t(v) * 2 + 1] = kLayerV[kUnitLayers[k]];
    m.indices[v] = v;
  }
  const std::vector<float> zero(size_t(kGoreCapVerts) * 3, 0.0f);
  std::vector<float> up(size_t(kGoreCapVerts) * 3, 0.0f);
  for (uint32_t v = 0; v < kGoreCapVerts; ++v) up[size_t(v) * 3 + 1] = 1;
  m.positions.assign(size_t(kGoreCapSlots) * 2, zero);
  m.normals.assign(size_t(kGoreCapSlots) * 2, up);
  m.skin.width = kCapSkinW;
  m.skin.height = kCapSkinH;
  m.skin.rgba.resize(size_t(kCapSkinW) * kCapSkinH * 4);
  for (uint32_t y = 0; y < kCapSkinH; ++y)
    for (uint32_t x = 0; x < kCapSkinW; ++x)
      cap_texel(x, y, &m.skin.rgba[(size_t(y) * kCapSkinW + x) * 4]);
  return m;
}

namespace {

// The body `r.bodies[i]`, its skin's triangles `tris`, torn by `hit`: with `frames` its pieces
// drawn in its model's spare frames (as many as are free) and capped in the cap model; without,
// drawn by the game from their points (`gore_points`).
bool tear_body(Ragdolls& r, size_t i, std::span<const uint32_t> tris, bool frames,
               const LimpBlow& hit, double damage, double t) {
  if (i >= r.bodies.size()) return false;
  const Ragdoll& b = r.bodies[i];
  if (b.shape == nullptr || b.gore || b.skin.verts.empty() || tris.empty()) return false;
  const rg::Shape& shape = *b.shape;
  std::vector<Vec3> verts(b.skin.verts.size());
  rg::pose_skin(b.body, b.skin, verts, {});
  std::vector<Vec3> joints(size_t(shape.joints));
  for (int j = 0; j < shape.joints && j < b.body.points; ++j)
    joints[size_t(j)] = b.body.at[size_t(j)];
  const fx::GoreBody body{&shape, joints};
  const fx::GoreMesh mesh{verts, tris, b.skin.verts};
  const Vec3 at{hit.at[0], hit.at[1], hit.at[2]};
  fx::GoreCuts cuts;
  std::vector<uint8_t> torn;
  if (hit.beam) {
    fx::slice_plane(body, at, Vec3{hit.dir[0], hit.dir[1], hit.dir[2]}, cuts);
  } else if (hit.blast) {
    // As many bones as the blast's damage tears, the nearest its heart first, within its reach.
    const double reach = 0.4 + 0.004 * damage;
    const int most = 1 + int(damage / 60);
    std::vector<std::pair<double, int>> near;
    near.reserve(size_t(shape.bones));
    for (int k = 0; k < shape.bones; ++k)
      near.emplace_back(length(sub(joints[shape.bone[size_t(k)].a], at)), k);
    std::sort(near.begin(), near.end());
    for (const auto& [d, k] : near)
      if ((torn.empty() || d <= reach) && int(torn.size()) < most) torn.push_back(uint8_t(k));
  } else {
    torn.push_back(uint8_t(fx::tear_bone(body, at)));
  }
  cuts.torn = torn;
  // No more pieces than the model has spare frames left for (piece 0 keeps the body's own).
  if (frames) {
    const uint32_t taken = r.used.contains(b.model) ? r.used.at(b.model) : 0u;
    cuts.most = 1;
    for (uint32_t s = 0; s < kRagdollBodies; ++s)
      if ((taken & (1u << s)) == 0) ++cuts.most;
  }
  fx::GoreCut cut;
  fx::gore_cut(body, mesh, cuts, r.seed++, cut);
  if (cut.pieces < 2) return false;
  std::vector<uint32_t> slots;
  if (frames) {
    const uint32_t used = r.used[b.model];
    for (uint32_t s = 0; s < kRagdollBodies && int(slots.size()) < cut.pieces - 1; ++s)
      if ((used & (1u << s)) == 0) slots.push_back(s);
    if (int(slots.size()) < cut.pieces - 1) return false;  // no spare frames: it bursts as before
  }

  std::vector<Ragdoll> pieces;
  pieces.reserve(size_t(cut.pieces));
  for (int p = 0; p < cut.pieces; ++p) {
    pieces.push_back(make_piece(b, cut, p, t));
    pieces.back().piece = ++r.pieces;
  }
  for (int p = 0; p < cut.pieces; ++p) {
    Ragdoll& q = pieces[size_t(p)];
    // Drawn by the game from its points whatever the entity does: no entity's (a figure's numbers
    // start at 0).
    if (!frames) q.entity = -1;
    for (uint32_t s = 0; frames && s < kGoreCapSlots; ++s)
      if ((r.caps_used & (1u << s)) == 0) {
        q.cap_slot = s;
        r.caps_used |= 1u << s;
        break;
      }
    if (p == 0) continue;
    if (frames) {
      q.slot = slots[size_t(p - 1)];
      r.used[b.model] |= 1u << q.slot;
      q.entity = 0;
    }
    q.left_t = -1;
    // Torn off: pushed away by the blow at its middle.
    Vec3 mid{0, 0, 0};
    for (int32_t k = 0; k < q.body.points; ++k) mid = add(mid, q.body.at[size_t(k)]);
    mid = mul(mid, 1.0 / std::max<int32_t>(q.body.points, 1));
    rg::strike(q.body, mid, piece_push(hit, damage, mid));
  }
  r.bodies[i] = std::move(pieces[0]);
  for (int p = 1; p < cut.pieces; ++p) r.bodies.push_back(std::move(pieces[size_t(p)]));
  return true;
}

}  // namespace

bool tear_ragdoll(Ragdolls& r, size_t i, const LimpBlow& hit, double damage, double t) {
  if (i >= r.bodies.size() || r.bodies[i].mesh == nullptr) return false;
  if (r.bodies[i].skin.verts.size() != r.bodies[i].mesh->vertex_count()) return false;
  return tear_body(r, i, r.bodies[i].mesh->indices, true, hit, damage, t);
}

bool tear_points(Ragdolls& r, size_t i, std::span<const uint32_t> tris, const LimpBlow& hit,
                 double damage, double t) {
  if (i >= r.bodies.size() || r.bodies[i].mesh != nullptr) return false;
  return tear_body(r, i, tris, false, hit, damage, t);
}

uint8_t gore_cap_layer(size_t corner) { return kUnitLayers[corner % 15]; }

void gore_points(const Ragdoll& b, std::span<const uint32_t> tris, std::vector<Vec3>& verts,
                 std::vector<Vec3>& normals, std::vector<Vec3>& caps) {
  verts.resize(b.skin.verts.size());
  rg::pose_skin(b.body, b.skin, verts, {});
  ragdoll_normals(verts, tris, b.normal_sign, normals);
  thread_local rg::Skin skin;
  thread_local std::vector<Vec3> at;
  skin.verts.assign(b.cap_bound.begin(), b.cap_bound.end());
  at.resize(skin.verts.size());
  rg::pose_skin(b.body, skin, at, {});
  caps.clear();
  const Vec3 none = at.empty() ? Vec3{0, 0, 0} : at[0];
  for (const uint32_t v : b.cap_tris) caps.push_back(v < at.size() ? at[v] : none);
}

void write_caps(ge::gpu::Device* device, const gr::Morph* morph, Ragdolls& r, const Ragdoll& b,
                uint32_t flip) {
  if (b.cap_slot == ~0u || r.cap_mesh == nullptr) return;
  const size_t frame = size_t(b.cap_slot) * 2 + flip;
  if (frame >= r.cap_mesh->positions.size()) return;
  thread_local rg::Skin skin;
  thread_local std::vector<Vec3> at;
  thread_local std::vector<uint32_t> packed;
  skin.verts.assign(b.cap_bound.begin(), b.cap_bound.end());
  at.resize(skin.verts.size());
  rg::pose_skin(b.body, skin, at, {});
  packed.resize(size_t(kGoreCapVerts) * 4);
  std::vector<float>& cpu = r.cap_mesh->positions[frame];
  cpu.resize(size_t(kGoreCapVerts) * 3);
  const Vec3 place{b.place[0], b.place[1], b.place[2]};
  for (uint32_t f = 0; f < kGoreCapVerts / 3; ++f) {
    Vec3 c[3] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}};
    Vec3 n{0, 1, 0};
    if (size_t(f) * 3 + 2 < b.cap_tris.size()) {
      for (int k = 0; k < 3; ++k) {
        const uint32_t v = b.cap_tris[size_t(f) * 3 + size_t(k)];
        c[k] = sub(v < at.size() ? at[v] : place, place);
      }
      n = cross(sub(c[1], c[0]), sub(c[2], c[0]));
      const double l = length(n);
      n = l > 1e-12 ? mul(n, b.normal_sign / l) : Vec3{0, 1, 0};
    }
    for (int k = 0; k < 3; ++k) {
      const size_t v = size_t(f) * 3 + size_t(k);
      const float p[3] = {float(c[k].x), float(c[k].y), float(c[k].z)};
      const float nr[3] = {float(n.x), float(n.y), float(n.z)};
      gr::pack_morph_vertex(p, nr, &packed[v * 4]);
      for (int a = 0; a < 3; ++a) cpu[v * 3 + size_t(a)] = p[a];
    }
  }
  if (device != nullptr && morph != nullptr && morph->vertices)
    device->queue.WriteBuffer(morph->vertices, (r.cap_base + frame * kGoreCapVerts) * 16,
                              packed.data(), size_t(kGoreCapVerts) * 16);
}

bool piece_box(const Ragdoll& b, FigureBox& out) {
  constexpr int kPieceEntity = -3000000;  // no entity's number, a piece each under it
  thread_local std::vector<float> points;
  points.clear();
  for (int32_t k = 0; k < b.body.points; ++k) {
    const Vec3& p = b.body.at[size_t(k)];
    points.insert(points.end(), {float(p.x), float(p.y), float(p.z)});
  }
  out.entity = kPieceEntity - int(b.piece % 1000000);
  return measure_figure(points, out);
}

void gore_figures(const Ragdolls& r, bool (*near)(const void* ctx, const double at[3]),
                  const void* ctx, std::vector<FigureBox>& out) {
  for (const Ragdoll& b : r.bodies) {
    if (!b.gore || b.piece == 0 || b.body.points <= 0) continue;
    const double first[3] = {b.body.at[0].x, b.body.at[0].y, b.body.at[0].z};
    if (!near(ctx, first)) continue;
    FigureBox box;
    if (piece_box(b, box)) out.push_back(box);
  }
}

}  // namespace shooters_edge::client
