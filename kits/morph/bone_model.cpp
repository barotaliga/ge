// The skeletal model read, written and posed (bone_model.hpp).
//
// ge:summary The skeletal model's reader, fixture writer, pose, tags and collapse map
// ge:keywords mds mdsw bones pose_bones pose_surface bone_tag collapse-map torso-turn
// ge:skill morph
// ge:test tests/morph_bone_model_test.cpp
#include "morph/bone_model.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/libm/libm.hpp"
#include "core/num.hpp"
#include "morph/compressed.hpp"
#include "morph/read_cursor.hpp"

namespace ge::morph {

namespace {

using namespace read_detail;
using Vec = std::array<float, 3>;

constexpr int kVersion = 4;
constexpr float kAngle = 360.0f / 65536.0f;  // an angle word, degrees
constexpr int kMaxBones = 1024;
constexpr int kMaxWeights = 64;  // a vertex's weights
constexpr int kHead = 120, kFrame = 52, kBoneFrame = 12, kBone = 80, kTag = 72, kSurf = 176;
constexpr double kPi = 3.14159265358979323846;

float sine(float deg) { return float(core::libm::sin(double(deg) * kPi / 180.0)); }
float cosine(float deg) { return float(core::libm::cos(double(deg) * kPi / 180.0)); }

// Into -180 .. 180.
float wrapped(float d) {
  while (d > 180) d -= 360;
  while (d < -180) d += 360;
  return d;
}

Vec unit(Vec v) {
  const float squares = v[0] * v[0] + v[1] * v[1] + v[2] * v[2];
  const auto length = float(std::sqrt(double(squares)));
  if (length == 0) return v;
  const float shrink = 1 / length;
  for (float& x : v) x *= shrink;
  return v;
}

Vec toward(const std::array<float, 2>& a) {
  const float cp = cosine(a[0]);
  return {cp * cosine(a[1]), cp * sine(a[1]), -sine(a[0])};
}

const BoneModel::BoneFrame& frame_bone(const BoneModel& m, int frame, size_t bone) {
  const int last = int(m.frames.size()) - 1;
  return m.frames[size_t(std::clamp(frame, 0, last))].bones[bone];
}

// A pair's angles for one bone, blended the short way.
std::array<float, 3> pair_angles(const BoneModel& m, const FramePair& p, size_t bone) {
  const auto& from = frame_bone(m, p.from, bone);
  const auto& to = frame_bone(m, p.to, bone);
  const float back = p.from == p.to ? 1.0f : 1.0f - p.part;
  std::array<float, 3> out{};
  for (size_t k = 0; k < 3; k++)
    out[k] = to.angles[k] - back * wrapped(to.angles[k] - from.angles[k]);
  return out;
}

Vec pair_toward(const BoneModel& m, const FramePair& p, size_t bone) {
  const Vec a = toward(frame_bone(m, p.from, bone).toward);
  const Vec b = toward(frame_bone(m, p.to, bone).toward);
  const float part = p.from == p.to ? 0.0f : p.part;
  Vec v{};
  for (size_t k = 0; k < 3; k++) v[k] = a[k] + part * (b[k] - a[k]);
  return unit(v);
}

}  // namespace

bool read_bone_model(std::span<const uint8_t> bytes, const std::string& where, BoneModel* out,
                     std::string* error) {
  Cursor c(bytes, where, error);
  if (!magic(c, "MDSW", kVersion)) return false;
  (void)c.bytes(64, "the model's name");
  BoneModel m;
  m.detail_scale = c.f32("the detail scale");
  m.detail_bias = c.f32("the detail bias");
  const int frames =
      c.count("the frame count", 1, int(std::min<size_t>(bytes.size() / kFrame, kMaxCount)));
  const int bones = c.count("the bone count", 1, kMaxBones);
  const int32_t at_frames = c.i32("the frames' offset");
  const int32_t at_bones = c.i32("the bones' offset");
  m.torso_parent = c.count("the torso parent bone", 0, std::max(bones - 1, 0));
  const int surfaces = c.count("the surface count", 0, 256);
  const int32_t at_surfaces = c.i32("the surfaces' offset");
  const int tags = c.count("the tag count", 0, kMaxBones);
  const int32_t at_tags = c.i32("the tags' offset");
  (void)c.i32("the end's offset");
  if (!c.ok()) return false;
  c.seek(at_bones, "the bones");
  for (int b = 0; b < bones && c.ok(); b++) {
    BoneModel::Bone bone;
    const uint8_t* name = c.bytes(64, "a bone's name");
    if (name != nullptr) bone.name = name_of(name, 64);
    bone.parent = c.i32("a bone's parent");
    bone.torso_weight = c.f32("a bone's torso weight");
    bone.distance = c.f32("a bone's distance");
    bone.tag_point = (c.i32("a bone's flags") & 1) != 0;
    if (c.ok() && (bone.parent < -1 || bone.parent >= b))
      c.refuse("bone " + std::to_string(b) + " names parent " + std::to_string(bone.parent) +
               " (a parent comes before its child)");
    m.bones.push_back(std::move(bone));
  }
  c.seek(at_frames, "the frames");
  if (c.ok()) c.need(size_t(frames) * size_t(kFrame + bones * kBoneFrame), "the frames");
  m.frames.resize(c.ok() ? size_t(frames) : 0);
  for (BoneModel::Frame& f : m.frames) {
    for (float& v : f.min) v = c.f32("a frame's bounds");
    for (float& v : f.max) v = c.f32("a frame's bounds");
    for (float& v : f.middle) v = c.f32("a frame's middle");
    f.radius = c.f32("a frame's radius");
    for (float& v : f.root) v = c.f32("a frame's root");
    f.bones.resize(size_t(bones));
    for (BoneModel::BoneFrame& b : f.bones) {
      for (float& v : b.angles) v = float(c.i16("a bone's angle")) * kAngle;
      (void)c.i16("a bone's spare angle");
      for (float& v : b.toward) v = float(c.i16("a bone's direction")) * kAngle;
    }
  }
  if (tags > 0) c.seek(at_tags, "the tags");
  for (int t = 0; t < tags && c.ok(); t++) {
    BoneModel::Tag tag;
    const uint8_t* name = c.bytes(64, "a tag's name");
    if (name != nullptr) tag.name = name_of(name, 64);
    (void)c.f32("a tag's torso weight");
    tag.bone = c.i32("a tag's bone");
    if (c.ok() && (tag.bone < 0 || tag.bone >= bones))
      c.refuse("tag " + std::to_string(t) + " names bone " + std::to_string(tag.bone) + " of " +
               std::to_string(bones));
    m.tags.push_back(std::move(tag));
  }
  int64_t at = at_surfaces;
  for (int s = 0; s < surfaces && c.ok(); s++) {
    c.seek(at, "a surface");
    BoneModel::Surface part;
    (void)c.i32("a surface's kind");
    const uint8_t* name = c.bytes(64, "a surface's name");
    if (name != nullptr) part.name = name_of(name, 64);
    const uint8_t* material = c.bytes(64, "a surface's material");
    if (material != nullptr) part.material = name_of(material, 64);
    (void)c.i32("a surface's material index");
    part.fewest_vertices = c.i32("a surface's fewest vertices");
    (void)c.i32("a surface's offset back to the header");
    const int verts = c.count("a surface's vertex count", 1, kMaxCount);
    const int32_t at_verts = c.i32("a surface's vertices' offset");
    const int tris = c.count("a surface's triangle count", 1, kMaxCount);
    const int32_t at_tris = c.i32("a surface's triangles' offset");
    const int32_t at_collapse = c.i32("a surface's collapse map's offset");
    const int refs = c.count("a surface's bone reference count", 0, bones);
    const int32_t at_refs = c.i32("a surface's bone references' offset");
    const int32_t size = c.count("a surface's size", 1, int(bytes.size()));
    if (!c.ok()) break;
    // The vertices, each its weights after it.
    c.seek(at + at_verts, "a surface's vertices");
    for (int v = 0; v < verts && c.ok(); v++) {
      BoneModel::Vertex vx;
      for (float& x : vx.normal) x = c.f32("a vertex's normal");
      for (float& x : vx.st) x = c.f32("a vertex's texture coordinate");
      const int weights = c.count("a vertex's weight count", 1, kMaxWeights);
      (void)c.i32("a vertex's fixed parent");
      (void)c.f32("a vertex's fixed distance");
      vx.first_weight = uint32_t(part.weights.size());
      vx.weight_count = uint32_t(weights);
      for (int w = 0; w < weights && c.ok(); w++) {
        BoneModel::Weight wt;
        wt.bone = c.i32("a weight's bone");
        wt.weight = c.f32("a weight");
        for (float& x : wt.offset) x = c.f32("a weight's offset");
        if (c.ok() && (wt.bone < 0 || wt.bone >= bones))
          c.refuse("vertex " + std::to_string(v) + " hangs on bone " + std::to_string(wt.bone) +
                   " of " + std::to_string(bones));
        part.weights.push_back(wt);
      }
      part.vertices.push_back(vx);
    }
    c.seek(at + at_tris, "a surface's triangles");
    for (int t = 0; t < tris && c.ok(); t++) {
      int v[3];
      for (int& i : v) i = c.i32("a triangle's vertex");
      for (int k = 0; k < 3 && c.ok(); k++) {
        if (v[k] < 0 || v[k] >= verts)
          c.refuse("triangle " + std::to_string(t) + " names vertex " + std::to_string(v[k]) +
                   " of " + std::to_string(verts));
      }
      // Clockwise seen from outside in the file, as the third family's.
      part.indices.insert(part.indices.end(), {uint32_t(v[0]), uint32_t(v[2]), uint32_t(v[1])});
    }
    c.seek(at + at_collapse, "a surface's collapse map");
    for (int v = 0; v < verts && c.ok(); v++) {
      const int into = c.i32("a collapse entry");
      if (c.ok() && (into < 0 || (v > 0 && into >= v)))
        c.refuse("vertex " + std::to_string(v) + " collapses into vertex " + std::to_string(into) +
                 " (it must be an earlier one)");
      part.collapse.push_back(into);
    }
    if (refs > 0) c.seek(at + at_refs, "a surface's bone references");
    for (int r = 0; r < refs && c.ok(); r++) {
      const int bone = c.i32("a bone reference");
      if (c.ok() && (bone < 0 || bone >= bones))
        c.refuse("a bone reference names bone " + std::to_string(bone) + " of " +
                 std::to_string(bones));
      part.bone_refs.push_back(bone);
    }
    m.surfaces.push_back(std::move(part));
    at += size;
  }
  if (!c.ok()) return false;
  *out = std::move(m);
  return true;
}

void pose_bones(const BoneModel& m, const BonePose& pose, PosedBones* out) {
  const size_t n = m.bones.size();
  out->place.assign(n, Vec{});
  out->axes.assign(n, Axes3{});
  out->turn.assign(n, Axes3{});
  std::vector<Axes3> rows(n);
  for (size_t b = 0; b < n; b++) {
    const BoneModel::Bone& bone = m.bones[b];
    const float w = bone.torso_weight;
    std::array<float, 3> angle{};
    Vec dir{};
    if (w <= 0) {
      angle = pair_angles(m, pose.legs, b);
      dir = pair_toward(m, pose.legs, b);
    } else if (w >= 1) {
      angle = pair_angles(m, pose.torso, b);
      dir = pair_toward(m, pose.torso, b);
    } else {
      const auto legs = pair_angles(m, pose.legs, b), torso = pair_angles(m, pose.torso, b);
      for (size_t k = 0; k < 3; k++) {
        float d = torso[k] - legs[k];
        if (std::fabs(d) > 180) d = wrapped(d);
        angle[k] = legs[k] + w * d;
      }
      const Vec a = pair_toward(m, pose.legs, b), t = pair_toward(m, pose.torso, b);
      for (size_t k = 0; k < 3; k++) dir[k] = a[k] + w * (t[k] - a[k]);
      dir = unit(dir);
    }
    rows[b] = tag_axes(angle[0], angle[1], angle[2]);
    if (bone.parent < 0) {
      const FramePair& p = pose.legs;
      const int last = int(m.frames.size()) - 1;
      const Vec& from = m.frames[size_t(std::clamp(p.from, 0, last))].root;
      const Vec& to = m.frames[size_t(std::clamp(p.to, 0, last))].root;
      const float part = p.from == p.to ? 0.0f : p.part;
      for (size_t k = 0; k < 3; k++) out->place[b][k] = from[k] + part * (to[k] - from[k]);
    } else {
      const Vec& up = out->place[size_t(bone.parent)];
      for (size_t k = 0; k < 3; k++) out->place[b][k] = up[k] + bone.distance * dir[k];
    }
  }
  // The torso's turn about the torso parent's place, as it stands before any turn.
  const Vec pivot = out->place[size_t(m.torso_parent)];
  const Axes3& t = pose.torso_axes;
  for (size_t b = 0; b < n; b++) {
    const float w = m.bones[b].torso_weight;
    // M as a matrix: w times the torso axes as columns, plus (1 - w) times one.
    Axes3 turn_m{};
    for (size_t i = 0; i < 3; i++) {
      for (size_t k = 0; k < 3; k++)
        turn_m[i][k] = w > 0 ? w * t[k][i] + (i == k ? 1 - w : 0.0f) : (i == k ? 1.0f : 0.0f);
    }
    const auto apply = [&turn_m](const Vec& x) {
      Vec y{};
      for (size_t i = 0; i < 3; i++)
        y[i] = turn_m[i][0] * x[0] + turn_m[i][1] * x[1] + turn_m[i][2] * x[2];
      return y;
    };
    if (w > 0) {
      Vec rel{};
      for (size_t k = 0; k < 3; k++) rel[k] = out->place[b][k] - pivot[k];
      const Vec moved = apply(rel);
      for (size_t k = 0; k < 3; k++) out->place[b][k] = moved[k] + pivot[k];
    }
    for (size_t a = 0; a < 3; a++) out->axes[b][a] = w > 0 ? apply(rows[b][a]) : rows[b][a];
    // A weight's point: M (R offset), R's rows the bone's own axes.
    for (size_t i = 0; i < 3; i++) {
      for (size_t j = 0; j < 3; j++) {
        out->turn[b][i][j] = turn_m[i][0] * rows[b][0][j] + turn_m[i][1] * rows[b][1][j] +
                             turn_m[i][2] * rows[b][2][j];
      }
    }
  }
}

void pose_surface(const BoneModel& m, const PosedBones& bones, size_t s, size_t keep,
                  std::vector<float>* positions, std::vector<float>* normals) {
  const BoneModel::Surface& part = m.surfaces[s];
  keep = std::min(keep, part.vertices.size());
  positions->assign(keep * 3, 0.0f);
  normals->assign(keep * 3, 0.0f);
  for (size_t v = 0; v < keep; v++) {
    const BoneModel::Vertex& vx = part.vertices[v];
    Vec sum{};
    for (uint32_t i = 0; i < vx.weight_count; i++) {
      const BoneModel::Weight& wt = part.weights[vx.first_weight + i];
      const Axes3& r = bones.turn[size_t(wt.bone)];
      const Vec& at = bones.place[size_t(wt.bone)];
      for (size_t k = 0; k < 3; k++) {
        const float point =
            r[k][0] * wt.offset[0] + r[k][1] * wt.offset[1] + r[k][2] * wt.offset[2] + at[k];
        sum[k] += wt.weight * point;
      }
    }
    const Axes3& first = bones.turn[size_t(part.weights[vx.first_weight].bone)];
    for (size_t k = 0; k < 3; k++) {
      (*positions)[v * 3 + k] = sum[k];
      (*normals)[v * 3 + k] =
          first[k][0] * vx.normal[0] + first[k][1] * vx.normal[1] + first[k][2] * vx.normal[2];
    }
  }
}

int bone_tag(const BoneModel& m, const PosedBones& bones, std::string_view name, int start,
             TagPose* out) {
  for (int t = std::max(start, 0); t < int(m.tags.size()); t++) {
    if (m.tags[size_t(t)].name != name) continue;
    const auto b = size_t(m.tags[size_t(t)].bone);
    out->origin = bones.place[b];
    out->axis = bones.axes[b];
    return t;
  }
  out->origin = {};
  out->axis = {};
  return -1;
}

float bone_detail(const BoneModel& m, float projected_radius, float lod_scale, float lod_bias,
                  bool low, bool dead) {
  float f = projected_radius == 0 ? 1.0f : projected_radius * lod_scale * m.detail_scale;
  if (low) f *= 0.5f;
  if (dead) f *= 0.8f;
  f -= 0.25f * lod_bias + m.detail_bias;
  return std::clamp(f, 0.0f, 1.0f);
}

size_t kept_vertices(const BoneModel::Surface& s, float detail, bool dead) {
  const size_t count = s.vertices.size();
  if (dead) detail = std::max(detail, 0.35f);
  auto n = size_t(std::max(0.0f, float(count) * detail));
  if (!dead) n = std::max(n, size_t(std::max(s.fewest_vertices, 0)));
  return std::min(n, count);
}

std::vector<uint32_t> collapsed_indices(const BoneModel::Surface& s, size_t keep) {
  const size_t count = s.vertices.size();
  if (keep >= count) return s.indices;
  std::vector<uint32_t> target(count);
  for (size_t v = 0; v < count; v++)
    target[v] = v < keep ? uint32_t(v) : target[size_t(s.collapse[v])];
  std::vector<uint32_t> out;
  for (size_t i = 0; i + 2 < s.indices.size(); i += 3) {
    const uint32_t a = target[s.indices[i]], b = target[s.indices[i + 1]],
                   c = target[s.indices[i + 2]];
    if (a == b || b == c || a == c) continue;
    out.insert(out.end(), {a, b, c});
  }
  return out;
}

namespace {

void put32(std::vector<uint8_t>& b, uint32_t v) {
  for (int i = 0; i < 4; i++) b.push_back(uint8_t(v >> (8 * i)));
}
void puti(std::vector<uint8_t>& b, int v) { put32(b, static_cast<uint32_t>(v)); }
void put16(std::vector<uint8_t>& b, int v) {
  b.push_back(uint8_t(v & 0xff));
  b.push_back(uint8_t((v >> 8) & 0xff));
}
void putf(std::vector<uint8_t>& b, float f) {
  uint32_t v;
  std::memcpy(&v, &f, 4);
  put32(b, v);
}
void put_name(std::vector<uint8_t>& b, const std::string& n, size_t size) {
  for (size_t i = 0; i < size; i++) b.push_back(i < n.size() ? uint8_t(n[i]) : 0);
}
int angle_word(float deg) { return int(core::num::round(double(deg) / double(kAngle))); }

}  // namespace

std::vector<uint8_t> write_bone_model(const BoneModel& m) {
  const int bones = int(m.bones.size()), frames = int(m.frames.size());
  const auto surface_size = [](const BoneModel::Surface& s) {
    return kSurf + int(s.vertices.size()) * 32 + int(s.weights.size()) * 20 +
           int(s.indices.size()) * 4 + int(s.vertices.size()) * 4 + int(s.bone_refs.size()) * 4;
  };
  const int bones_at = kHead + frames * (kFrame + bones * kBoneFrame);
  const int surfaces_at = bones_at + bones * kBone;
  int tags_at = surfaces_at;
  for (const auto& s : m.surfaces) tags_at += surface_size(s);
  const int end = tags_at + int(m.tags.size()) * kTag;
  std::vector<uint8_t> b;
  b.insert(b.end(), {'M', 'D', 'S', 'W'});
  puti(b, kVersion);
  put_name(b, "fixture.mds", 64);
  putf(b, m.detail_scale);
  putf(b, m.detail_bias);
  puti(b, frames);
  puti(b, bones);
  puti(b, kHead);
  puti(b, bones_at);
  puti(b, m.torso_parent);
  puti(b, int(m.surfaces.size()));
  puti(b, surfaces_at);
  puti(b, int(m.tags.size()));
  puti(b, tags_at);
  puti(b, end);
  for (const auto& f : m.frames) {
    for (const float v : f.min) putf(b, v);
    for (const float v : f.max) putf(b, v);
    for (const float v : f.middle) putf(b, v);
    putf(b, f.radius);
    for (const float v : f.root) putf(b, v);
    for (int k = 0; k < bones; k++) {
      const BoneModel::BoneFrame bf =
          size_t(k) < f.bones.size() ? f.bones[size_t(k)] : BoneModel::BoneFrame{};
      for (const float a : bf.angles) put16(b, angle_word(a));
      put16(b, 0);
      for (const float a : bf.toward) put16(b, angle_word(a));
    }
  }
  for (const auto& bone : m.bones) {
    put_name(b, bone.name, 64);
    puti(b, bone.parent);
    putf(b, bone.torso_weight);
    putf(b, bone.distance);
    puti(b, bone.tag_point ? 1 : 0);
  }
  int at = surfaces_at;
  for (const auto& s : m.surfaces) {
    const int verts_at = kSurf;
    int weights_bytes = int(s.vertices.size()) * 32 + int(s.weights.size()) * 20;
    const int tris_at = verts_at + weights_bytes, collapse_at = tris_at + int(s.indices.size()) * 4;
    const int refs_at = collapse_at + int(s.vertices.size()) * 4;
    puti(b, 8);
    put_name(b, s.name, 64);
    put_name(b, s.material, 64);
    puti(b, 0);
    puti(b, s.fewest_vertices);
    puti(b, -at);
    puti(b, int(s.vertices.size()));
    puti(b, verts_at);
    puti(b, int(s.indices.size() / 3));
    puti(b, tris_at);
    puti(b, collapse_at);
    puti(b, int(s.bone_refs.size()));
    puti(b, refs_at);
    puti(b, surface_size(s));
    for (const auto& v : s.vertices) {
      for (const float x : v.normal) putf(b, x);
      for (const float x : v.st) putf(b, x);
      puti(b, int(v.weight_count));
      puti(b, 0);
      putf(b, 0);
      for (uint32_t i = 0; i < v.weight_count; i++) {
        const auto& w = s.weights[v.first_weight + i];
        puti(b, w.bone);
        putf(b, w.weight);
        for (const float x : w.offset) putf(b, x);
      }
    }
    for (size_t i = 0; i + 2 < s.indices.size(); i += 3) {
      puti(b, int(s.indices[i]));
      puti(b, int(s.indices[i + 2]));
      puti(b, int(s.indices[i + 1]));
    }
    for (size_t v = 0; v < s.vertices.size(); v++)
      puti(b, v < s.collapse.size() ? s.collapse[v] : (v == 0 ? 0 : int(v) - 1));
    for (const int r : s.bone_refs) puti(b, r);
    at += surface_size(s);
  }
  for (const auto& t : m.tags) {
    put_name(b, t.name, 64);
    putf(b, m.bones[size_t(t.bone)].torso_weight);
    puti(b, t.bone);
  }
  return b;
}

}  // namespace ge::morph
