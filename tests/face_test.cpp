// engine/face: a face cut fine is the model itself until something moves; no crack opens along a
// seam or an edge whatever it does; lids cover the painted eye, the mouth opens with teeth in it,
// a smile's corner goes up; what is worn is carried whole; any frame carries it alike; and marks
// that cannot be are refused.
//
// ge:summary Tests: make_face, bend and pose on a made-up head: rest, seams, lids, mouth, marks
// ge:keywords test face expression bend pose marks seam crack lid mouth teeth worn
// ge:skill movie testing
#include "face/face.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "face/marks.hpp"
#include "face/sample.hpp"

namespace {

namespace gf = ge::face;
using ge::core::Vec3;

struct Posed {
  gf::Patch patch;
  std::vector<float> at, normals;
  std::vector<float> inside, inside_normals;
};

const gf::SampleHead& head() {
  static const gf::SampleHead h = gf::make_sample_head();
  return h;
}
const gf::Face& face() {
  static const gf::Face f = [] {
    gf::Face made;
    std::string error;
    CHECK_MSG(gf::make_face(head().skin(), head().marks, made, error), error);
    return made;
  }();
  return f;
}
Posed posed(const gf::Expression& e, bool turned = false) {
  const auto& h = head();
  Posed p;
  gf::bend(face(), e, p.patch);
  const auto& frame = turned ? h.turned : h.positions;
  const auto& normals = turned ? h.turned_normals : h.normals;
  const auto t = gf::turned(face(), frame);
  gf::pose(t, p.patch.at, frame, normals, p.at, p.normals);
  gf::pose(t, p.patch.inside, frame, normals, p.inside, p.inside_normals);
  return p;
}
const Posed& rest() {
  static const Posed p = posed({});
  return p;
}
gf::Expression all_the_way(const char* name) { return gf::expression(name)->full; }

Vec3 at(const std::vector<float>& p, size_t v) { return {p[v * 3], p[v * 3 + 1], p[v * 3 + 2]}; }
double apart(const Vec3& a, const Vec3& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                   (a.z - b.z) * (a.z - b.z));
}

// The colour somebody in front sees at a place on the face: the painted one under it.
std::array<int, 3> seen(const Posed& p, double x, double y) {
  const auto& h = head();
  double best = -1e9, u = 0, v = 0;
  for (size_t t = 0; t < p.patch.indices.size(); t += 3) {
    const uint32_t* c = &p.patch.indices[t];
    const Vec3 a = at(p.at, c[0]), b = at(p.at, c[1]), d = at(p.at, c[2]);
    const double area = (b.x - a.x) * (d.y - a.y) - (d.x - a.x) * (b.y - a.y);
    if (area < 1e-12) continue;
    const double s = ((x - a.x) * (d.y - a.y) - (d.x - a.x) * (y - a.y)) / area;
    const double k = ((b.x - a.x) * (y - a.y) - (x - a.x) * (b.y - a.y)) / area;
    const double z = a.z + s * (b.z - a.z) + k * (d.z - a.z);
    if (s < 0 || k < 0 || s + k > 1 || z < best) continue;
    const auto& uv = p.patch.uv;
    best = z;
    u = uv[size_t{c[0]} * 2] * (1 - s - k) + uv[size_t{c[1]} * 2] * s + uv[size_t{c[2]} * 2] * k;
    v = uv[size_t{c[0]} * 2 + 1] * (1 - s - k) + uv[size_t{c[1]} * 2 + 1] * s +
        uv[size_t{c[2]} * 2 + 1] * k;
  }
  const auto i = (static_cast<size_t>(v * h.height) * static_cast<size_t>(h.width) +
                  static_cast<size_t>(u * h.width)) *
                 3;
  return {h.rgb[i], h.rgb[i + 1], h.rgb[i + 2]};
}

}  // namespace

