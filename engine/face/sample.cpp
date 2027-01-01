// ge:summary make_sample_head: an egg of rings, a nose, a painted face, a pipe, a turned frame
// ge:keywords face sample make_sample_head paint picture rings egg
// ge:skill movie
// ge:test tests/face_test.cpp
#include "face/sample.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "face/marks.hpp"

namespace ge::face {
namespace {

namespace libm = core::libm;

constexpr int kRings = 9, kHalf = 6;  // rings between the poles; strips a half round
constexpr double kTall = 4, kWide = 2.9, kDeep = 3.3;

struct Rgb {
  double r, g, b;
};

// The front of the face at `x` to his left and `y` up, the head's units.
Rgb painted(double x, double y) {
  const double side = std::fabs(x);
  const auto blob = [](double dx, double dy, double wide, double high) {
    return dx * dx / (wide * wide) + dy * dy / (high * high) < 1;
  };
  Rgb c{196 - 9 * side * side, 148 - 9 * side * side, 118 - 8 * side * side};
  const auto over = [&](double share, const Rgb& to) {
    c = {core::lerp(c.r, to.r, share), core::lerp(c.g, to.g, share), core::lerp(c.b, to.b, share)};
  };
  if (y > 2.3 - 0.12 * x * x) return {74, 50, 34};                      // hair
  if (blob(side - 1.1, y - 0.75, 0.62, 0.5)) over(0.3, {110, 70, 60});  // the eye's hollow
  if (blob(side - 1.1, y - 0.7, 0.44, 0.23)) c = {228, 226, 218};       // the eye
  if (blob(side - 1.1, y - 0.7, 0.19, 0.2)) c = {52, 84, 110};          // the iris
  if (blob(side - 1.1, y - 0.7, 0.08, 0.1)) c = {14, 14, 18};
  if (std::fabs(y - 1.35 - 0.1 * (side - 1.1)) < 0.12 && std::fabs(side - 1.1) < 0.6)
    c = {78, 52, 36};                                                   // the brow
  if (side < 0.4 && y < -0.35 && y > -0.62) over(0.35, {110, 64, 54});  // under the nose
  if (side < 0.95 && std::fabs(y + 1.35) < 0.24) c = {156, 84, 78};     // the lips
  if (side < 0.92 && std::fabs(y + 1.35) < 0.05) c = {70, 30, 32};
  return c;
}

void normals_of(const std::vector<float>& p, const std::vector<uint32_t>& idx,
                std::vector<float>& out) {
  // Smooth over places, so a seam's two sides agree.
  const size_t n = p.size() / 3;
  std::vector<Vec3> sum(n);
  for (size_t t = 0; t < idx.size(); t += 3) {
    const auto at = [&](size_t v) { return Vec3{p[v * 3], p[v * 3 + 1], p[v * 3 + 2]}; };
    const Vec3 a = at(idx[t]), b = at(idx[t + 1]), c = at(idx[t + 2]);
    const Vec3 u{b.x - a.x, b.y - a.y, b.z - a.z}, v{c.x - a.x, c.y - a.y, c.z - a.z};
    const Vec3 w{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
    for (size_t k = 0; k < 3; k++) {
      Vec3& s = sum[idx[t + k]];
      s = {s.x + w.x, s.y + w.y, s.z + w.z};
    }
  }
  out.assign(p.size(), 0);
  for (size_t v = 0; v < n; v++) {
    Vec3 s{0, 0, 0};
    for (size_t o = 0; o < n; o++)
      if (std::equal(&p[v * 3], &p[v * 3] + 3, &p[o * 3]))
        s = {s.x + sum[o].x, s.y + sum[o].y, s.z + sum[o].z};
    const double len = std::max(1e-9, core::hypot3(s.x, s.y, s.z));
    out[v * 3] = static_cast<float>(s.x / len), out[v * 3 + 1] = static_cast<float>(s.y / len);
    out[v * 3 + 2] = static_cast<float>(s.z / len);
  }
}

}  // namespace

const char* sample_marks() {
  return "face sample eyes 1.1 0.7 -1.1 0.7 mouth 0.92 -1.35 -0.92 -1.35 chin 0 -3.1 "
         "eye 0.2 0.11 brow 0.3\n";
}

SampleHead make_sample_head(double left) {
  SampleHead h;
  h.width = 128, h.height = 64;
  // The picture: the face seen from in front on the left half, hair and neck on the right.
  for (int y = 0; y < h.height; y++)
    for (int x = 0; x < h.width; x++) {
      const double across = ((x % 64) + 0.5) / 64 * 2 - 1, up = 1 - (y + 0.5) / 64 * 2;
      Rgb c = painted(across * kWide, up * kTall);
      if (x >= 64) c = up > -0.45 ? Rgb{70, 47, 32} : Rgb{180, 134, 106};
      for (const double v : {c.r, c.g, c.b})
        h.rgb.push_back(static_cast<uint8_t>(core::clamp(v, 0, 255)));
    }
  const auto vertex = [&](double x, double y, double z, double u, double v) {
    for (const double c : {x * left, y, z}) h.positions.push_back(static_cast<float>(c));
    h.uv.push_back(static_cast<float>(u)), h.uv.push_back(static_cast<float>(v));
  };
  const auto triangle = [&](uint32_t a, uint32_t b, uint32_t c) {
    h.indices.insert(h.indices.end(), {a, left > 0 ? b : c, left > 0 ? c : b});
  };
  for (const double half : {1.0, -1.0}) {
    const auto base = static_cast<uint32_t>(h.positions.size() / 3);
    for (int r = 0; r <= kRings + 1; r++) {
      const double down = core::kPi * r / (kRings + 1);
      const bool pole = r == 0 || r == kRings + 1;
      const double y = pole ? (r ? -kTall : kTall) : kTall * libm::cos(down);
      const double round = pole ? 0 : libm::sin(down);
      const double slim = y < 0 ? 1 + 0.06 * y : 1;  // narrower toward the chin
      for (int k = 0; k <= kHalf; k++) {
        // The ends are the seam, where both halves must have the very same place.
        const double turn = core::kPi * (k / double(kHalf) - 0.5);
        const double x = k == 0       ? -round * kWide * slim
                         : k == kHalf ? round * kWide * slim
                                      : libm::sin(turn) * round * kWide * slim;
        double z = k == 0 || k == kHalf ? 0 : half * libm::cos(turn) * round * kDeep;
        if (half > 0 && k == kHalf / 2 && r == 5) z += 0.7;  // the nose
        vertex(x, y, z, (x / kWide + 1) / 4 + (half < 0 ? 0.5 : 0), (1 - y / kTall) / 2);
      }
    }
    for (uint32_t r = 0; r <= kRings; r++)
      for (uint32_t k = 0; k < kHalf; k++) {
        const uint32_t a = base + r * (kHalf + 1) + k, b = a + 1, c = a + kHalf + 1, d = c + 1;
        const auto put = [&](uint32_t p, uint32_t q, uint32_t s) {
          half > 0 ? triangle(p, q, s) : triangle(p, s, q);
        };
        if (r > 0) put(a, c, b);
        if (r < kRings) put(b, c, d);
      }
  }
  // The pipe: a bar out of the left corner of his mouth.
  h.pipe = static_cast<uint32_t>(h.positions.size() / 3);
  constexpr double kFrom[3] = {0.6, -1.35, 2.7}, kTo[3] = {0.5, -1.9, 5.2};
  for (int end = 0; end < 2; end++)
    for (int k = 0; k < 4; k++) {
      const double* at = end ? kTo : kFrom;
      vertex(at[0] + (k == 1 || k == 2 ? 0.14 : -0.14), at[1] + (k >= 2 ? 0.14 : -0.14), at[2], 0.9,
             0.2);
    }
  const uint32_t p = h.pipe;
  for (uint32_t k = 0; k < 4; k++) {
    const uint32_t n = (k + 1) % 4;
    triangle(p + k, p + n, p + 4 + n), triangle(p + k, p + 4 + n, p + 4 + k);
  }
  triangle(p + 4, p + 5, p + 6), triangle(p + 4, p + 6, p + 7);
  normals_of(h.positions, h.indices, h.normals);
  // Turned 30 degrees, leant 20 and carried off.
  const double c = libm::cos(core::kPi / 6), s = libm::sin(core::kPi / 6);
  const double c2 = libm::cos(core::kPi / 9), s2 = libm::sin(core::kPi / 9);
  const auto turn = [&](const std::vector<float>& from, std::vector<float>& to, double off) {
    for (size_t v = 0; v < from.size(); v += 3) {
      const double x = from[v] * c + from[v + 2] * s, z = from[v + 2] * c - from[v] * s;
      const double y = from[v + 1] * c2 - z * s2, out = from[v + 1] * s2 + z * c2;
      for (const double a : {x + off, y + off, out - off}) to.push_back(static_cast<float>(a));
    }
  };
  turn(h.positions, h.turned, 2), turn(h.normals, h.turned_normals, 0);

  std::vector<FrontMarks> front;
  std::string error;
  read_marks(sample_marks(), front, error);
  lay_marks(h.skin(), {.left = {left, 0, 0}}, front[0], h.marks, error);
  return h;
}

}  // namespace ge::face
