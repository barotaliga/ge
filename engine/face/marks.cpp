// The marks' line read, and each place dropped onto the model from in front (face/marks.hpp).
//
// ge:summary read_marks, lay_marks: the text line parsed, the nearest triangle under each place
// ge:keywords face marks read_marks lay_marks parse pick ray
// ge:skill movie
// ge:test tests/face_test.cpp
#include "face/marks.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <span>

#include "core/libm/libm.hpp"
#include "core/math.hpp"

namespace ge::face {
namespace {

double along(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

struct Line {
  std::vector<std::string_view> w;
  size_t i = 0;
  std::string wrong;

  explicit Line(std::string_view text) {
    text = text.substr(0, text.find('#'));
    while (true) {
      const size_t from = text.find_first_not_of(" \t\r");
      if (from == text.npos) break;
      text.remove_prefix(from);
      const size_t to = std::min(text.find_first_of(" \t\r"), text.size());
      w.push_back(text.substr(0, to));
      text.remove_prefix(to);
    }
  }
  bool done() const { return i >= w.size() || !wrong.empty(); }
  void numbers(const char* what, std::span<double> out) {
    for (double& v : out) {
      if (i >= w.size() || !read_number(w[i], v)) {
        wrong = std::string(what) + " takes " + std::to_string(out.size()) +
                (out.size() > 1 ? " numbers" : " number");
        return;
      }
      i++;
    }
  }
};

}  // namespace

// By strtod: Apple's library has no from_chars for a double.
bool read_number(std::string_view word, double& out) {
  const std::string text(word);
  char* stop = nullptr;
  const double v = std::strtod(text.c_str(), &stop);
  if (text.empty() || *stop != 0 || !std::isfinite(v)) return false;
  out = v;
  return true;
}

bool read_marks(std::string_view text, std::vector<FrontMarks>& out, std::string& error) {
  for (int number = 1; !text.empty(); number++) {
    const size_t end = std::min(text.find('\n'), text.size());
    Line l(text.substr(0, end));
    text.remove_prefix(std::min(end + 1, text.size()));
    if (l.done()) continue;
    FrontMarks m;
    bool eyes = false, mouth = false, chin = false;
    if (l.w[0] != "face" || l.w.size() < 2)
      l.wrong = "a line is `face <name> eyes ... mouth ... chin ...`";
    else
      m.name = l.w[1], l.i = 2;
    while (!l.done()) {
      const std::string_view word = l.w[l.i++];
      if (word == "eyes")
        l.numbers("eyes", {&m.eye[0][0], 4}), eyes = true;
      else if (word == "mouth")
        l.numbers("mouth", {&m.mouth[0][0], 4}), mouth = true;
      else if (word == "chin")
        l.numbers("chin", m.chin), chin = true;
      else if (word == "eye") {
        double v[2] = {0, 0};
        l.numbers("eye", v);
        m.rest.eye_wide = v[0], m.rest.eye_high = v[1];
      } else if (word == "brow")
        l.numbers("brow", {&m.rest.brow, 1});
      else if (word == "lip")
        l.numbers("lip", {&m.rest.lip, 1});
      else if (word == "turned")
        l.numbers("turned", {&m.turned, 1});
      else if (word == "shut")
        m.rest.opens = false;
      else
        l.wrong = "\"" + std::string(word) +
                  "\" stands where eyes, mouth, chin, eye, brow, lip, turned or shut may";
    }
    if (l.wrong.empty() && !(eyes && mouth && chin)) l.wrong = "it needs eyes, mouth and chin";
    if (!l.wrong.empty()) {
      error = "marks:" + std::to_string(number) + ": " + l.wrong;
      return false;
    }
    out.push_back(std::move(m));
  }
  return true;
}

bool lay_marks(const Skin& skin, const Stance& s, const FrontMarks& front, Marks& out,
               std::string& error) {
  const double turn = front.turned * core::kPi / 180;
  const double c = core::libm::cos(turn), n = core::libm::sin(turn);
  const auto mix = [](const Vec3& a, double x, const Vec3& b, double y) {
    return Vec3{a.x * x + b.x * y, a.y * x + b.y * y, a.z * x + b.z * y};
  };
  const Vec3 left = mix(s.left, c, s.out, -n), face = mix(s.out, c, s.left, n);
  const auto corner = [&](uint32_t v) {
    const Vec3 p{skin.positions[size_t{v} * 3], skin.positions[size_t{v} * 3 + 1],
                 skin.positions[size_t{v} * 3 + 2]};
    return Vec3{along(p, left), along(p, s.up), along(p, face)};
  };
  const auto lay = [&](const double at[2], const char* what, Vec3& to) {
    double best = -1e300;
    for (size_t t = 0; t + 2 < skin.indices.size(); t += 3) {
      const Vec3 p = corner(skin.indices[t]), q = corner(skin.indices[t + 1]),
                 r = corner(skin.indices[t + 2]);
      const double area = (q.x - p.x) * (r.y - p.y) - (r.x - p.x) * (q.y - p.y);
      if (std::fabs(area) < 1e-12) continue;
      const double u = ((at[0] - p.x) * (r.y - p.y) - (r.x - p.x) * (at[1] - p.y)) / area;
      const double v = ((q.x - p.x) * (at[1] - p.y) - (at[0] - p.x) * (q.y - p.y)) / area;
      if (u < -1e-9 || v < -1e-9 || u + v > 1 + 1e-9) continue;
      best = std::max(best, p.z + u * (q.z - p.z) + v * (r.z - p.z));
    }
    if (best < -1e299) {
      if (error.empty())
        error = "the face \"" + front.name + "\": " + what +
                " is beside the model; next: read the marks off its front view again";
      return;
    }
    to = mix(mix(left, at[0], s.up, at[1]), 1, face, best);
  };
  error.clear();
  out = front.rest;
  lay(front.eye[0], "his left eye", out.eye[0]), lay(front.eye[1], "his right eye", out.eye[1]);
  lay(front.mouth[0], "the mouth's left corner", out.mouth[0]);
  lay(front.mouth[1], "the mouth's right corner", out.mouth[1]);
  lay(front.chin, "the chin", out.chin);
  return error.empty();
}

}  // namespace ge::face