namespace {

// How many of the triangles laid over the paint have any size: what does not show is folded up.
int shown(const Posed& p) {
  int n = 0;
  const std::vector<uint32_t>& t = p.patch.inside_indices;
  for (size_t i = 0; i + 2 < t.size(); i += 3)
    n += apart(at(p.inside, t[i]), at(p.inside, t[i + 1])) > 1e-4 &&
         apart(at(p.inside, t[i]), at(p.inside, t[i + 2])) > 1e-4;
  return n;
}

}  // namespace

TEST(at_rest_it_is_the_model_itself) {
  const Posed& p = rest();
  CHECK(p.patch.indices.size() > 4 * head().indices.size());
  CHECK(shown(p) == 0);
  for (size_t c = 0; c < p.patch.at.size(); c++) {
    const gf::Landing& l = p.patch.at[c];
    double sum = 0;
    Vec3 on{0, 0, 0};
    for (size_t k = 0; k < 3; k++) {
      const Vec3 v = at(head().positions, l.of[k]);
      const double s = static_cast<double>(l.share[k]);
      sum += s;
      on = {on.x + v.x * s, on.y + v.y * s, on.z + v.z * s};
    }
    CHECK(std::fabs(sum - 1) < 1e-5 && apart(on, at(p.at, c)) < 1e-4);
    CHECK(l.push[0] == 0 && l.push[1] == 0 && l.push[2] == 0);
  }
}

TEST(no_crack_opens_whatever_it_does) {
  const gf::Face& f = face();
  // The corners at one place, by which lip they are on.
  std::map<std::array<float, 4>, std::vector<size_t>> places;
  for (size_t c = 0; c < f.rest.at.size(); c++)
    places[{f.place[c * 3], f.place[c * 3 + 1], f.place[c * 3 + 2], float(f.half[c])}].push_back(c);
  size_t shared = 0;
  for (const gf::Named& n : gf::expressions()) {
    const Posed p = posed(n.full);
    for (const auto& [place, corners] : places)
      for (size_t k = 1; k < corners.size(); k++) {
        shared++;
        CHECK_MSG(apart(at(p.at, corners[0]), at(p.at, corners[k])) < 2e-3 * f.unit,
                  std::string(n.name) + " opens a seam");
      }
  }
  CHECK(shared > 50);
}

TEST(nothing_folds_over_itself) {
  for (const gf::Named& n : gf::expressions()) {
    const Posed p = posed(n.full);
    size_t over = 0, all = 0;
    for (size_t t = 0; t < p.patch.indices.size(); t += 3) {
      const uint32_t* c = &p.patch.indices[t];
      const auto area = [&](const std::vector<float>& q) {
        const Vec3 a = at(q, c[0]), b = at(q, c[1]), d = at(q, c[2]);
        return (b.x - a.x) * (d.y - a.y) - (d.x - a.x) * (b.y - a.y);
      };
      // Those that look forward: the jaw's underside turns away as it drops.
      if (area(rest().at) < 1e-4 || rest().normals[c[0] * 3 + 2] < 0.5f) continue;
      all++;
      over += area(p.at) < -1e-4;
    }
    CHECK_MSG(over * 200 < all, std::string(n.name) + ": " + std::to_string(over) + " of " +
                                    std::to_string(all) + " triangles lie face down");
  }
}

TEST(lids_cover_the_painted_eye_and_brows_go_up) {
  const auto bright = [](const std::array<int, 3>& c) { return c[0] + c[1] + c[2]; };
  const double x = 1.1 + 0.3, y = 0.7;  // the white beside his left iris
  gf::Expression wink;
  wink.lid[0] = 1;
  const Posed p = posed(wink);
  CHECK(bright(seen(rest(), x, y)) > 600 && bright(seen(rest(), -x, y)) > 600);
  const auto lid = seen(p, x, y);
  CHECK_MSG(lid[0] > lid[2] + 30, "the lid shows " + std::to_string(lid[0]) + " " +
                                      std::to_string(lid[1]) + " " + std::to_string(lid[2]));
  CHECK(bright(seen(p, -x, y)) > 600);
  // The iris goes where he looks: his left is +x.
  gf::Expression left;
  left.look = 1;
  const auto iris = seen(posed(left), 1.1 + 0.22, 0.7);
  CHECK_MSG(iris[2] > iris[0], "no iris where he looks");
}

