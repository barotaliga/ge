// Where an expression takes every corner of a face, and the face on a frame of its model
// (face/face.hpp).
//
// ge:summary bend: an expression slides the skin's corners and drops the jaw; pose: on a frame
// ge:keywords face bend pose lid brow smile jaw gaze slide push closest-point
// ge:skill movie
// ge:test tests/face_test.cpp
#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "face/face_space.hpp"

namespace ge::face {

namespace {

using core::clamp;
using core::lerp;
using core::smoothstep;
namespace libm = core::libm;

Vec3 sub(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 add(const Vec3& a, const Vec3& b, double k = 1) {
  return {a.x + b.x * k, a.y + b.y * k, a.z + b.z * k};
}
double dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec3 cross(const Vec3& a, const Vec3& b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
Vec3 unit(const Vec3& v) {
  const double l = core::hypot3(v.x, v.y, v.z);
  return l > 1e-12 ? Vec3{v.x / l, v.y / l, v.z / l} : Vec3{0, 0, 0};
}

// 1 at the middle, 0 from a distance of 1 on, smooth at both.
double bump(double x, double y) {
  const double d = 1 - x * x - y * y;
  return d > 0 ? d * d : 0;
}

struct Moved {
  double x = 0, y = 0;            // over the skin
  double px = 0, py = 0, pz = 0;  // off it
};

// How much eye `i` winks: shut, with the other open.
double winks(const Expression& e, int i) {
  return smoothstep(0.3, 0.9, e.lid[i] - std::max(0.0, e.lid[1 - i]));
}

// Where a shut eye's lids meet, of its height: a little under the middle; in a wink the cheek
// pushes the lower one up over the eye, so its plain skin covers what is painted there.
double lids_meet(const Expression& e, int i) { return lerp(-0.35, 0.15, winks(e, i)); }

// An eye's lids and what it looks at. Inside its painted edge the picture is pressed together
// between the lids; the skin over and under it stretches after them.
void eye(const Face& f, const Spots& s, const Expression& e, int i, const Vec3& p, Moved& m) {
  const double w = f.marks.eye_wide, h = f.marks.eye_high;
  const double x = (p.x - s.eye[i].x) / w, y = (p.y - s.eye[i].y) / h;
  const double over = std::max(1.3, f.marks.brow / h * 0.9), under = -2.6;
  if (std::abs(x) > 1.8 || y > over || y < under) return;
  double gx = x, gy = y;
  const double r = x * x + y * y;
  if (r < 1) {
    gx += e.look * 0.5 * (1 - r) * (1 - r) * 1.2;
    gy += e.lift * 0.5 * (1 - r) * (1 - r) * 1.2;
  }
  const double share = e.lid[i] * (1 - smoothstep(0.95, 1.8, std::abs(x)));
  // Where the lids' edges are.
  const double meet = lids_meet(e, i);
  const double top = share >= 0 ? lerp(1, meet, share) : 1 - 0.45 * share;
  const double low = share >= 0 ? lerp(-1, meet, share) : -1 + 0.2 * share;
  double to = 0;
  if (gy > 1)
    to = lerp(top, over, (gy - 1) / (over - 1));
  else if (gy < -1)
    to = lerp(low, under, (gy + 1) / (under + 1));
  else
    to = lerp(low, top, (gy + 1) / 2);
  m.x += (gx - x) * w;
  m.y += (to - y) * h;
}

void brow(const Face& f, const Spots& s, const Expression& e, int i, const Vec3& p, Moved& m) {
  const double left = i == 0 ? 1 : -1, x = p.x - s.eye[i].x, y = p.y - s.eye[i].y - f.marks.brow;
  const double all = bump(x / 0.55, y / 0.34);
  m.y += e.brow[i] * 0.15 * all;
  const double in = bump((x + left * 0.24) / 0.36, y / 0.34);
  const double out = bump((x - left * 0.22) / 0.34, y / 0.34);
  m.y += e.knit * (-0.14 * in + 0.05 * out);
  m.x -= left * e.knit * 0.05 * in;
  m.pz += (std::max(0.0, e.knit) * 0.035 * in) + std::max(0.0, -e.brow[i]) * 0.02 * all;
}

void mouth(const Face& f, const Spots& s, const Expression& e, const Vec3& p, int half, Moved& m) {
  const double wide = 0.5 * std::abs(s.corner[0].x - s.corner[1].x);
  const OnMouth on = on_mouth(f, p);
  for (int i = 0; i < 2; i++) {
    const double left = i == 0 ? 1 : -1;
    const double x = p.x - s.corner[i].x, y = p.y - s.corner[i].y, r = wide * 1.35;
    const double near = bump(x / r, y / r);
    m.y += e.corner[i] * (e.corner[i] > 0 ? 0.62 : 0.5) * wide * near;
    m.x += left * (0.34 * e.wide + 0.1 * std::abs(e.corner[i])) * wide * near;
    // The cheek over the corner goes up with a smile and bunches.
    const double cx = x - left * 0.06, cy = p.y - lerp(s.corner[i].y, s.eye[i].y, 0.45);
    const double cheek = bump(cx / 0.5, cy / 0.45);
    const double up = std::max(0.0, e.corner[i]);
    m.y += 0.07 * up * cheek;
    m.pz += (0.07 * up + 0.13 * e.puff) * cheek;
    m.px += left * 0.05 * e.puff * cheek;
  }
  const double mid = clamp(1 - on.along * on.along, 0, 1);
  const bool upper = half == 1 || (half == 0 && on.over >= 0);
  if (upper) {
    const double fall = 1 - smoothstep(0, 0.4, on.over);
    m.y += (0.13 * e.lip + 0.03 * e.open) * mid * fall;
    return;
  }
  // The jaw: the lip's middle comes down the most, the corners stay, the chin goes whole.
  const double drop = 0.4 * e.open, chin = std::max(0.15, -on_mouth(f, s.chin).over);
  const double across = 1 - smoothstep(0.55, 1.15, std::abs(p.x - s.chin.x));
  const double down = smoothstep(0, chin * 0.8, -on.over);
  const double neck = 1 - smoothstep(chin * 1.05, chin * 1.05 + 0.7, -on.over);
  const double share = lerp(mid, across, down) * neck;
  m.py -= drop * share;
  m.pz -= drop * 0.25 * share * down;
}

}  // namespace

Vec3 to_face(const Face& f, const Vec3& model) {
  const Vec3 d = sub(model, f.middle);
  return {dot(d, f.side) / f.unit, dot(d, f.up) / f.unit, dot(d, f.out) / f.unit};
}

Spots spots_of(const Face& f) {
  Spots s;
  for (int i = 0; i < 2; i++) {
    s.eye[i] = to_face(f, f.marks.eye[i]);
    s.corner[i] = to_face(f, f.marks.mouth[i]);
  }
  s.mouth = {(s.corner[0].x + s.corner[1].x) / 2, (s.corner[0].y + s.corner[1].y) / 2,
             (s.corner[0].z + s.corner[1].z) / 2};
  s.chin = to_face(f, f.marks.chin);
  return s;
}

bool set_space(const Skin& skin, Face& f, std::string& error) {
  const Marks& m = f.marks;
  const Vec3 across = sub(m.eye[0], m.eye[1]);
  f.unit = core::hypot3(across.x, across.y, across.z);
  if (!(f.unit > 0)) {
    error = "the two eyes are at one place: give each eye's own middle";
    return false;
  }
  f.side = unit(across);
  f.middle = add(m.eye[1], across, 0.5);
  const Vec3 lips = add(m.mouth[1], sub(m.mouth[0], m.mouth[1]), 0.5);
  const Vec3 rise = sub(f.middle, lips);
  f.up = unit(add(rise, f.side, -dot(rise, f.side)));
  if (dot(rise, f.up) < 0.1 * f.unit || dot(sub(m.mouth[0], m.mouth[1]), f.side) <= 0) {
    error =
        "the mouth is not under the eyes, or its corners are the other way round: his left eye and "
        "his left corner come first";
    return false;
  }
  f.out = cross(f.side, f.up);
  // The head lies behind its face.
  double ahead = 0;
  for (size_t v = 0; v + 2 < skin.positions.size(); v += 3) {
    const Vec3 d = sub({skin.positions[v], skin.positions[v + 1], skin.positions[v + 2]}, f.middle);
    if (core::hypot3(d.x, d.y, d.z) < f.unit * 2.5) ahead += dot(d, f.out);
  }
  f.mirrored = ahead > 0;
  if (f.mirrored) f.out = {-f.out.x, -f.out.y, -f.out.z};
  return true;
}

void set_ground(const Skin& skin, Face& f) {
  f.ground.clear(), f.ground_at.clear();
  for (size_t t = 0; t + 2 < skin.indices.size(); t += 3) {
    Vec3 p[3];
    bool near = false;
    if (!f.worn.empty() && f.worn[skin.indices[t]] >= 0) continue;
    for (int i = 0; i < 3; i++) {
      p[i] = place_of(f, skin.indices[t + i]);
      near = near || core::hypot3(p[i].x, p[i].y + 0.5, p[i].z) < 3.2;
    }
    if (!near) continue;
    for (int i = 0; i < 3; i++) {
      f.ground.push_back(skin.indices[t + i]);
      for (const double v : {p[i].x, p[i].y, p[i].z}) f.ground_at.push_back(static_cast<float>(v));
    }
  }
}

OnMouth on_mouth(const Face& f, const Vec3& p) {
  const Spots s = spots_of(f);
  OnMouth m;
  const double half = std::max(1e-6, 0.5 * (s.corner[0].x - s.corner[1].x));
  m.along = (p.x - s.mouth.x) / half;
  const double line = lerp(s.corner[1].y, s.corner[0].y, clamp(0.5 + 0.5 * m.along, 0, 1));
  m.over = p.y - line - f.marks.lip * clamp(1 - m.along * m.along, 0, 1);
  return m;
}

Vec3 mouth_at(const Face& f, double along) {
  const Spots s = spots_of(f);
  const double k = 0.5 + 0.5 * along, mid = 1 - along * along;
  return {lerp(s.corner[1].x, s.corner[0].x, k),
          lerp(s.corner[1].y, s.corner[0].y, k) + f.marks.lip * mid,
          lerp(s.corner[1].z, s.corner[0].z, k) + 0.35 * mid};
}

double weight_out(const Face& f, const Vec3& p) {
  const Spots s = spots_of(f);
  const double eyes = 0.5 * (s.eye[0].z + s.eye[1].z);
  const double k = s.mouth.y < -1e-6 ? clamp(p.y / s.mouth.y, 0, 1.3) : 0;
  const double over = p.z - lerp(eyes, s.mouth.z, k);
  return smoothstep(-1.3, -0.75, over) * (1 - smoothstep(0.7, 1.0, over));
}

Landing land(const Face& f, const Vec3& p) {
  Landing best;
  double least = 1e18;
  for (size_t t = 0; t < f.ground.size(); t += 3) {
    const float* g = &f.ground_at[t * 3];
    const Vec3 a{g[0], g[1], g[2]}, b{g[3], g[4], g[5]}, c{g[6], g[7], g[8]};
    // The nearest place of a triangle: inside it, or on the nearest of its edges.
    const Vec3 ab = sub(b, a), ac = sub(c, a), ap = sub(p, a), n = cross(ab, ac);
    const double area = dot(n, n);
    double s[3] = {1, 0, 0};
    bool inside = false;
    if (area > 1e-18) {
      s[1] = dot(cross(ap, ac), n) / area;
      s[2] = dot(cross(ab, ap), n) / area;
      s[0] = 1 - s[1] - s[2];
      inside = s[0] >= 0 && s[1] >= 0 && s[2] >= 0;
    }
    const Vec3 v[3] = {a, b, c};
    const auto far = [&](const double* w) {
      Vec3 q{0, 0, 0};
      for (int i = 0; i < 3; i++) q = add(q, v[i], w[i]);
      const Vec3 d = sub(q, p);
      return dot(d, d);
    };
    double away = inside ? far(s) : 1e18;
    if (!inside)
      for (int i = 0; i < 3; i++) {
        const int j = (i + 1) % 3;
        const Vec3 d = sub(v[j], v[i]);
        const double l = dot(d, d), k = l > 0 ? clamp(dot(sub(p, v[i]), d) / l, 0, 1) : 0;
        double w[3] = {0, 0, 0};
        w[i] = 1 - k, w[j] = k;
        const double q = far(w);
        if (q < away) away = q, std::copy(w, w + 3, s);
      }
    if (away >= least) continue;
    least = away;
    for (int i = 0; i < 3; i++) best.of[i] = f.ground[t + i], best.share[i] = float(s[i]);
  }
  return best;
}

Vec3 landed_at(const Face& f, const Landing& l) {
  Vec3 p{0, 0, 0};
  for (int k = 0; k < 3; k++) p = add(p, place_of(f, l.of[k]), l.share[k]);
  return p;
}

namespace {

Moved moved(const Face& f, const Spots& s, const Expression& e, const Vec3& p, int half) {
  Moved m;
  const double w = weight_out(f, p);
  if (w <= 0 || core::hypot3(p.x, p.y + 0.5, 0) > 3) return m;
  // One after the other, each from where the last one left it: none of them alone folds the skin
  // over itself, so together they do not either.
  for (int i = 0; i < 2; i++) eye(f, s, e, i, p, m);
  for (int i = 0; i < 2; i++) brow(f, s, e, i, {p.x + m.x, p.y + m.y, p.z}, m);
  mouth(f, s, e, {p.x + m.x, p.y + m.y, p.z}, half, m);
  for (double* v : {&m.x, &m.y, &m.px, &m.py, &m.pz}) *v *= w;
  return m;
}

void set_push(Landing& l, double x, double y, double z) {
  l.push[0] = static_cast<float>(x), l.push[1] = static_cast<float>(y);
  l.push[2] = static_cast<float>(z);
}

// Where what does not show is folded to, all its corners on one point under the skin: so what
// `Patch::inside` holds is always as long, in the same order and of the same colours.
Landing folded(const Face& f, const Vec3& at) {
  Landing l = land(f, at);
  set_push(l, 0, 0, -0.3);
  return l;
}

// THE INSIDE: a sheet hung from the upper lip and the lower one, set back from both: the gum and
// the teeth go with the upper lip, the tongue's dark with the lower. Toward the corners the teeth
// are in the cheek's shade.
void hang_inside(const Face& f, const Spots& s, const Expression& e, Patch& out) {
  constexpr uint32_t kColumns = 40, kTooth = 4;
  struct Row {
    double over, back;  // off its lip; a negative `over` of the upper's is held to the gap
    bool upper, teeth;
    uint8_t rgb[3];
  };
  constexpr Row kRows[] = {
      {0.1, 0.05, true, false, {58, 22, 20}},     {0.02, 0.035, true, true, {150, 138, 116}},
      {-0.09, 0.04, true, true, {196, 188, 166}}, {-0.095, 0.1, true, false, {20, 6, 6}},
      {0.03, 0.12, false, false, {62, 20, 20}},   {-0.13, 0.06, false, false, {34, 11, 11}}};
  const bool shows = e.open > 0 || e.lip > 0;
  const Landing away = folded(f, s.mouth);
  for (const Row& row : kRows)
    for (uint32_t i = 0; i <= kColumns; i++) {
      const double along = -0.995 + 1.99 * i / kColumns, ends = 1 - along * along;
      const double lit = !row.teeth ? 1
                                    : (i % kTooth == 0 ? 0.55 : 1) *
                                          lerp(1, 0.12, smoothstep(0.35, 0.95, std::abs(along)));
      for (const uint8_t c : row.rgb) out.inside_rgb.push_back(static_cast<uint8_t>(c * lit));
      if (!shows) {
        out.inside.push_back(away);
        continue;
      }
      const Vec3 p = landed_at(f, land(f, mouth_at(f, along)));
      const Moved u = moved(f, s, e, p, 1), d = moved(f, s, e, p, 2);
      const double gap = std::max(0.0, u.y + u.py - d.y - d.py);
      const Moved& m = row.upper ? u : d;
      Landing l = land(f, {p.x + m.x, p.y + m.y, p.z});
      const double over = row.over < 0 && row.upper ? std::max(row.over, -0.6 * gap)
                          : row.upper               ? row.over
                                                    : std::min(row.over, 0.3 * gap);
      set_push(l, m.px, m.py + over * std::min(1.0, 0.3 + ends), m.pz - row.back);
      out.inside.push_back(l);
    }
  for (uint32_t k = 0; k + 1 < std::size(kRows); k++)
    for (uint32_t i = 0; i < kColumns; i++) {
      const uint32_t a = k * (kColumns + 1) + i, b = a + 1, c = a + kColumns + 1, d = c + 1;
      // Both ways round: the sheet folds where the lips nearly touch.
      out.inside_indices.insert(out.inside_indices.end(), {a, b, c, b, d, c, a, c, b, b, c, d});
    }
}

// How far out the skin is at `x`, `y`, seen from in front; `near` and a little more at the most, so
// neither a cigar nor the tip of the nose is taken for it. False beside it.
bool front_of(const Face& f, double x, double y, double near, double& z) {
  bool any = false;
  for (size_t t = 0; t < f.ground.size(); t += 3) {
    const float* g = &f.ground_at[t * 3];
    const double area = (g[3] - g[0]) * (g[7] - g[1]) - (g[6] - g[0]) * (g[4] - g[1]);
    if (std::abs(area) < 1e-9) continue;
    const double b = ((x - g[0]) * (g[7] - g[1]) - (g[6] - g[0]) * (y - g[1])) / area;
    const double c = ((g[3] - g[0]) * (y - g[1]) - (x - g[0]) * (g[4] - g[1])) / area;
    if (b < 0 || c < 0 || b + c > 1) continue;
    const double at = g[2] + b * (g[5] - g[2]) + c * (g[8] - g[2]);
    if (std::abs(at - near) < 0.4 && (!any || at > z)) any = true, z = at;
  }
  return any;
}

// The plane that lies on the skin round an eye, `wide` and `high` to its edges: `at` + `lean` * x,
// y.
struct Plane {
  double at = 0, lean[2] = {0, 0};
};
Plane plane_on(const Face& f, const Vec3& eye, double wide, double high) {
  Plane p;
  double sum = 0, spread[2] = {0, 0}, seen[25][3];
  size_t n = 0;
  for (int r = -2; r <= 2; r++)
    for (int c = -2; c <= 2; c++) {
      const double x = c * 0.45 * wide, y = r * 0.45 * high;
      double z = 0;
      if (!front_of(f, eye.x + x, eye.y + y, eye.z, z)) continue;
      seen[n][0] = x, seen[n][1] = y, seen[n][2] = z, n++;
      sum += z;
      // Each slope alone, as the places are even.
      p.lean[0] += x * z, p.lean[1] += y * z, spread[0] += x * x, spread[1] += y * y;
    }
  p.at = eye.z;
  for (int k = 0; k < 2; k++)
    p.lean[k] = n == std::size(seen) ? clamp(p.lean[k] / spread[k], -1, 1) : 0;
  if (n == 0) return p;
  // Over all of it, but never off the face for a ridge's sake.
  p.at = -1e9;
  for (size_t k = 0; k < n; k++)
    p.at = std::max(p.at, seen[k][2] - p.lean[0] * seen[k][0] - p.lean[1] * seen[k][1]);
  p.at = std::min(p.at + 0.025, sum / static_cast<double>(n) + 0.17);
  return p;
}

// AN EYE OF HIS OWN: what is painted there is a dark smudge as often as an eye, so pulled wide it
// is a wider smudge, and turned aside it is the same one. So a ball shows between the lids, growing
// out of a slit, when the eye is opened past half, when it glances well aside and when the other
// winks: the lids' dark edge, the white, the iris turned where he looks, the pupil and a glint,
// each a disc a little over the last and none outside the lids. They lean as the skin there does
// and are one stiff piece, so a brow or a nose that stands out cuts them cleanly. A shut eye has
// its lashes instead, a dark line where the lids meet.
void hang_eye(const Face& f, const Spots& s, const Expression& e, int i, Patch& out) {
  const double wide = 0.92 * f.marks.eye_wide;
  const double most = std::max(1.2 * f.marks.eye_high, 0.58 * wide);
  const double torn = smoothstep(0.5, 1, -e.lid[i]);
  const double told = std::max(smoothstep(0.35, 0.8, std::max(std::abs(e.look), std::abs(e.lift))),
                               winks(e, 1 - i));
  const double shut = clamp(e.lid[i], 0, 1), lashes = smoothstep(0.75, 1, shut);
  const double high = std::max(most * torn, 0.74 * most * told * (1 - shut));
  const bool ball = high > 0.06 * wide;

  const Landing away = folded(f, s.eye[i]);
  const Vec3 held_at = landed_at(f, away);
  const Plane on = ball || lashes > 0 ? plane_on(f, s.eye[i], wide, most) : Plane{};
  double off = 0.006;
  const auto corner_at = [&](bool shows, double x, double y) {
    Landing l = away;
    if (shows)
      set_push(l, s.eye[i].x + x - held_at.x, s.eye[i].y + y - held_at.y,
               on.at + on.lean[0] * x + on.lean[1] * y + off - held_at.z);
    out.inside.push_back(l);
  };
  // Both ways round, as a game may turn its models over.
  const auto triangle = [&](uint32_t a, uint32_t b, uint32_t c) {
    out.inside_indices.insert(out.inside_indices.end(), {a, b, c, a, c, b});
  };

  // Hung in a bow when he sleeps or blinks, arched over the cheek when he winks.
  constexpr uint32_t kAlong = 16;
  constexpr uint8_t kLash[3] = {34, 20, 17};
  const double bow = lerp(-0.14, 0.26, winks(e, i)) * wide;
  const double line = lids_meet(e, i) * f.marks.eye_high;
  const auto first = static_cast<uint32_t>(out.inside.size());
  for (uint32_t k = 0; k <= kAlong; k++) {
    const double x = 2.0 * k / kAlong - 1, mid = 1 - x * x;
    const double y = line + bow * (mid - 0.5), thick = lashes * wide * (0.03 + 0.09 * mid);
    for (const double edge : {thick, -thick}) {
      corner_at(lashes > 0, x * wide, y + edge);
      for (const uint8_t c : kLash) out.inside_rgb.push_back(c);
    }
    if (k == kAlong) continue;
    const uint32_t a = first + 2 * k;
    triangle(a, a + 1, a + 3), triangle(a, a + 3, a + 2);
  }

  struct Disc {
    double across, up;  // its half width and height; of `wide` and `high`, a turning one of `wide`
    double at[2];       // its middle off the iris's, of `wide`
    bool turns;
    uint8_t rgb[3];
  };
  constexpr Disc kDiscs[] = {{1.07, 1.11, {0, 0}, false, {58, 34, 27}},
                             {0.98, 0.96, {0, 0}, false, {186, 172, 156}},
                             {0.42, 0.42, {0, 0}, true, {52, 56, 52}},
                             {0.2, 0.2, {0, 0}, true, {9, 8, 8}},
                             {0.07, 0.07, {0.12, 0.14}, true, {226, 226, 220}}};
  constexpr uint32_t kRound = 28, kRings = 4;
  const double turn[2] = {e.look * 0.46 * wide, e.lift * 0.35 * high};
  for (const Disc& d : kDiscs) {
    const auto base = static_cast<uint32_t>(out.inside.size());
    for (uint32_t r = 0; r <= kRings; r++)
      for (uint32_t k = 0; k < (r ? kRound : 1); k++) {
        const double a = 2 * core::kPi * k / kRound, far = double(r) / kRings;
        const double u = d.at[0] + far * d.across * libm::cos(a);
        const double v = d.at[1] + far * d.up * libm::sin(a);
        double x = u * wide, y = v * high;
        if (d.turns) {
          x = clamp(x + turn[0], -0.96 * wide, 0.96 * wide);
          const double lid = 0.94 * high * std::sqrt(1 - x * x / (wide * wide));
          y = clamp(v * wide + turn[1], -lid, lid);
        }
        corner_at(ball, x, 0.12 * high + y);
        // The upper lid's shade lies on the ball, and it is dark round its rim.
        const double lit =
            (1 - 0.5 * smoothstep(0.1, 1, v)) * (1 - 0.3 * smoothstep(0.35, 1, u * u + v * v));
        for (const uint8_t c : d.rgb) out.inside_rgb.push_back(static_cast<uint8_t>(c * lit));
      }
    const auto corner = [&](uint32_t r, uint32_t k) {
      return r ? base + 1 + (r - 1) * kRound + k % kRound : base;
    };
    for (uint32_t r = 0; r < kRings; r++)
      for (uint32_t k = 0; k < kRound; k++) {
        triangle(corner(r, k), corner(r + 1, k), corner(r + 1, k + 1));
        if (r) triangle(corner(r, k), corner(r + 1, k + 1), corner(r, k + 1));
      }
    off += 0.005;
  }
}

}  // namespace

void lay_inside(const Face& f, const Expression& e, Patch& out) {
  out.inside.clear(), out.inside_rgb.clear(), out.inside_indices.clear();
  const Spots s = spots_of(f);
  if (f.marks.opens) hang_inside(f, s, e, out);
  for (int i = 0; i < 2; i++) hang_eye(f, s, e, i, out);
}

void bend(const Face& f, const Expression& expression, Patch& out) {
  out = f.rest;
  const Expression e = held(expression);
  if (still(e)) return;
  const Spots s = spots_of(f);
  std::vector<Moved> carried;
  carried.reserve(f.pieces.size());
  for (const Vec3& p : f.pieces) carried.push_back(moved(f, s, e, p, 0));
  for (uint32_t c = 0; c < out.at.size(); c++) {
    Landing& l = out.at[c];
    const int piece = f.worn[l.of[0]];
    if (piece >= 0) {
      const Moved& m = carried[static_cast<size_t>(piece)];
      set_push(l, m.x + m.px, m.y + m.py, m.pz);
      continue;
    }
    const Vec3 p = place_of(f, c);
    const Moved m = moved(f, s, e, p, f.half[c]);
    if (m.x != 0 || m.y != 0) l = land(f, {p.x + m.x, p.y + m.y, p.z});
    set_push(l, m.px, m.py, m.pz);
    if (m.pz == 0) continue;
    // A bulge turns the light: its slope along both ways.
    constexpr double kStep = 0.02;
    const double h = moved(f, s, e, {p.x + kStep, p.y, p.z}, f.half[c]).pz;
    const double v = moved(f, s, e, {p.x, p.y + kStep, p.z}, f.half[c]).pz;
    l.tilt[0] = static_cast<float>((m.pz - h) / kStep);
    l.tilt[1] = static_cast<float>((m.pz - v) / kStep);
  }
  lay_inside(f, e, out);
}

Turned turned(const Face& f, std::span<const float> frame) {
  Vec3 at[4];
  for (int i = 0; i < 4; i++) {
    at[i] = {0, 0, 0};
    for (int k = 0; k < 3; k++) {
      const float* v = &frame[size_t{f.hold[i].of[k]} * 3];
      at[i] = add(at[i], {v[0], v[1], v[2]}, f.hold[i].share[k]);
    }
  }
  Turned t;
  const Vec3 across = sub(at[0], at[1]);
  t.unit = core::hypot3(across.x, across.y, across.z);
  t.side = unit(across);
  const Vec3 rise = sub(add(at[1], across, 0.5), at[2]);
  t.up = unit(add(rise, t.side, -dot(rise, t.side)));
  t.out = cross(t.side, t.up);
  if (f.mirrored) t.out = {-t.out.x, -t.out.y, -t.out.z};
  return t;
}

void pose(const Turned& t, std::span<const Landing> at, std::span<const float> frame,
          std::span<const float> frame_normals, std::vector<float>& positions,
          std::vector<float>& normals) {
  positions.resize(at.size() * 3);
  normals.resize(at.size() * 3);
  for (size_t c = 0; c < at.size(); c++) {
    const Landing& l = at[c];
    Vec3 p{0, 0, 0}, n{0, 0, 0};
    for (int k = 0; k < 3; k++) {
      const size_t v = size_t{l.of[k]} * 3;
      p = add(p, {frame[v], frame[v + 1], frame[v + 2]}, l.share[k]);
      n = add(n, {frame_normals[v], frame_normals[v + 1], frame_normals[v + 2]}, l.share[k]);
    }
    p = add(p, t.side, l.push[0] * t.unit);
    p = add(p, t.up, l.push[1] * t.unit);
    p = add(p, t.out, l.push[2] * t.unit);
    n = add(add(unit(n), t.side, l.tilt[0]), t.up, l.tilt[1]);
    n = unit(n);
    const double q[3] = {p.x, p.y, p.z}, m[3] = {n.x, n.y, n.z};
    for (int k = 0; k < 3; k++)
      positions[c * 3 + k] = float(q[k]), normals[c * 3 + k] = float(m[k]);
  }
}

}  // namespace ge::face
