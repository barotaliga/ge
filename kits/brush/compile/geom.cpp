// The map compiler's geometry (geom.hpp).
//
// ge:summary Defines windings cut by planes, base windings and the canonical plane pool
// ge:keywords map-compiler winding split clip plane-pool canonical snap
// ge:skill brush
// ge:test tests/brush_compile_test.cpp
#include "brush/compile/geom.hpp"

#include <cmath>
#include <cstdlib>

namespace ge::brush::mapc {

double length(const V3& a) { return std::sqrt(dot(a, a)); }

V3 normalized(const V3& a) {
  const double l = length(a);
  return l > 0 ? mul(a, 1.0 / l) : V3{0, 0, 0};
}

bool plane_of(const V3& a, const V3& b, const V3& c, PlaneD* out) {
  const V3 n = cross(sub(b, a), sub(c, a));
  const double l = length(n);
  if (!(l > 1e-9)) return false;
  out->n = mul(n, 1.0 / l);
  out->d = dot(out->n, a);
  return true;
}

Winding base_winding(const PlaneD& p) {
  // The axis the normal leans on least gives the square's first edge.
  int major = 0;
  for (int k = 1; k < 3; ++k) {
    if (std::fabs(p.n[size_t(k)]) > std::fabs(p.n[size_t(major)])) major = k;
  }
  V3 up = {0, 0, 0};
  up[major == 2 ? 0 : 2] = 1;
  // up made perpendicular to n.
  up = normalized(sub(up, mul(p.n, dot(up, p.n))));
  const V3 right = cross(up, p.n);
  const V3 o = mul(p.n, p.d);
  const V3 u = mul(up, kHuge), r = mul(right, kHuge);
  // Counter-clockwise seen from the front: right × up = n.
  return {sub(sub(o, r), u), sub(add(o, r), u), add(add(o, r), u), add(sub(o, r), u)};
}

namespace {

// How each corner of a winding stands to a plane: its distance, and in front (0), behind (1) or on
// it (2). The corners of nearly every winding fit the arrays, so a cut allocates nothing of its
// own.
class Stand {
 public:
  Stand(const Winding& w, const PlaneD& p, double eps) {
    if (w.size() > kFew) {
      many_.resize(w.size());
      many_sides_.resize(w.size());
      d = many_.data();
      side = many_sides_.data();
    }
    for (size_t i = 0; i < w.size(); ++i) {
      d[i] = dist(p, w[i]);
      side[i] = d[i] > eps ? 0 : d[i] < -eps ? 1 : 2;
      ++counts[side[i]];
    }
  }
  Stand(const Stand&) = delete;
  Stand& operator=(const Stand&) = delete;

  int counts[3] = {0, 0, 0};
  double* d = few_;
  int* side = few_sides_;