TEST(a_smiles_corner_goes_up_and_the_mouth_opens_on_teeth) {
  const gf::Face& f = face();
  size_t corner = 0;
  double best = 1e9;
  for (size_t c = 0; c < f.rest.at.size(); c++) {
    const Vec3 p = at(rest().at, c);
    const double d = apart(p, head().marks.mouth[1]);
    if (d < best && f.half[c] == 0) best = d, corner = c;
  }
  CHECK(at(posed(all_the_way("smile")).at, corner).y > at(rest().at, corner).y + 0.15);
  CHECK(at(posed(all_the_way("frown")).at, corner).y < at(rest().at, corner).y - 0.15);
  gf::Expression open;
  open.open = 0.6;
  const Posed p = posed(open);
  CHECK(shown(p) > 100 && p.patch.inside_rgb.size() == p.patch.inside.size() * 3);
  int white = 0;
  for (size_t i = 0; i < p.patch.inside_rgb.size(); i += 3) white += p.patch.inside_rgb[i] > 180;
  CHECK(white > 10);
  // The chin comes down with it.
  double low = 1e9, was = 1e9;
  for (size_t c = 0; c < f.rest.at.size(); c++)
    low = std::min(low, at(p.at, c).y), was = std::min(was, at(rest().at, 0).y);
  CHECK(low < was);
}

TEST(eyes_opened_wide_show_their_whites) {
  // The red of what is laid over the paint at a place: its discs come one over the other, in order.
  const auto spot = [](const Posed& p, double x, double y) {
    int red = -1;
    for (size_t c = 0; c < p.inside.size() / 3; c++) {
      const Vec3 q = at(p.inside, c);
      if (std::hypot(q.x - x, q.y - y) < 0.05) red = p.patch.inside_rgb[c * 3];
    }
    return red;
  };
  gf::Expression wide;
  wide.lid[0] = wide.lid[1] = -1;
  const Posed p = posed(wide);
  CHECK(shown(p) > 100);
  CHECK(spot(p, 1.1 + 0.3, 0.72) > 100 && spot(p, -1.1 - 0.3, 0.72) > 100);
  CHECK(spot(p, 1.1, 0.72) < 60);
  wide.look = 1;  // the iris goes to his left
  CHECK(spot(posed(wide), 1.1 - 0.2, 0.72) > 100);
  wide.look = 0, wide.lid[0] = 0.4, wide.lid[1] = -0.3;
  CHECK(shown(posed(wide)) == 0);
}

TEST(a_glance_and_a_wink_are_told) {
  // Each way is a picture of its own, and a small turn leaves the paint alone.
  gf::Expression e;
  e.look = 0.2;
  CHECK(shown(posed(e)) == 0);
  e.look = 1;
  const Posed left = posed(e);
  e.look = -1;
  const Posed right = posed(e);
  CHECK(shown(left) > 100 && shown(right) == shown(left));
  // A wink: his left eye's lashes, and a ball in the right one alone; both shut, lashes alone.
  gf::Expression wink, sleep;
  wink.lid[0] = sleep.lid[0] = sleep.lid[1] = 1;
  const Posed winks = posed(wink), sleeps = posed(sleep);
  CHECK(shown(sleeps) > 0 && shown(winks) > shown(sleeps) && shown(winks) < shown(left));
  // The cheek goes up over the winking eye.
  const gf::Face& f = face();
  size_t corner = 0;
  double best = 1e9;
  for (size_t c = 0; c < f.rest.at.size(); c++) {
    Vec3 under = head().marks.eye[0];
    under.y -= 1.2 * f.marks.eye_high * f.unit;
    const double d = apart(at(rest().at, c), under);
    if (d < best) best = d, corner = c;
  }
  CHECK(at(winks.at, corner).y > at(sleeps.at, corner).y + 0.01);
}

