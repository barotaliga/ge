// A model's head cut fine enough to bend, and the mouth's line cut open (face/face.hpp): edges are
// halved, all at once, until none near the face is longer than asked; then every edge over the
// mouth's line gets a corner on it, and the corners between the mouth's own are doubled, one for
// each lip.
//
// ge:summary make_face: a head's triangles halved until small, the mouth's line cut, the inside
// ge:keywords face make_face subdivide split-edge cut mouth teeth seam crack t-junction
// ge:skill movie
// ge:test tests/face_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>

#include "core/math.hpp"
#include "face/face_space.hpp"

namespace ge::face {

namespace {

// The finer model while it is made.
struct Work {
  const Skin& skin;
  Face& face;
  std::map<std::pair<uint32_t, uint32_t>, uint32_t> halves;  // an edge's new corner

  uint32_t add(const Landing& at, const Vec3& p, float u, float v) {
    Patch& r = face.rest;
    r.at.push_back(at);
    r.uv.push_back(u), r.uv.push_back(v);
    for (const double x : {p.x, p.y, p.z}) face.place.push_back(static_cast<float>(x));
    return static_cast<uint32_t>(r.at.size() - 1);
  }
  // The corner `k` of the way from a to b, both of one of the model's triangles.
  uint32_t between(uint32_t a, uint32_t b, double k, const uint32_t of[3]) {
    const auto [it, fresh] = halves.try_emplace(std::minmax(a, b), 0);
    if (!fresh) return it->second;
    const Patch& r = face.rest;
    const auto share_of = [&](uint32_t corner, uint32_t vertex) {
      const Landing& l = r.at[corner];
      float s = 0;
      for (int i = 0; i < 3; i++)
        if (l.of[i] == vertex) s += l.share[i];
      return s;
    };
    const auto f = static_cast<float>(k);
    Landing at;
    for (int i = 0; i < 3; i++) {
      at.of[i] = of[i];
      at.share[i] = share_of(a, of[i]) * (1 - f) + share_of(b, of[i]) * f;
    }
    const Vec3 pa = place_of(face, a), pb = place_of(face, b);
    const Vec3 p{core::lerp(pa.x, pb.x, k), core::lerp(pa.y, pb.y, k), core::lerp(pa.z, pb.z, k)};
    const float u = r.uv[size_t{a} * 2] * (1 - f) + r.uv[size_t{b} * 2] * f;
    const float v = r.uv[size_t{a} * 2 + 1] * (1 - f) + r.uv[size_t{b} * 2 + 1] * f;
    return it->second = add(at, p, u, v);
  }
  // Every triangle with the corners `cut` puts on its edges; false when none was cut.
  template <class Cut>
  bool split(Cut&& cut) {
    halves.clear();
    Patch& r = face.rest;
    std::vector<uint32_t> idx, tri;
    bool any = false;
    for (size_t t = 0; t < r.triangle.size(); t++) {
      const uint32_t c[3] = {r.indices[t * 3], r.indices[t * 3 + 1], r.indices[t * 3 + 2]};
      const uint32_t* of = &skin.indices[size_t{r.triangle[t]} * 3];
      uint32_t m[3];
      int n = 0;
      for (int e = 0; e < 3; e++) {
        // Asked from the lower corner, so both triangles of an edge cut it at one place.
        uint32_t a = c[e], b = c[(e + 1) % 3];
        if (before(place_of(face, b), place_of(face, a))) std::swap(a, b);
        const double k = cut(a, b);
        m[e] = k > 0 && k < 1 ? between(a, b, k, of) : UINT32_MAX;
        n += m[e] != UINT32_MAX;
      }
      const auto put = [&](uint32_t x, uint32_t y, uint32_t z) {
        idx.insert(idx.end(), {x, y, z});
        tri.push_back(r.triangle[t]);
      };
      any = any || n > 0;
      if (n == 0) {
        put(c[0], c[1], c[2]);
      } else if (n == 3) {
        put(c[0], m[0], m[2]), put(m[0], c[1], m[1]), put(m[2], m[1], c[2]), put(m[0], m[1], m[2]);
      } else if (n == 1) {
        const int e = m[0] != UINT32_MAX ? 0 : m[1] != UINT32_MAX ? 1 : 2;
        const uint32_t a = c[e], b = c[(e + 1) % 3], o = c[(e + 2) % 3];
        put(a, m[e], o), put(m[e], b, o);
      } else {
        // The corner between the two cut edges comes off; the four-sided rest in two.
        const int e = m[0] == UINT32_MAX ? 0 : m[1] == UINT32_MAX ? 1 : 2;
        const uint32_t a = c[e], b = c[(e + 1) % 3], o = c[(e + 2) % 3];
        const uint32_t mb = m[(e + 1) % 3], ma = m[(e + 2) % 3];
        put(ma, mb, o), put(a, b, mb), put(a, mb, ma);
      }
    }
    r.indices = std::move(idx);
    r.triangle = std::move(tri);
    return any;
  }
  static bool before(const Vec3& a, const Vec3& b) {
    return a.x != b.x ? a.x < b.x : a.y != b.y ? a.y < b.y : a.z < b.z;
  }
};

// How long an edge may be at `p`: short at the eyes and the mouth, longer away from them.
double longest_at(const Face& f, const Vec3& p, double fine) {
  const Spots s = spots_of(f);
  double near = 1e9;
  for (const Vec3& q : {s.eye[0], s.eye[1], s.mouth, s.corner[0], s.corner[1]})
    near = std::min(near, core::hypot3(p.x - q.x, p.y - q.y, (p.z - q.z) * 0.6));
  if (near > 2.2) return 1e9;
  return fine * (1 + 5 * core::smoothstep(0.45, 1.8, near));
}

// The corners of the mouth's line doubled: those of the triangles under it are the lower lip's.
void part_lips(Face& f) {
  Patch& r = f.rest;
  f.half.assign(r.at.size(), 0);
  std::map<uint32_t, uint32_t> lower;
  for (size_t c = 0; c < r.at.size(); c++) {
    const Vec3 p = place_of(f, static_cast<uint32_t>(c));
    const OnMouth m = on_mouth(f, p);
    if (std::abs(m.over) < 1e-6 && std::abs(m.along) < 1 && weight_out(f, p) > 0.5 &&
        f.worn[r.at[c].of[0]] < 0)
      f.half[c] = 1;
  }
  for (size_t t = 0; t < r.triangle.size(); t++) {
    double over = 0;
    for (int i = 0; i < 3; i++) over += on_mouth(f, place_of(f, r.indices[t * 3 + i])).over;
    if (over >= 0) continue;
    for (int i = 0; i < 3; i++) {
      uint32_t& c = r.indices[t * 3 + i];
      if (f.half[c] != 1) continue;
      const auto [it, fresh] = lower.try_emplace(c, 0);
      if (fresh) {
        it->second = static_cast<uint32_t>(r.at.size());
        r.at.push_back(Landing(r.at[c]));
        const float u = r.uv[size_t{c} * 2], v = r.uv[size_t{c} * 2 + 1];
        r.uv.insert(r.uv.end(), {u, v});
        const float p[3] = {f.place[size_t{c} * 3], f.place[size_t{c} * 3 + 1],
                            f.place[size_t{c} * 3 + 2]};
        f.place.insert(f.place.end(), p, p + 3);
        f.half.push_back(2);
      }
      c = it->second;
    }
  }
}

// Which pieces the model is of, joined where corners share a place; those the marks do not lie on
// are worn.
void find_worn(const Skin& skin, Face& f) {
  const auto n = static_cast<uint32_t>(skin.positions.size() / 3);
  std::vector<uint32_t> root(n);
  for (uint32_t v = 0; v < n; v++) root[v] = v;
  const auto find = [&](uint32_t v) {
    while (root[v] != v) v = root[v] = root[root[v]];
    return v;
  };
  const auto join = [&](uint32_t a, uint32_t b) { root[find(a)] = find(b); };
  std::map<std::array<float, 3>, uint32_t> at;
  for (uint32_t v = 0; v < n; v++) {
    const float* p = &skin.positions[size_t{v} * 3];
    join(v, at.try_emplace({p[0], p[1], p[2]}, v).first->second);
  }
  for (size_t i = 0; i + 2 < skin.indices.size(); i += 3)
    join(skin.indices[i], skin.indices[i + 1]), join(skin.indices[i], skin.indices[i + 2]);
  const Spots s = spots_of(f);
  std::vector<uint32_t> bare;
  for (const Vec3& p : {s.eye[0], s.eye[1], s.corner[0], s.corner[1], s.chin})
    bare.push_back(find(land(f, p).of[0]));
  f.worn.assign(n, -1);
  std::map<uint32_t, int> piece;
  for (uint32_t v = 0; v < n; v++) {
    const uint32_t r = find(v);
    if (std::find(bare.begin(), bare.end(), r) != bare.end()) continue;
    f.worn[v] = piece.try_emplace(r, static_cast<int>(piece.size())).first->second;
  }
  f.pieces.assign(piece.size(), {0, 0, 0});
}

// Where each worn piece touches the skin: the corner of it nearest the skin.
void hang_worn(Face& f) {
  std::vector<double> least(f.pieces.size(), 1e18);
  for (uint32_t v = 0; v < f.worn.size(); v++) {
    if (f.worn[v] < 0) continue;
    const Vec3 p = place_of(f, v);
    if (core::hypot3(p.x, p.y + 0.5, p.z) > 3) continue;
    const Vec3 q = landed_at(f, land(f, p));
    const double away = core::hypot3(p.x - q.x, p.y - q.y, p.z - q.z);
    double& best = least[static_cast<size_t>(f.worn[v])];
    if (away < best) best = away, f.pieces[static_cast<size_t>(f.worn[v])] = q;
  }
}

}  // namespace

bool make_face(const Skin& skin, const Marks& marks, Face& face, std::string& error, double fine) {
  const size_t vertices = skin.positions.size() / 3;
  for (const uint32_t i : skin.indices)
    if (i >= vertices || skin.uv.size() < vertices * 2) {
      error = "the model's triangles name a vertex it does not have";
      return false;
    }
  face = Face{};
  face.marks = marks;
  face.vertices = static_cast<uint32_t>(vertices);
  if (!set_space(skin, face, error)) return false;
  Work work{skin, face, {}};
  for (uint32_t v = 0; v < vertices; v++) {
    const Vec3 p = to_face(face, {skin.positions[size_t{v} * 3], skin.positions[size_t{v} * 3 + 1],
                                  skin.positions[size_t{v} * 3 + 2]});
    work.add(Landing{{v, v, v}, {1, 0, 0}, {0, 0, 0}}, p, skin.uv[size_t{v} * 2],
             skin.uv[size_t{v} * 2 + 1]);
  }
  face.rest.indices.assign(skin.indices.begin(), skin.indices.end());
  for (uint32_t t = 0; t < skin.indices.size() / 3; t++) face.rest.triangle.push_back(t);
  set_ground(skin, face);
  find_worn(skin, face);
  if (!face.pieces.empty()) set_ground(skin, face), hang_worn(face);
  const auto halve = [&](uint32_t a, uint32_t b) {
    if (face.worn[face.rest.at[a].of[0]] >= 0) return 0.0;
    const Vec3 p = place_of(face, a), q = place_of(face, b);
    const double long_ = core::hypot3(p.x - q.x, p.y - q.y, p.z - q.z);
    for (const double k : {0.0, 0.25, 0.5, 0.75, 1.0})
      if (long_ >
          longest_at(face,
                     {core::lerp(p.x, q.x, k), core::lerp(p.y, q.y, k), core::lerp(p.z, q.z, k)},
                     fine))
        return 0.5;
    return 0.0;
  };
  for (int round = 0; round < 9 && face.rest.triangle.size() < 60000; round++)
    if (!work.split(halve)) break;
  for (Landing& l : face.hold) l = {};
  const Spots s = spots_of(face);
  const Vec3 held[4] = {s.eye[0], s.eye[1], s.mouth, s.chin};
  for (int i = 0; i < 4; i++) face.hold[i] = land(face, held[i]);
  lay_inside(face, {}, face.rest);
  if (!marks.opens) {
    face.half.assign(face.rest.at.size(), 0);
    return true;
  }
  work.split([&](uint32_t a, uint32_t b) {
    const Vec3 p = place_of(face, a), q = place_of(face, b);
    const OnMouth m = on_mouth(face, p), n = on_mouth(face, q);
    if (face.worn[face.rest.at[a].of[0]] >= 0 ||
        std::min(std::abs(m.along), std::abs(n.along)) > 1.2 ||
        std::max(weight_out(face, p), weight_out(face, q)) <= 0.5 || (m.over > 0) == (n.over > 0))
      return 0.0;
    // The line bends: a few steps to where the edge is on it.
    double lo = 0, hi = 1;
    for (int i = 0; i < 40; i++) {
      const double k = 0.5 * (lo + hi);
      const Vec3 at{core::lerp(p.x, q.x, k), core::lerp(p.y, q.y, k), core::lerp(p.z, q.z, k)};
      ((on_mouth(face, at).over > 0) == (m.over > 0) ? lo : hi) = k;
    }
    return 0.5 * (lo + hi);
  });
  part_lips(face);
  return true;
}

}  // namespace ge::face