 private:
  static constexpr size_t kFew = 32;
  double few_[kFew];
  int few_sides_[kFew];
  std::vector<double> many_;
  std::vector<int> many_sides_;
};

// Where the edge from corner `i` to corner `j` crosses `p`.
V3 crossing(const Winding& w, const PlaneD& p, const Stand& s, size_t i, size_t j) {
  const V3& a = w[i];
  const double t = s.d[i] / (s.d[i] - s.d[j]);
  V3 m;
  for (size_t k = 0; k < 3; ++k) {
    // Exact on an axial plane, so whole-unit planes give whole-unit corners.
    if (p.n[k] == 1) {
      m[k] = p.d;
    } else if (p.n[k] == -1) {
      m[k] = -p.d;
    } else {
      m[k] = a[k] + t * (w[j][k] - a[k]);
    }
  }
  return m;
}

}  // namespace

void split_winding(const Winding& w, const PlaneD& p, double eps, Winding* front, Winding* back) {
  front->clear();
  back->clear();
  const size_t n = w.size();
  const Stand s(w, p, eps);
  if (s.counts[1] == 0) {
    *front = w;
    if (s.counts[0] == 0) *back = w;  // on the plane: both
    return;
  }
  if (s.counts[0] == 0) {
    *back = w;
    return;
  }
  front->reserve(n + 1);
  back->reserve(n + 1);
  for (size_t i = 0; i < n; ++i) {
    if (s.side[i] == 2) {
      front->push_back(w[i]);
      back->push_back(w[i]);
      continue;
    }
    (s.side[i] == 0 ? front : back)->push_back(w[i]);
    const size_t j = i + 1 == n ? 0 : i + 1;
    if (s.side[j] == 2 || s.side[j] == s.side[i]) continue;
    const V3 m = crossing(w, p, s, i, j);
    front->push_back(m);
    back->push_back(m);
  }
}

bool clip_in_place(Winding* w, const PlaneD& p, double eps, Winding* spare) {
  const size_t n = w->size();
  const Stand s(*w, p, eps);
  if (s.counts[0] == 0) return n > 0;  // all of it behind, or on the plane
  spare->clear();
  if (s.counts[1] > 0) {
    for (size_t i = 0; i < n; ++i) {
      if (s.side[i] != 0) spare->push_back((*w)[i]);
      if (s.side[i] == 2) continue;
      const size_t j = i + 1 == n ? 0 : i + 1;
      if (s.side[j] == 2 || s.side[j] == s.side[i]) continue;
      spare->push_back(crossing(*w, p, s, i, j));
    }
  }
  w->swap(*spare);
  return !w->empty();
}

Winding clip_behind(const Winding& w, const PlaneD& p, double eps) {
  // A winding lying on the plane is kept (the caller asked what is not in front).
  Winding kept = w, spare;
  clip_in_place(&kept, p, eps, &spare);
  return kept;
}

Winding reversed(const Winding& w) { return Winding(w.rbegin(), w.rend()); }

double area(const Winding& w) {
  if (w.size() < 3) return 0;
  V3 s = {0, 0, 0};
  for (size_t i = 1; i + 1 < w.size(); ++i) s = add(s, cross(sub(w[i], w[0]), sub(w[i + 1], w[0])));
  return 0.5 * length(s);
}

V3 centre(const Winding& w) {
  V3 c = {0, 0, 0};
  for (const V3& p : w) c = add(c, p);
  return w.empty() ? c : mul(c, 1.0 / double(w.size()));
}

bool tiny(const Winding& w) {
  if (w.size() < 3) return true;
  // Fewer than three edges longer than a fifth of a unit.
  int edges = 0;
  for (size_t i = 0; i < w.size(); ++i) {
    const V3& next = w[i + 1 == w.size() ? 0 : i + 1];
    if (length(sub(next, w[i])) > 0.2 && ++edges == 3) return false;
  }
  return true;
}

bool nearly_parallel(const V3& a, const V3& b) { return std::fabs(dot(a, b)) > 0.99; }

void split_face(const Winding& w, const PlaneD& into, const PlaneD& p, double eps, Winding* front,
                Winding* back) {
  if (!nearly_parallel(into.n, p.n)) {
    split_winding(w, p, eps, front, back);
    return;
  }
  split_winding(w, p, 0, front, back);
  bool on_it = true;
  for (const V3& c : w) on_it = on_it && dist(p, c) == 0;
  const bool ahead = dot(into.n, p.n) > 0;  // what the face bounds goes on in front of `p`
  const bool no_front = on_it ? ahead : tiny(*front), no_back = on_it ? !ahead : tiny(*back);
  if (no_front == no_back) return;
  *(no_front ? back : front) = w;  // whole, with what was too thin to stand on its own
  (no_front ? front : back)->clear();
}

void bounds_add(const Winding& w, V3* lo, V3* hi) {
  for (const V3& p : w) {
    for (size_t k = 0; k < 3; ++k) {
      if (p[k] < (*lo)[k]) (*lo)[k] = p[k];
      if (p[k] > (*hi)[k]) (*hi)[k] = p[k];
    }
  }
}

PlaneD canonical_plane(PlaneD p, bool* flipped) {
  for (size_t k = 0; k < 3; ++k) {
    if (std::fabs(p.n[k]) > 1 - 1e-6) {
      const double s = p.n[k] > 0 ? 1 : -1;
      p.n = {0, 0, 0};
      p.n[k] = s;
      break;
    }
  }
  const double r = std::nearbyint(p.d);
  if (std::fabs(p.d - r) < 0.01) p.d = r;
  if (p.d == 0) p.d = 0;  // no negative zero
  // Canonical: the largest component positive (an axial plane faces +axis).
  size_t major = 0;
  for (size_t k = 1; k < 3; ++k) {
    if (std::fabs(p.n[k]) > std::fabs(p.n[major])) major = k;
  }
  *flipped = p.n[major] < 0;
  if (*flipped) p = flip(p);
  for (double& c : p.n) {
    if (c == 0) c = 0;
  }
  if (p.d == 0) p.d = 0;
  return p;
}

int Planes::find(PlaneD p) {
  bool flipped = false;
  p = canonical_plane(p, &flipped);
  const auto key = int64_t(std::floor(p.d));
  for (int64_t k = key - 1; k <= key + 1; ++k) {
    const auto it = by_d_.find(k);
    if (it == by_d_.end()) continue;
    for (int i : it->second) {
      const PlaneD& q = planes_[size_t(i)];
      if (std::fabs(q.d - p.d) < 0.01 && std::fabs(q.n[0] - p.n[0]) < 1e-6 &&
          std::fabs(q.n[1] - p.n[1]) < 1e-6 && std::fabs(q.n[2] - p.n[2]) < 1e-6) {
        return i * 2 + (flipped ? 1 : 0);
      }
    }
  }
  const int index = int(planes_.size());
  planes_.push_back(p);
  by_d_[key].push_back(index);
  return index * 2 + (flipped ? 1 : 0);
}

int Planes::type(int index) const {
  const PlaneD& p = planes_[size_t(index)];
  for (int k = 0; k < 3; ++k) {
    if (p.n[size_t(k)] == 1) return k;
  }
  int major = 0;
  for (int k = 1; k < 3; ++k) {
    if (std::fabs(p.n[size_t(k)]) > std::fabs(p.n[size_t(major)])) major = k;
  }
  return 3 + major;
}

bool merge_convex(const Winding& a, const Winding& b, const V3& n, Winding* out) {
  const size_t na = a.size(), nb = b.size();
  const auto same = [](const V3& x, const V3& y) {
    return std::fabs(x[0] - y[0]) < 0.01 && std::fabs(x[1] - y[1]) < 0.01 &&
           std::fabs(x[2] - y[2]) < 0.01;
  };
  for (size_t i = 0; i < na; ++i) {
    const V3& a0 = a[i];
    const V3& a1 = a[(i + 1) % na];
    for (size_t j = 0; j < nb; ++j) {
      if (!same(b[j], a1) || !same(b[(j + 1) % nb], a0)) continue;
      // a from a1 round to a0, then b from a0 (b[j+1]) round to a1 (b[j]), less the shared ends.
      Winding m;
      for (size_t k = 1; k <= na; ++k) m.push_back(a[(i + k) % na]);  // a1 .. a0
      for (size_t k = 2; k < nb; ++k) m.push_back(b[(j + k) % nb]);   // past a0 .. before a1
      // Convex and with no corner in a straight line kept.
      Winding c;
      const size_t nm = m.size();
      for (size_t k = 0; k < nm; ++k) {
        const V3& p0 = m[(k + nm - 1) % nm];
        const V3& p1 = m[k];
        const V3& p2 = m[(k + 1) % nm];
        const double turn = dot(cross(sub(p1, p0), sub(p2, p1)), n);
        const double l = length(sub(p1, p0)) * length(sub(p2, p1));
        if (turn < -1e-6 * l) return false;
        if (turn > 1e-6 * l) c.push_back(p1);
      }
      if (c.size() < 3) return false;
      *out = std::move(c);
      return true;
    }
  }
  return false;
}

}  // namespace ge::brush::mapc