TEST(what_is_laid_over_the_paint_keeps_its_layout) {
  // A game takes the corners' order, colours and triangles once.
  const gf::Patch& r = rest().patch;
  CHECK(!r.inside.empty());
  for (const gf::Named& n : gf::expressions()) {
    const Posed p = posed(n.full);
    CHECK(p.patch.inside.size() == r.inside.size());
    CHECK(p.patch.inside_rgb == r.inside_rgb && p.patch.inside_indices == r.inside_indices);
  }
}

TEST(what_is_worn_is_carried_whole) {
  const gf::Face& f = face();
  CHECK(f.pieces.size() == 1);
  const Posed p = posed(all_the_way("grin"));
  std::vector<size_t> pipe;
  for (size_t c = 0; c < f.rest.at.size(); c++)
    if (f.rest.at[c].of[0] >= head().pipe) pipe.push_back(c);
  CHECK(pipe.size() >= 8);
  double moved = 0, bent = 0;
  for (const size_t a : pipe) {
    moved = std::max(moved, apart(at(rest().at, a), at(p.at, a)));
    for (const size_t b : pipe)
      bent = std::max(bent, std::fabs(apart(at(rest().at, a), at(rest().at, b)) -
                                      apart(at(p.at, a), at(p.at, b))));
  }
  CHECK_MSG(bent < 1e-3, "the pipe bends by " + std::to_string(bent));
  CHECK_MSG(moved > 0.05, "the pipe did not go with the mouth");
}

TEST(any_frame_carries_the_face_alike) {
  const Posed a = posed(all_the_way("angry")), b = posed(all_the_way("angry"), true);
  for (size_t i = 7; i < a.patch.at.size(); i += 97)
    for (size_t k = i % 89; k < a.patch.at.size(); k += 211)
      CHECK(std::fabs(apart(at(a.at, i), at(a.at, k)) - apart(at(b.at, i), at(b.at, k))) < 2e-3);
  for (size_t i = 0; i < a.inside.size() / 3; i += 13)
    CHECK(std::fabs(apart(at(a.inside, i), at(a.at, 40)) - apart(at(b.inside, i), at(b.at, 40))) <
          2e-3);
}

TEST(expressions_add_and_are_held) {
  const auto e = gf::held(gf::add(all_the_way("smile"), all_the_way("grin")));
  CHECK(e.corner[0] == 1 && e.wide == 1);
  CHECK(gf::still({}) && !gf::still(e) && gf::expression("bored") == nullptr);
  CHECK(gf::still(gf::add(e, e, -1)));
}

TEST(marks_that_cannot_be_are_refused) {
  std::vector<gf::FrontMarks> front;
  std::string error;
  CHECK(!gf::read_marks("# heads\nface a eyes 1 2 3 mouth 1 1 1 1 chin 0 0\n", front, error));
  CHECK_MSG(error == "marks:2: eyes takes 4 numbers", error);
  CHECK(!gf::read_marks("face a eyes 1 1 -1 1 nose 3\n", front, error));
  CHECK(error.find("\"nose\" stands where") != std::string::npos);
  CHECK(!gf::read_marks("face a eyes 1 1 -1 1\n", front, error));
  CHECK(error.find("needs eyes, mouth and chin") != std::string::npos);
  CHECK(front.empty());
  CHECK(gf::read_marks("face a eyes 1.1 9 -1.1 9 mouth 1 -1 -1 -1 chin 0 -3 shut\n", front, error));
  gf::Marks m;
  CHECK(!front[0].rest.opens && !gf::lay_marks(head().skin(), {}, front[0], m, error));
  CHECK(error.find("his left eye is beside the model") != std::string::npos);
  gf::Face f;
  m = head().marks;
  m.eye[1] = m.eye[0];
  CHECK(!gf::make_face(head().skin(), m, f, error) && !error.empty());
  const std::vector<uint32_t> bad{0, 1, 99999};
  CHECK(!gf::make_face({head().positions, head().uv, bad}, head().marks, f, error));
}
