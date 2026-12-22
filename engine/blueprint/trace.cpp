// The trace's merging, border following, fitting and filling (trace.hpp).
//
// ge:summary Greedy region merging by a heap, crack following, tube-bound straightening, scanlines
// ge:keywords trace region-merging heap crack-following corner-detection straighten scanline-fill
// ge:keywords blueprint
// ge:skill textures
// ge:test tests/blueprint_grow_test.cpp
#include "blueprint/trace.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <queue>
#include <unordered_map>

#include "core/parallel.hpp"

namespace ge::blueprint {
namespace {

size_t n_of(int i) { return static_cast<size_t>(i); }

struct Node {
  Lab sum;
  float area = 1;
  int parent = -1, stamp = 0;
  std::map<int, float> beside;  // neighbour -> shared border length
};

struct Merge {
  float cost;
  int a, b, stamp_a, stamp_b;
  bool operator<(const Merge& o) const {
    if (cost != o.cost) return cost > o.cost;
    if (a != o.a) return a > o.a;
    return b > o.b;
  }
};

float merge_cost(const Node& a, const Node& b, float length) {
  const Lab d = a.sum * (1.0f / a.area) - b.sum * (1.0f / b.area);
  return a.area * b.area / (a.area + b.area) * dot(d, d) / length;
}

}  // namespace

Shapes merge_regions(const LabPlanes& p, float weight, float least) {
  Shapes s;
  s.w = p.l.w;
  s.h = p.l.h;
  const int n = s.w * s.h;
  std::vector<Node> node(n_of(n));
  for (int y = 0; y < s.h; ++y)
    for (int x = 0; x < s.w; ++x) {
      const int i = y * s.w + x;
      node[n_of(i)].sum = p.get(n_of(i));
      const int right = y * s.w + wrap(x + 1, s.w), down = wrap(y + 1, s.h) * s.w + x;
      for (int j : {right, down})
        if (j != i) {
          node[n_of(i)].beside[j] += 1.0f;
          node[n_of(j)].beside[i] += 1.0f;
        }
    }
  std::priority_queue<Merge> heap;
  const auto offer = [&](int a, int b, float length) {
    if (a > b) std::swap(a, b);
    const float c = merge_cost(node[n_of(a)], node[n_of(b)], length);
    if (c < weight) heap.push({c, a, b, node[n_of(a)].stamp, node[n_of(b)].stamp});
  };
  for (int i = 0; i < n; ++i)
    for (const auto& [j, length] : node[n_of(i)].beside)
      if (i < j) offer(i, j, length);
  // `gone` becomes part of `kept`.
  const auto join = [&](int kept, int gone) {
    Node &big = node[n_of(kept)], &small = node[n_of(gone)];
    big.sum = big.sum + small.sum;
    big.area += small.area;
    big.stamp++;
    small.parent = kept;
    big.beside.erase(gone);
    for (const auto& [j, length] : small.beside) {
      if (j == kept) continue;
      big.beside[j] += length;
      node[n_of(j)].beside.erase(gone);
      node[n_of(j)].beside[kept] = big.beside[j];
    }
    small.beside.clear();
  };
  while (!heap.empty()) {
    const Merge m = heap.top();
    heap.pop();
    const Node &a = node[n_of(m.a)], &b = node[n_of(m.b)];
    if (a.parent >= 0 || b.parent >= 0 || a.stamp != m.stamp_a || b.stamp != m.stamp_b) continue;
    const bool first = a.beside.size() >= b.beside.size();
    const int kept = first ? m.a : m.b;
    join(kept, first ? m.b : m.a);
    for (const auto& [j, length] : node[n_of(kept)].beside) offer(kept, j, length);
  }
  // What is too small to be a shape goes to the neighbour nearest it in colour: it is grain.
  for (bool again = true; again;) {
    again = false;
    for (int i = 0; i < n; ++i) {
      Node& a = node[n_of(i)];
      if (a.parent >= 0 || a.area >= least || a.beside.empty()) continue;
      int to = -1;
      float best = 0;
      for (const auto& [j, length] : a.beside) {
        const Lab d = a.sum * (1.0f / a.area) - node[n_of(j)].sum * (1.0f / node[n_of(j)].area);
        const float c = dot(d, d) / length;
        if (to < 0 || c < best) best = c, to = j;
      }
      join(to, i);
      again = true;
    }
  }
  std::vector<int> name(n_of(n), -1);
  s.label.resize(n_of(n));
  for (int i = 0; i < n; ++i) {
    int r = i;
    while (node[n_of(r)].parent >= 0) r = node[n_of(r)].parent;
    if (name[n_of(r)] < 0) {
      name[n_of(r)] = static_cast<int>(s.regions.size());
      s.regions.push_back({node[n_of(r)].sum * (1.0f / node[n_of(r)].area), node[n_of(r)].area});
    }
    s.label[n_of(i)] = name[n_of(r)];
  }
  return s;
}

namespace {

// The cracks: directed unit steps between texel corners with the region on each side. Direction
// 0 +x, 1 +y, 2 -x, 3 -y. A step's left is the texel on its left hand walking it (y down).
constexpr int kDx[4] = {1, 0, -1, 0}, kDy[4] = {0, 1, 0, -1};

struct Walker {
  const Shapes& s;
  const LabPlanes& p;
  int texel(int x, int y) const { return wrap(y, s.h) * s.w + wrap(x, s.w); }
  int label(int x, int y) const { return s.label[n_of(texel(x, y))]; }
  // The texels beside the step from corner (x, y) in direction d.
  void sides(int x, int y, int d, int& lx, int& ly, int& rx, int& ry) const {
    switch (d) {
      case 0:
        lx = x, ly = y - 1, rx = x, ry = y;
        break;
      case 1:
        lx = x, ly = y, rx = x - 1, ry = y;
        break;
      case 2:
        lx = x - 1, ly = y, rx = x - 1, ry = y - 1;
        break;
      default:
        lx = x - 1, ly = y - 1, rx = x, ry = y - 1;
        break;
    }
  }
  bool crack(int x, int y, int d) const {
    int lx, ly, rx, ry;
    sides(x, y, d, lx, ly, rx, ry);
    return label(lx, ly) != label(rx, ry);
  }
  int degree(int x, int y) const {
    int n = 0;
    for (int d = 0; d < 4; ++d) n += crack(x, y, d);
    return n;
  }
  // How a border arriving at (x, y) in direction d goes on, or -1 where it ends at a junction.
  int next(int x, int y, int d) const {
    const int n = degree(x, y);
    if (n == 2) {
      for (int e = 0; e < 4; ++e)
        if (e != (d + 2) % 4 && crack(x, y, e)) return e;
      return -1;
    }
    if (n != 4) return -1;
    // Four borders meet: two texels of like colour touching by a corner are one shape, and the
    // border bends round the other two.
    const Lab tl = p.get(n_of(texel(x - 1, y - 1))), tr = p.get(n_of(texel(x, y - 1))),
              bl = p.get(n_of(texel(x - 1, y))), br = p.get(n_of(texel(x, y)));
    const float fall = dot(tl - br, tl - br), rise = dot(tr - bl, tr - bl);
    if (std::max(fall, rise) < 1e-5f) return -1;
    const bool joined_fall = fall < rise;  // top-left with bottom-right
    if (std::min(fall, rise) > 0.5f * std::max(fall, rise)) return -1;
    // Joined top-left to bottom-right, the border goes round the top-right (up <-> right) and
    // round the bottom-left (down <-> left); joined the other way, up <-> left, down <-> right.
    const int from = (d + 2) % 4;
    if (joined_fall) return from == 3 ? 0 : from == 0 ? 3 : from == 1 ? 2 : 1;
    return from == 3 ? 2 : from == 2 ? 3 : from == 1 ? 0 : 1;
  }
};

float along(Lab c, Lab a, Lab b) {
  const Lab d = b - a;
  const float k = dot(d, d);
  return k < 1e-8f ? 0.0f : clamp01(dot(c - a, d) / k);
}

// The least-squares line through q[from..to]: a point on it, its unit direction, the worst miss.
struct Fit {
  Point at, dir;
  float miss = 0;
};
Fit fit_line(const std::vector<Point>& q, int from, int to) {
  float mx = 0, my = 0;
  const float n = static_cast<float>(to - from + 1);
  for (int i = from; i <= to; ++i) mx += q[n_of(i)].x, my += q[n_of(i)].y;
  mx /= n, my /= n;
  float xx = 0, xy = 0, yy = 0;
  for (int i = from; i <= to; ++i) {
    const float x = q[n_of(i)].x - mx, y = q[n_of(i)].y - my;
    xx += x * x, xy += x * y, yy += y * y;
  }
  // The main axis of the 2 x 2 spread, by its half-angle without a trigonometric call.
  const float d = xx - yy, r = std::sqrt(d * d + 4 * xy * xy);
  float cx = std::sqrt(std::max(0.0f, 0.5f * (1 + (r > 0 ? d / r : 1))));
  float cy = std::sqrt(std::max(0.0f, 0.5f * (1 - (r > 0 ? d / r : 1))));
  if (xy < 0) cy = -cy;
  const float sx = q[n_of(to)].x - q[n_of(from)].x, sy = q[n_of(to)].y - q[n_of(from)].y;
  if (cx * sx + cy * sy < 0) cx = -cx, cy = -cy;
  Fit f{{mx, my}, {cx, cy}, 0};
  for (int i = from; i <= to; ++i)
    f.miss = std::max(f.miss, std::fabs((q[n_of(i)].x - mx) * cy - (q[n_of(i)].y - my) * cx));
  return f;
}

void fit_border(Border& b) {
  const int n = static_cast<int>(b.points.size());
  b.corner.assign(n_of(n), 0);
  if (n < 4) return;
  // Corners: two arms, each straight on its own, that meet at an angle. The strongest first,
  // one an arm's length.
  constexpr int kArm = 4;
  std::vector<Point> open = b.points;
  if (b.closed) {
    // Unroll a loop so an arm may cross its start.
    const Point first = b.points.front(), last = b.points.back();
    const int extra = std::min(kArm, n - 1);
    std::vector<Point> r;
    // A loop's points close on themselves; a border that leaves the tile and comes back at the
    // other side closes a tile further on, and its unrolled ends are left open.
    const bool loops = std::fabs(first.x - last.x) < 2.0f && std::fabs(first.y - last.y) < 2.0f;
    if (loops) {
      for (int i = n - extra; i < n; ++i) r.push_back(b.points[n_of(i)]);
      r.insert(r.end(), b.points.begin(), b.points.end());
      for (int i = 0; i < extra; ++i) r.push_back(b.points[n_of(i)]);
      open.swap(r);
    }
  }
  const int pad = (static_cast<int>(open.size()) - n) / 2, m = static_cast<int>(open.size());
  std::vector<float> turn(n_of(n), 0.0f);
  std::vector<Point> meet(n_of(n));
  for (int i = 0; i < n; ++i) {
    const int c = i + pad, from = c - kArm + 1, to = c + kArm;
    if (from < 0 || to >= m) continue;
    const Fit a = fit_line(open, from, c), z = fit_line(open, c + 1, to);
    if (a.miss > 0.30f || z.miss > 0.30f) continue;
    const float cosine = a.dir.x * z.dir.x + a.dir.y * z.dir.y;
    if (cosine > 0.58f) continue;  // a small ring's arms meet at up to 50 degrees
    const float cross = a.dir.x * z.dir.y - a.dir.y * z.dir.x;
    if (std::fabs(cross) < 0.2f) continue;
    const float t = ((z.at.x - a.at.x) * z.dir.y - (z.at.y - a.at.y) * z.dir.x) / cross;
    const Point k{a.at.x + a.dir.x * t, a.at.y + a.dir.y * t};
    const float mx = 0.5f * (open[n_of(c)].x + open[n_of(c + 1)].x),
                my = 0.5f * (open[n_of(c)].y + open[n_of(c + 1)].y);
    if ((k.x - mx) * (k.x - mx) + (k.y - my) * (k.y - my) > 1.2f) continue;
    turn[n_of(i)] = (1.0f - cosine) * (1.0f - a.miss - z.miss);
    meet[n_of(i)] = k;
  }
  std::vector<uint8_t> after(n_of(n), 0);  // a corner between point i and i + 1
  for (int i = 0; i < n; ++i) {
    if (turn[n_of(i)] <= 0) continue;
    bool best = true;
    for (int j = -2; j <= 2 && best; ++j) {
      const int o = b.closed ? wrap(i + j, n) : i + j;
      if (o < 0 || o >= n || o == i) continue;
      best = turn[n_of(o)] < turn[n_of(i)] || (turn[n_of(o)] == turn[n_of(i)] && o > i);
    }
    if (best) after[n_of(i)] = 1;
  }
  std::vector<Point> q;
  std::vector<uint8_t> hard;
  for (int i = 0; i < n; ++i) {
    q.push_back(b.points[n_of(i)]);
    hard.push_back(0);
    if (after[n_of(i)]) {
      q.push_back(meet[n_of(i)]);
      hard.push_back(1);
    }
  }
  b.points.swap(q);
  b.corner.swap(hard);
}

// A border in the straightening: its points where the texels put them, and the junctions at its
// ends (corner indices, -1 for a closed one).
struct Strand {
  std::vector<Point> home;
  int from = -1, to = -1;
  bool ring = false;
};

// Straighten every border together: each point drawn to the middle of its neighbours, over and
// over, never leaving the half texel its own step allows. Corners hold still. A junction goes
// with the two borders that run straight through it, or to the middle of all it joins.
void straighten(std::vector<Border>& borders, const std::vector<Strand>& strands, int corners) {
  constexpr float kTube = 0.45f;
  constexpr int kTaut = 40, kPasses = 88;  // pulled taut, then bent evenly
  struct Knot {
    Point move, pull[4];
    int arms = 0;
  };
  std::vector<Knot> knot(n_of(corners));
  std::vector<Point> next;
  for (int pass = 0; pass < kPasses; ++pass) {
    for (Knot& k : knot) k.arms = 0;
    for (size_t b = 0; b < borders.size(); ++b) {
      std::vector<Point>& q = borders[b].points;
      const std::vector<uint8_t>& hard = borders[b].corner;
      const Strand& t = strands[b];
      const int k = static_cast<int>(q.size());
      if (k < 3) continue;
      const auto pull = [&](int at, size_t end, size_t beside) {
        Knot& j = knot[n_of(at)];
        if (j.arms < 4)
          j.pull[j.arms++] = {q[beside].x - t.home[end].x, q[beside].y - t.home[end].y};
      };
      if (t.from >= 0) pull(t.from, 0, 1);
      if (t.to >= 0) pull(t.to, n_of(k - 1), n_of(k - 2));
      next = q;
      for (int i = 0; i < k; ++i) {
        if (hard[n_of(i)] || (!t.ring && (i == 0 || i == k - 1))) continue;
        const Point &u = q[n_of(wrap(i - 1, k))], &v = q[n_of(wrap(i + 1, k))];
        const Point& o = t.home[n_of(i)];
        Point to{0.5f * (u.x + v.x), 0.5f * (u.y + v.y)};
        // Taut alone makes a ring of straights between the texels' corners; the bend shared out
        // among the neighbours makes it round, and leaves a straight straight.
        if (pass >= kTaut && (t.ring || (i > 1 && i < k - 2)) && !hard[n_of(wrap(i - 1, k))] &&
            !hard[n_of(wrap(i + 1, k))]) {
          const Point &uu = q[n_of(wrap(i - 2, k))], &vv = q[n_of(wrap(i + 2, k))];
          to = {(4 * (u.x + v.x) - uu.x - vv.x) / 6, (4 * (u.y + v.y) - uu.y - vv.y) / 6};
        }
        float dx = mix(q[n_of(i)].x, to.x, 0.6f) - o.x, dy = mix(q[n_of(i)].y, to.y, 0.6f) - o.y;
        const float d = std::sqrt(dx * dx + dy * dy);
        if (d > kTube) dx *= kTube / d, dy *= kTube / d;
        next[n_of(i)] = {o.x + dx, o.y + dy};
      }
      q.swap(next);
    }
    for (Knot& k : knot) {
      if (k.arms < 2) continue;
      Point to;
      float best = -0.75f;
      int ba = -1, bb = -1;
      for (int i = 0; i < k.arms; ++i)
        for (int j = i + 1; j < k.arms; ++j) {
          const float ax = k.pull[i].x - k.move.x, ay = k.pull[i].y - k.move.y,
                      cx = k.pull[j].x - k.move.x, cy = k.pull[j].y - k.move.y;
          const float len = std::sqrt((ax * ax + ay * ay) * (cx * cx + cy * cy));
          const float c = len > 1e-6f ? (ax * cx + ay * cy) / len : 0.0f;
          if (c < best) best = c, ba = i, bb = j;
        }
      if (ba >= 0) {
        to = {0.5f * (k.pull[ba].x + k.pull[bb].x), 0.5f * (k.pull[ba].y + k.pull[bb].y)};
      } else {
        for (int i = 0; i < k.arms; ++i) to.x += k.pull[i].x, to.y += k.pull[i].y;
        to.x /= static_cast<float>(k.arms), to.y /= static_cast<float>(k.arms);
      }
      k.move = {mix(k.move.x, to.x, 0.5f), mix(k.move.y, to.y, 0.5f)};
      const float d = std::sqrt(k.move.x * k.move.x + k.move.y * k.move.y);
      if (d > 0.7f) k.move = {k.move.x * 0.7f / d, k.move.y * 0.7f / d};
    }
    for (size_t b = 0; b < borders.size(); ++b) {
      const Strand& t = strands[b];
      std::vector<Point>& q = borders[b].points;
      const auto put = [&](int at, Point& p, const Point& home) {
        p = {home.x + knot[n_of(at)].move.x, home.y + knot[n_of(at)].move.y};
      };
      if (t.from >= 0) put(t.from, q.front(), t.home.front());
      if (t.to >= 0) put(t.to, q.back(), t.home.back());
    }
  }
}

}  // namespace

void find_shading(Shapes& s, const LabPlanes& p) {
  const size_t n = s.regions.size();
  s.shaded.assign((n * n + 63) / 64, 0);
  struct Step {
    Lab at{0, 0, 0},
        over{0, 0, 0};  // summed over the border: across it, and a texel wider each way
    float count = 0;
  };
  std::unordered_map<size_t, Step> steps;
  for (int y = 0; y < s.h; ++y)
    for (int x = 0; x < s.w; ++x)
      for (int d = 0; d < 2; ++d) {
        const int dx = d == 0 ? 1 : 0, dy = 1 - dx;
        const auto texel = [&](int k) {
          return p.l.index(wrap(x + k * dx, s.w), wrap(y + k * dy, s.h));
        };
        const int a = s.label[texel(0)], b = s.label[texel(1)];
        if (a == b) continue;
        Lab at = p.get(texel(1)) - p.get(texel(0)), over = p.get(texel(2)) - p.get(texel(-1));
        if (a > b) at = at * -1.0f, over = over * -1.0f;
        Step& t = steps[n_of(std::min(a, b)) * n + n_of(std::max(a, b))];
        t.at = t.at + at, t.over = t.over + over, t.count += 1;
      }
  for (const auto& [pair, t] : steps) {
    const float at = std::sqrt(dot(t.at, t.at)) / t.count,
                over = std::sqrt(dot(t.over, t.over)) / t.count;
    if (at > 0.025f && at > 0.44f * over) continue;
    const size_t a = pair / n, b = pair % n;
    for (const size_t bit : {a * n + b, b * n + a}) s.shaded[bit >> 6] |= uint64_t{1} << (bit & 63);
  }
}

void trace_borders(Shapes& s, const LabPlanes& p) {
  s.borders.clear();
  std::vector<Strand> strands;
  const Walker walk{s, p};
  // One mark an undirected crack: the horizontal one right of a corner, the vertical one below.
  std::vector<uint8_t> done(n_of(2 * s.w * s.h), 0);
  const auto mark = [&](int x, int y, int d) -> uint8_t& {
    if (d == 2) --x, d = 0;
    if (d == 3) --y, d = 1;
    return done[n_of(2 * walk.texel(x, y) + d)];
  };
  const auto follow = [&](int x, int y, int d, bool closed) {
    Border b;
    b.closed = closed;
    Strand strand;
    if (!closed) strand.from = walk.texel(x, y);
    int lx, ly, rx, ry;
    walk.sides(x, y, d, lx, ly, rx, ry);
    b.left = walk.label(lx, ly);
    b.right = walk.label(rx, ry);
    if (!closed) b.points.push_back({static_cast<float>(x), static_cast<float>(y)});
    while (d >= 0 && !mark(x, y, d)) {
      mark(x, y, d) = 1;
      walk.sides(x, y, d, lx, ly, rx, ry);
      const Lab a = p.get(n_of(walk.texel(lx, ly))), c = p.get(n_of(walk.texel(rx, ry)));
      // A border texel already part way to the other side moves the border into it.
      const Lab ca = s.regions[n_of(walk.label(lx, ly))].colour,
                cc = s.regions[n_of(walk.label(rx, ry))].colour;
      const float shift = 0.5f * (along(c, cc, ca) - along(a, ca, cc));
      const float nx = static_cast<float>(rx - lx), ny = static_cast<float>(ry - ly);
      b.points.push_back({static_cast<float>(x) + 0.5f * static_cast<float>(kDx[d]) + nx * shift,
                          static_cast<float>(y) + 0.5f * static_cast<float>(kDy[d]) + ny * shift});
      x += kDx[d];
      y += kDy[d];
      d = walk.next(x, y, d);
    }
    if (!closed) b.points.push_back({static_cast<float>(x), static_cast<float>(y)});
    fit_border(b);
    if (!closed) strand.to = walk.texel(x, y);
    strand.home = b.points;
    const Point &first = b.points.front(), &last = b.points.back();
    strand.ring =
        closed && std::fabs(first.x - last.x) < 2.0f && std::fabs(first.y - last.y) < 2.0f;
    strands.push_back(std::move(strand));
    s.borders.push_back(std::move(b));
  };
  for (int y = 0; y < s.h; ++y)
    for (int x = 0; x < s.w; ++x) {
      // Junctions first: every border that ends there.
      for (int d = 0; d < 4; ++d)
        if (walk.crack(x, y, d) && !mark(x, y, d) && walk.next(x, y, (d + 2) % 4) < 0)
          follow(x, y, d, false);
    }
  for (int y = 0; y < s.h; ++y)
    for (int x = 0; x < s.w; ++x)
      for (int d = 0; d < 2; ++d)
        if (walk.crack(x, y, d) && !mark(x, y, d)) follow(x, y, d, true);
  straighten(s.borders, strands, s.w * s.h);
}

std::vector<int> fill_regions(const Shapes& s, int scale, int sub) {
  const int k = scale * sub, w = s.w * k, h = s.h * k;
  struct Cross {
    float x;
    int before, after;
  };
  std::vector<std::vector<Cross>> rows(n_of(h));
  const auto edge = [&](Point a, Point b, int left, int right) {
    // Walking down (+y) the left hand is +x, so left of the crossing lies `right`.
    int before = right, after = left;
    if (a.y > b.y) std::swap(a, b), std::swap(before, after);
    const float ya = a.y * static_cast<float>(k) - 0.5f, yb = b.y * static_cast<float>(k) - 0.5f;
    for (int r = static_cast<int>(std::ceil(ya)); static_cast<float>(r) < yb; ++r) {
      const float t = (static_cast<float>(r) - ya) / (yb - ya);
      float x = (a.x + (b.x - a.x) * t) * static_cast<float>(k) - 0.5f;
      const float fw = static_cast<float>(w);
      x -= std::floor(x / fw) * fw;
      rows[n_of(wrap(r, h))].push_back({x, before, after});
    }
  };
  for (const Border& b : s.borders) {
    for (size_t i = 1; i < b.points.size(); ++i)
      edge(b.points[i - 1], b.points[i], b.left, b.right);
    if (b.closed && b.points.size() > 1) {
      Point first = b.points.front();
      const Point last = b.points.back();
      const float fw = static_cast<float>(s.w), fh = static_cast<float>(s.h);
      first.x += fw * std::round((last.x - first.x) / fw);
      first.y += fh * std::round((last.y - first.y) / fh);
      edge(last, first, b.left, b.right);
    }
  }
  std::vector<int> out(n_of(w) * n_of(h));
  core::parallel_bands(n_of(h), [&](size_t lo, size_t hi) {
    for (size_t y = lo; y < hi; ++y) {
      std::vector<Cross>& row = rows[y];
      int* dst = &out[y * n_of(w)];
      if (row.empty()) {
        const int* src = &s.label[(y / n_of(k)) * n_of(s.w)];
        for (int x = 0; x < w; ++x) dst[x] = src[x / k];
        continue;
      }
      std::sort(row.begin(), row.end(), [](const Cross& a, const Cross& b) {
        return a.x != b.x ? a.x < b.x : a.after < b.after;
      });
      int label = row.back().after, x = 0;
      for (const Cross& c : row) {
        const int end = std::min(w, static_cast<int>(std::ceil(c.x)));
        for (; x < end; ++x) dst[x] = label;
        label = c.after;
      }
      for (; x < w; ++x) dst[x] = label;
      // Borders straightened past one another leave a row out of order: no region reaches more
      // than a texel past its own, so a label from farther off is the texel's own instead.
      const int ty = static_cast<int>(y) / k;
      for (int i = 0; i < w; ++i) {
        const int tx = i / k, l = dst[i];
        bool near = false;
        for (int j = -1; j <= 1 && !near; ++j)
          for (int m = -1; m <= 1 && !near; ++m)
            near = s.label[n_of(wrap(ty + j, s.h) * s.w + wrap(tx + m, s.w))] == l;
        if (!near) dst[i] = s.label[n_of(ty * s.w + tx)];
      }
    }
  });
  return out;
}

}  // namespace ge::blueprint
