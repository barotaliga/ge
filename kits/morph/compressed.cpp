// The compressed vertex model read and written (compressed.hpp).
//
// ge:summary The compressed vertex model's reader, fixture writer, direction table and tag turn
// ge:keywords mdc idpc compressed-frame base-frame normal-table tag_axes
// ge:skill morph
// ge:test tests/morph_compressed_test.cpp
#include "morph/compressed.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/libm/libm.hpp"
#include "core/num.hpp"
#include "morph/read_cursor.hpp"

namespace ge::morph {

namespace {

using namespace read_detail;

constexpr double kPi = 3.14159265358979323846;
constexpr float kTagAngle = 360.0f / 32700.0f;  // a tag's angle word, degrees
constexpr int kVersion = 2;

const std::array<std::array<float, 3>, 256>& normal_table() {
  static const std::array<std::array<float, 3>, 256> table = [] {
    std::array<std::array<float, 3>, 256> t{};
    // Rings by their steps from the equator: 0, then below (+1 .. +7), then above (-1 .. -7).
    constexpr int kRings[15] = {0, 1, 2, 3, 4, 5, 6, 7, -1, -2, -3, -4, -5, -6, -7};
    size_t at = 0;
    for (const int k : kRings) {
      const double from_up = (90.0 + 11.25 * k) * kPi / 180.0;
      const int points = 32 - 4 * (k < 0 ? -k : k);
      for (int j = 0; j < points; ++j) {
        const double about = 2.0 * kPi * j / points;
        const double s = core::libm::sin(from_up);
        t[at++] = {float(s * core::libm::cos(about)), float(s * core::libm::sin(about)),
                   float(core::libm::cos(from_up))};
      }
    }
    return t;
  }();
  return table;
}

// The table's direction nearest `n`.
int nearest_normal(const float n[3]) {
  int best = 0;
  float best_dot = -2;
  for (int i = 0; i < 256; ++i) {
    const auto& d = normal_table()[size_t(i)];
    const float dot = d[0] * n[0] + d[1] * n[1] + d[2] * n[2];
    if (dot > best_dot) {
      best_dot = dot;
      best = i;
    }
  }
  return best;
}

}  // namespace

std::array<float, 3> compressed_normal(int index) { return normal_table()[size_t(index & 255)]; }

std::array<std::array<float, 3>, 3> tag_axes(float pitch, float yaw, float roll) {
  // Each unit axis is rolled about x, pitched about y (a positive pitch tips x down) and turned
  // about z by the yaw, in that order.
  struct Turn {
    float s, c;
  };
  const auto turn_of = [](float deg) {
    const double rad = double(deg) * kPi / 180.0;
    return Turn{float(core::libm::sin(rad)), float(core::libm::cos(rad))};
  };
  const Turn r = turn_of(roll), p = turn_of(pitch), y = turn_of(yaw);
  std::array<std::array<float, 3>, 3> out{};
  for (size_t i = 0; i < 3; ++i) {
    std::array<float, 3> v{};
    v[i] = 1;
    v = {v[0], r.c * v[1] - r.s * v[2], r.s * v[1] + r.c * v[2]};
    v = {p.c * v[0] + p.s * v[2], v[1], p.c * v[2] - p.s * v[0]};
    out[i] = {y.c * v[0] - y.s * v[1], y.s * v[0] + y.c * v[1], v[2]};
  }
  return out;
}

bool read_model_compressed(std::span<const uint8_t> bytes, const std::string& where, Model* out,
                           std::string* error) {
  Cursor c(bytes, where, error);
  if (!magic(c, "IDPC", kVersion)) return false;
  (void)c.bytes(64, "the model's name");
  (void)c.i32("the flags");
  const int frames =
      c.count("the frame count", 1, int(std::min<size_t>(bytes.size() / 56, kMaxCount)));
  const int tags = c.count("the tag count", 0, kMaxTags3);
  const int surfaces = c.count("the surface count", tags > 0 ? 0 : 1, 256);
  (void)c.i32("the skin count");
  const int32_t at_frames = c.i32("the frames' offset");
  const int32_t at_tag_names = c.i32("the tag names' offset");
  const int32_t at_tags = c.i32("the tags' offset");
  const int32_t at_surfaces = c.i32("the surfaces' offset");
  if (!c.ok()) return false;
  Model m;
  m.frames.resize(size_t(frames));
  c.seek(at_frames, "the frames");
  for (int f = 0; f < frames && c.ok(); f++) {
    Frame& fr = m.frames[size_t(f)];
    for (float& v : fr.min) v = c.f32("a frame's bounds");
    for (float& v : fr.max) v = c.f32("a frame's bounds");
    for (float& v : fr.middle) v = c.f32("a frame's middle");
    fr.radius = c.f32("a frame's radius");
    const uint8_t* name = c.bytes(16, "a frame's name");
    if (name != nullptr) fr.name = name_of(name, 16);
    fr.group = f;
  }
  if (tags > 0) c.seek(at_tag_names, "the tag names");
  for (int t = 0; t < tags && c.ok(); t++) {
    const uint8_t* name = c.bytes(64, "a tag's name");
    if (name != nullptr) m.tag_names.push_back(name_of(name, 64));
  }
  if (tags > 0) c.seek(at_tags, "the tags");
  for (int f = 0; f < frames && tags > 0 && c.ok(); f++) {
    Frame& fr = m.frames[size_t(f)];
    fr.tags.resize(size_t(tags));
    for (int t = 0; t < tags && c.ok(); t++) {
      TagPose& pose = fr.tags[size_t(t)];
      for (float& v : pose.origin) v = float(c.i16("a tag's place")) / 64.0f;
      float angle[3];
      for (float& v : angle) v = float(c.i16("a tag's angle")) * kTagAngle;
      pose.axis = tag_axes(angle[0], angle[1], angle[2]);
    }
  }
  int64_t at = at_surfaces;
  for (int s = 0; s < surfaces && c.ok(); s++) {
    c.seek(at, "a surface");
    (void)c.i32("a surface's kind");
    Surface part;
    const uint8_t* called = c.bytes(64, "a surface's name");
    if (called != nullptr) part.name = surface_name(called);
    (void)c.i32("a surface's flags");
    const int packed = c.count("a surface's compressed frame count", 0, frames);
    const int bases = c.count("a surface's base frame count", 1, frames);
    const int shaders = c.count("a surface's shader count", 0, 256);
    const int verts = c.count("a surface's vertex count", 1, kMaxCount);
    const int tris = c.count("a surface's triangle count", 1, kMaxCount);
    const int32_t at_tris = c.i32("a surface's triangles' offset");
    const int32_t at_shaders = c.i32("a surface's shaders' offset");
    const int32_t at_st = c.i32("a surface's texture coordinates' offset");
    const int32_t at_base = c.i32("a surface's base positions' offset");
    const int32_t at_packed = c.i32("a surface's compressed positions' offset");
    const int32_t at_base_of = c.i32("a surface's base frame table's offset");
    const int32_t at_packed_of = c.i32("a surface's compressed frame table's offset");
    const int32_t size = c.count("a surface's size", 1, int(bytes.size()));
    if (!c.ok()) break;
    const auto first = uint32_t(m.source_vertex.size());
    part.first_vertex = first;
    part.vertex_count = uint32_t(verts);
    part.first_index = uint32_t(m.indices.size());
    part.index_count = uint32_t(tris) * 3;
    if (shaders > 0) c.seek(at + at_shaders, "a surface's shaders");
    for (int k = 0; k < shaders && c.ok(); k++) {
      const uint8_t* p = c.bytes(68, "a shader");
      if (p != nullptr) part.materials.push_back(name_of(p, 64));
    }
    if (s == 0 && !part.materials.empty()) m.skin_paths.push_back(part.materials.front());
    c.seek(at + at_tris, "a surface's triangles");
    for (int t = 0; t < tris && c.ok(); t++) {
      int v[3];
      for (int& i : v) i = c.i32("a triangle's vertex");
      for (int k = 0; k < 3 && c.ok(); k++) {
        if (v[k] < 0 || v[k] >= verts)
          c.refuse("triangle " + std::to_string(t) + " names vertex " + std::to_string(v[k]) +
                   " of " + std::to_string(verts));
      }
      m.indices.push_back(first + uint32_t(v[0]));
      m.indices.push_back(first + uint32_t(v[2]));
      m.indices.push_back(first + uint32_t(v[1]));
    }
    c.seek(at + at_st, "a surface's texture coordinates");
    for (int v = 0; v < verts && c.ok(); v++) {
      m.st.push_back(c.f32("a texture coordinate"));
      m.st.push_back(c.f32("a texture coordinate"));
      m.source_vertex.push_back(int(first) + v);
    }
    // Each frame's base and compressed frame, checked against the surface's counts.
    std::vector<int> base_of(static_cast<size_t>(frames)), packed_of(static_cast<size_t>(frames));
    c.seek(at + at_base_of, "a surface's base frame table");
    for (int f = 0; f < frames && c.ok(); f++) {
      base_of[size_t(f)] = c.i16("a frame's base frame");
      if (c.ok() && (base_of[size_t(f)] < 0 || base_of[size_t(f)] >= bases))
        c.refuse("frame " + std::to_string(f) + " names base frame " +
                 std::to_string(base_of[size_t(f)]) + " of " + std::to_string(bases));
    }
    c.seek(at + at_packed_of, "a surface's compressed frame table");
    for (int f = 0; f < frames && c.ok(); f++) {
      const int k = c.i16("a frame's compressed frame");
      packed_of[size_t(f)] = packed > 0 ? k : -1;
      if (c.ok() && packed > 0 && (k < -1 || k >= packed))
        c.refuse("frame " + std::to_string(f) + " names compressed frame " + std::to_string(k) +
                 " of " + std::to_string(packed));
    }
    // The base frames' positions and normals, then every frame built on its base.
    std::vector<float> base_xyz(size_t(bases) * size_t(verts) * 3);
    std::vector<uint16_t> base_normal(size_t(bases) * size_t(verts));
    c.seek(at + at_base, "a surface's base positions");
    for (size_t i = 0; i < base_normal.size() && c.ok(); i++) {
      for (int k = 0; k < 3; k++) base_xyz[i * 3 + size_t(k)] = float(c.i16("a position")) / 64.0f;
      base_normal[i] = uint16_t(c.i16("a packed normal"));
    }
    const int64_t packed_bytes = int64_t(packed) * verts * 4;
    if (packed > 0 && c.seek(at + at_packed, "a surface's compressed positions"))
      c.need(size_t(packed_bytes), "a surface's compressed positions");
    if (!c.ok()) break;
    const uint8_t* words = bytes.data() + at + at_packed;
    for (int f = 0; f < frames; f++) {
      Frame& fr = m.frames[size_t(f)];
      const size_t b = size_t(base_of[size_t(f)]) * size_t(verts);
      const int k = packed_of[size_t(f)];
      for (size_t v = 0; v < size_t(verts); v++) {
        const float* p = &base_xyz[(b + v) * 3];
        if (k < 0) {
          fr.positions.insert(fr.positions.end(), p, p + 3);
          fr.packed_normals.push_back(base_normal[b + v]);
          continue;
        }
        const uint8_t* w = words + (size_t(k) * size_t(verts) + v) * 4;
        for (int a = 0; a < 3; a++)
          fr.positions.push_back(p[a] + float(int(w[a]) - kCompressedZero) * kCompressedStep);
        const std::array<float, 3> n = compressed_normal(w[3]);
        fr.packed_normals.push_back(pack_normal(n.data()));
      }
    }
    m.surfaces.push_back(std::move(part));
    at += size;
  }
  if (!c.ok()) return false;
  m.skin_width = 256;
  m.skin_height = 256;
  *out = std::move(m);
  return true;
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
int round_int(double v) { return static_cast<int>(core::num::round(v)); }
double degrees(double y, double x) { return core::libm::atan2(y, x) * 180.0 / kPi; }

// A surface's frames split into bases and compressed frames: frame 0 a base, each later one
// compressed from the last base when every offset fits in a byte.
struct Split {
  std::vector<int> base_of, packed_of, bases;  // `bases`: the frames kept whole
  std::vector<uint32_t> words;                 // a compressed frame's vertices in turn
};

Split split_frames(const Model& m, const Surface& p) {
  Split s;
  const auto at64 = [](float v) { return float(round_int(double(v) * 64)) / 64.0f; };
  for (size_t f = 0; f < m.frames.size(); f++) {
    const Frame& fr = m.frames[f];
    std::vector<uint32_t> words;
    bool fits = !s.bases.empty();
    if (fits) {
      const Frame& base = m.frames[size_t(s.bases.back())];
      for (uint32_t v = p.first_vertex; fits && v < p.first_vertex + p.vertex_count; v++) {
        uint32_t w = 0;
        for (size_t a = 0; a < 3; a++) {
          const size_t at = size_t{v} * 3 + a;
          const float d = fr.positions[at] - at64(base.positions[at]);
          const int q = round_int(double(d) / double(kCompressedStep)) + kCompressedZero;
          if (q < 0 || q > 255) fits = false;
          w |= uint32_t(std::clamp(q, 0, 255)) << (8 * a);
        }
        float n[3] = {0, 0, 1};
        if (v < fr.packed_normals.size()) unpack_normal(fr.packed_normals[v], n);
        w |= uint32_t(nearest_normal(n)) << 24;
        words.push_back(w);
      }
    }
    if (fits) {
      s.base_of.push_back(int(s.bases.size()) - 1);
      s.packed_of.push_back(int(s.words.size() / p.vertex_count));
      s.words.insert(s.words.end(), words.begin(), words.end());
    } else {
      s.bases.push_back(int(f));
      s.base_of.push_back(int(s.bases.size()) - 1);
      s.packed_of.push_back(-1);
    }
  }
  return s;
}

}  // namespace

std::vector<uint8_t> write_model_compressed(const Model& m) {
  const auto frames = int(m.frames.size());
  const auto tags = int(m.tag_names.size());
  std::vector<Surface> parts = m.surfaces;
  if (parts.empty() && m.vertex_count() > 0) {
    Surface whole;
    whole.name = "surface";
    whole.materials.push_back(m.skin_paths.empty() ? std::string() : m.skin_paths[0]);
    whole.vertex_count = m.vertex_count();
    whole.index_count = uint32_t(m.indices.size());
    parts.push_back(std::move(whole));
  }
  std::vector<Split> splits;
  splits.reserve(parts.size());
  for (const Surface& p : parts) splits.push_back(split_frames(m, p));
  constexpr int kHead = 112, kFrame = 56, kTagName = 64, kTag = 12, kSurf = 124, kMaterial = 68;
  const auto size_of = [&](const Surface& p, const Split& s) {
    return kSurf + int(p.materials.size()) * kMaterial + int(p.index_count) * 4 +
           int(p.vertex_count) * 8 + int(s.bases.size()) * int(p.vertex_count) * 8 +
           int(s.words.size()) * 4 + frames * 4;
  };
  const int names_at = kHead + frames * kFrame, tags_at = names_at + tags * kTagName;
  const int parts_at = tags_at + frames * tags * kTag;
  int end = parts_at;
  for (size_t i = 0; i < parts.size(); i++) end += size_of(parts[i], splits[i]);
  std::vector<uint8_t> b;
  b.insert(b.end(), {'I', 'D', 'P', 'C'});
  puti(b, kVersion);
  put_name(b, "fixture.md3", 64);
  puti(b, 0);
  puti(b, frames);
  puti(b, tags);
  puti(b, int(parts.size()));
  puti(b, 0);
  puti(b, kHead);
  puti(b, names_at);
  puti(b, tags_at);
  puti(b, parts_at);
  puti(b, end);
  for (const Frame& f : m.frames) {
    for (const float v : f.min) putf(b, v);
    for (const float v : f.max) putf(b, v);
    for (const float v : f.middle) putf(b, v);
    putf(b, f.radius);
    put_name(b, f.name, 16);
  }
  for (const std::string& name : m.tag_names) put_name(b, name, kTagName);
  for (const Frame& f : m.frames) {
    for (int t = 0; t < tags; t++) {
      const TagPose pose = size_t(t) < f.tags.size() ? f.tags[size_t(t)] : TagPose{};
      for (const float v : pose.origin) put16(b, round_int(double(v) * 64));
      const auto& fw = pose.axis[0];
      const auto& left = pose.axis[1];
      const auto& up = pose.axis[2];
      const double yaw = degrees(fw[1], fw[0]);
      const double pitch =
          degrees(-fw[2], std::sqrt(double(fw[0]) * fw[0] + double(fw[1]) * fw[1]));
      const double roll = degrees(left[2], up[2]);
      for (const double a : {pitch, yaw, roll}) put16(b, round_int(a / double(kTagAngle)));
    }
  }
  for (size_t i = 0; i < parts.size(); i++) {
    const Surface& p = parts[i];
    const Split& s = splits[i];
    const int verts = int(p.vertex_count), tris = int(p.index_count / 3);
    const int materials_at = kSurf, tris_at = materials_at + int(p.materials.size()) * kMaterial;
    const int st_at = tris_at + tris * 12, base_at = st_at + verts * 8;
    const int packed_at = base_at + int(s.bases.size()) * verts * 8;
    const int base_of_at = packed_at + int(s.words.size()) * 4;
    const int packed_of_at = base_of_at + frames * 2;
    puti(b, 7);
    put_name(b, p.name, 64);
    puti(b, 0);
    puti(b, int(s.words.size()) / std::max(verts, 1));
    puti(b, int(s.bases.size()));
    puti(b, int(p.materials.size()));
    puti(b, verts);
    puti(b, tris);
    puti(b, tris_at);
    puti(b, materials_at);
    puti(b, st_at);
    puti(b, base_at);
    puti(b, packed_at);
    puti(b, base_of_at);
    puti(b, packed_of_at);
    puti(b, size_of(p, s));
    for (const std::string& name : p.materials) {
      put_name(b, name, 64);
      puti(b, 0);
    }
    for (uint32_t k = p.first_index; k + 2 < p.first_index + p.index_count; k += 3) {
      puti(b, int(m.indices[k] - p.first_vertex));
      puti(b, int(m.indices[k + 2] - p.first_vertex));
      puti(b, int(m.indices[k + 1] - p.first_vertex));
    }
    for (uint32_t v = p.first_vertex; v < p.first_vertex + p.vertex_count; v++) {
      putf(b, m.st[size_t(v) * 2]);
      putf(b, m.st[size_t(v) * 2 + 1]);
    }
    for (const int f : s.bases) {
      const Frame& fr = m.frames[size_t(f)];
      for (uint32_t v = p.first_vertex; v < p.first_vertex + p.vertex_count; v++) {
        for (size_t a = 0; a < 3; a++)
          put16(b, round_int(double(fr.positions[size_t{v} * 3 + a]) * 64));
        put16(b, v < fr.packed_normals.size() ? int(fr.packed_normals[v]) : 0);
      }
    }
    for (const uint32_t w : s.words) put32(b, w);
    for (const int k : s.base_of) put16(b, k);
    for (const int k : s.packed_of) put16(b, k);
  }
  return b;
}

}  // namespace ge::morph
