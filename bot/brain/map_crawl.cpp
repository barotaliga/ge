// THE CRAWLWAYS (map_nav.hpp `add_crawlways`): the ways under a roof too low to stand, for a game
// that ducks: searched cell by cell over the world's brushes from where a node steps in, kept as a
// scripted link between the places the graph does not already join.
//
// ge:summary The map nav's crawlways: ways under a low roof, searched ducked and linked
// ge:keywords map_crawl add_crawlways crawl_path crawl_trace duck crouch low-roof script-link
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_team_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "bot/brain/map_nav.hpp"
#include "shooter/trace.hpp"
#include "shooter/world.hpp"

namespace ge::shooterbots {

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

namespace {

// (`add_crawlways`) A ducked box swept through the world's brushes.
constexpr sh::Vec3f kDuckMins{-16, -16, -24}, kDuckMaxs{16, 16, 4};
constexpr float kCrawlCell = 16;    // the crawl's grid, units
constexpr int kCrawlCells = 1500;   // cells one crawl visits at most
constexpr float kCrawlDrop = 224;   // a fall out of its end that costs him next to nothing, units
constexpr float kCrawlSpeed = 100;  // ducked, units/s (the move's own crawl, less a little)

}  // namespace

sh::HullTrace crawl_trace(const sh::MoveWorld& w, sh::Vec3f a, sh::Vec3f b, sh::Vec3f mn,
                          sh::Vec3f mx) {
  sh::HullTrace best = sh::solid_box_trace(w.solids[0], a, mn, mx, b);
  const sh::Vec3f lo{std::min(a.x, b.x) + mn.x - 1, std::min(a.y, b.y) + mn.y - 1,
                     std::min(a.z, b.z) + mn.z - 1};
  const sh::Vec3f hi{std::max(a.x, b.x) + mx.x + 1, std::max(a.y, b.y) + mx.y + 1,
                     std::max(a.z, b.z) + mx.z + 1};
  for (int i = 1; i < w.count; i++) {
    const sh::Solid& so = w.solids[i];
    if (so.kind != sh::SolidKind::brushes) continue;
    const sh::Vec3f smin = so.origin + so.mins, smax = so.origin + so.maxs;
    if (smin.x > hi.x || smin.y > hi.y || smin.z > hi.z || smax.x < lo.x || smax.y < lo.y ||
        smax.z < lo.z)
      continue;
    const sh::HullTrace tr = sh::solid_box_trace(so, a, mn, mx, b);
    const bool started = best.startsolid || tr.startsolid;
    const bool all = best.allsolid || tr.allsolid;
    if (tr.fraction < best.fraction) best = tr;
    best.startsolid = started;
    best.allsolid = all;
  }
  return best;
}

namespace {

// A crawl's step from `o` to the cell at (x, y): up a step, across ducked, down onto a floor, a
// fall away too where the duct ends high in a wall (ware1's, a flap over the hall with the cubes).
bool crawl_step(const sh::MoveWorld& w, sh::Vec3f o, float x, float y, sh::Vec3f& to) {
  o.z += 0.25f;  // off the floor it stands on (a box touching a brush starts in it)
  // Straight across first (a roof that slopes down takes no step up), then up a step and across.
  for (const float rise : {0.0f, 18.0f}) {
    sh::Vec3f u = o;
    if (rise > 0) {
      const sh::HullTrace up = crawl_trace(w, o, {o.x, o.y, o.z + rise}, kDuckMins, kDuckMaxs);
      if (up.startsolid) return false;
      u = up.endpos;
      if (up.fraction < 1) u.z = std::max(o.z, u.z - 0.25f);  // off the roof it rose to
    }
    const sh::HullTrace across = crawl_trace(w, u, {x, y, u.z}, kDuckMins, kDuckMaxs);
    if (across.startsolid || across.fraction < 1) continue;
    const sh::HullTrace down =
        crawl_trace(w, across.endpos, {x, y, u.z - kCrawlDrop}, kDuckMins, kDuckMaxs);
    if (down.startsolid || down.fraction >= 1 || down.plane.normal.z < 0.7f) continue;
    to = down.endpos;
    return true;
  }
  return false;
}

bool stands_at(const sh::MoveWorld& w, sh::Vec3f p) {
  p.z += 0.25f;
  return !crawl_trace(w, p, p, sh::kPlayerMins, sh::kPlayerMaxs).startsolid;
}

// The part of `g` each node belongs to: the nodes that reach each other both ways share a number.
std::vector<int32_t> parts_of(const sb::NavGraph& g) {
  struct Visit {
    int32_t node, next;
  };
  const size_t n = g.nodes.size();
  std::vector<int32_t> part(n, -1), seen(n, -1), low(n, 0), open;
  std::vector<Visit> path;
  int32_t count = 0, parts = 0;
  const auto enter = [&](int32_t a) {
    seen[static_cast<size_t>(a)] = low[static_cast<size_t>(a)] = count++;
    open.push_back(a);
    path.push_back({a, 0});
  };
  for (size_t start = 0; start < n; start++) {
    if (seen[start] >= 0) continue;
    enter(static_cast<int32_t>(start));
    while (!path.empty()) {
      const int32_t a = path.back().node;
      const auto ai = static_cast<size_t>(a);
      const sb::NavNode& node = g.nodes[ai];
      if (path.back().next < node.links) {
        const int32_t way = node.first_link + path.back().next++;
        const int32_t to = g.links[static_cast<size_t>(way)].to;
        const auto ti = static_cast<size_t>(to);
        if (seen[ti] < 0)
          enter(to);
        else if (part[ti] < 0)
          low[ai] = std::min(low[ai], seen[ti]);
        continue;
      }
      path.pop_back();
      if (!path.empty()) {
        int32_t& up = low[static_cast<size_t>(path.back().node)];
        up = std::min(up, low[ai]);
      }
      if (low[ai] != seen[ai]) continue;
      for (int32_t b = -1; b != a;) {
        b = open.back();
        open.pop_back();
        part[static_cast<size_t>(b)] = parts;
      }
      parts++;
    }
  }
  return part;
}

}  // namespace

std::vector<sh::Vec3f> crawl_path(const MapCrawl& cr, int a, int b) {
  std::vector<int> up_a, up_b;
  for (int k = a; k >= 0; k = cr.cells[static_cast<size_t>(k)].parent) up_a.push_back(k);
  for (int k = b; k >= 0; k = cr.cells[static_cast<size_t>(k)].parent) up_b.push_back(k);
  while (up_a.size() > 1 && up_b.size() > 1 && up_a[up_a.size() - 2] == up_b[up_b.size() - 2]) {
    up_a.pop_back();
    up_b.pop_back();
  }
  std::vector<sh::Vec3f> out;
  out.reserve(up_a.size() + up_b.size());
  for (const int k : up_a) out.push_back(cr.cells[static_cast<size_t>(k)].at);
  for (size_t k = up_b.size() - 1; k-- > 0;)
    out.push_back(cr.cells[static_cast<size_t>(up_b[k])].at);
  return out;
}

int add_crawlways(const sh::MoveWorld& w, sb::NavGraph& g, std::vector<MapCrawl>* keep) {
  // One crawl (a region under the roof) is searched once, as a tree from where it was first
  // entered; a node that steps into it is joined through the tree to a node it comes out by.
  using Crawl = MapCrawl;
  const auto key = [](sh::Vec3f p) {
    const auto q = [](float v) {
      return static_cast<uint64_t>(static_cast<int64_t>(std::floor(v / 8)) & 0x1fffff);
    };
    return q(p.x) | q(p.y) << 21 | q(p.z) << 42;
  };
  std::vector<Crawl> crawls;
  std::unordered_map<uint64_t, std::pair<int, int>> where;  // cell -> (crawl, cell)
  std::vector<sb::NavExtraLink> links;
  std::vector<std::pair<int32_t, int32_t>> made;
  constexpr float kDirs[8][2] = {{1, 0}, {-1, 0}, {0, 1},  {0, -1},
                                 {1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
  const auto search = [&](sh::Vec3f entry) {
    Crawl cr;
    cr.cells.push_back({entry, -1});
    const int id = static_cast<int>(crawls.size());
    where[key(entry)] = {id, 0};
    for (size_t c = 0; c < cr.cells.size() && cr.cells.size() < kCrawlCells; c++) {
      const sh::Vec3f o = cr.cells[c].at;
      if (stands_at(w, o)) {  // out from under the roof: the crawl ends here, by a node
        const int32_t near = sb::nav_nearest(g, o);
        if (near >= 0) {
          const sh::Vec3f no = g.nodes[static_cast<size_t>(near)].origin;
          const float dx = no.x - o.x, dy = no.y - o.y, dz = no.z - o.z;
          if (dx * dx + dy * dy <= 56 * 56 && dz <= 20 && dz >= -20)
            cr.ends.push_back({static_cast<int>(c), near});
        }
        continue;
      }
      for (int k = 0; k < 4; k++) {
        sh::Vec3f to;
        if (!crawl_step(w, o, o.x + kDirs[k][0] * kCrawlCell, o.y + kDirs[k][1] * kCrawlCell, to))
          continue;
        const uint64_t kk = key(to);
        if (where.count(kk) != 0) continue;
        where[kk] = {id, static_cast<int>(cr.cells.size())};
        cr.cells.push_back({to, static_cast<int>(c)});
      }
    }
    crawls.push_back(std::move(cr));
    return id;
  };
  // A way one way only: what he drops down in the one he does not step up in the other.
  const auto climbs = [](const std::vector<sh::Vec3f>& way) {
    constexpr float kStep = 18.5f;  // a step up, and what a trace leaves over the floor
    for (size_t k = 1; k < way.size(); k++)
      if (way[k].z - way[k - 1].z > kStep) return true;
    return false;
  };
  const auto one = [&](int32_t a, int32_t b, const std::vector<sh::Vec3f>& way) {
    if (climbs(way)) return;
    if (std::find(made.begin(), made.end(), std::make_pair(a, b)) != made.end()) return;
    sb::NavScript sc;
    float len = 0;
    sh::Vec3f last = g.nodes[static_cast<size_t>(a)].origin;
    for (size_t k = 0; k < way.size(); k += 2) {
      sc.steps.push_back({way[k], false, true});
      const sh::Vec3f dd = way[k] - last;
      len += std::sqrt(dd.x * dd.x + dd.y * dd.y);
      last = way[k];
    }
    sc.steps.push_back({g.nodes[static_cast<size_t>(b)].origin, false, false});
    sb::NavExtraLink e{a, b, sb::NavKind::script, 0.5f + len / kCrawlSpeed};
    e.script = static_cast<int32_t>(g.scripts.size());
    g.scripts.push_back(std::move(sc));
    links.push_back(e);
    made.push_back({a, b});
  };
  // The places the graph joins both ways: a crawl is a way only between two of them. (ware1's
  // train tracks: he drops off the rail to either side of it, and gets from one side to the other
  // only under it, ducked.)
  const size_t nodes = g.nodes.size();
  const std::vector<int32_t> part = parts_of(g);
  const auto root = [&](int32_t a) { return part[static_cast<size_t>(a)]; };
  // The best way a crawl gives between two places: (crawl, from place, to place) -> the pair.
  struct Way {
    int32_t a, b;
    int ca, cb;
    size_t len;
  };
  std::vector<std::pair<std::tuple<int, int32_t, int32_t>, Way>> best;
  const auto snap = [](float v) { return std::round(v / kCrawlCell) * kCrawlCell; };
  for (size_t n = 0; n < nodes; n++) {
    const sb::NavNode& from = g.nodes[n];
    if (from.swim || from.mover >= 0 || from.ride >= 0) continue;
    for (const auto& d : kDirs) {
      // The first cell of the crawl's grid along the way where he no longer stands.
      sh::Vec3f entry;
      bool found = false;
      for (float r = 16; r <= 112 && !found; r += 8) {
        const float x = snap(from.origin.x + d[0] * r), y = snap(from.origin.y + d[1] * r);
        if (!crawl_step(w, from.origin, x, y, entry)) break;
        found = !stands_at(w, entry);
      }
      if (!found) continue;
      int id, cell;
      if (const auto it = where.find(key(entry)); it != where.end()) {
        id = it->second.first;
        cell = it->second.second;
      } else {
        id = search(entry);
        cell = 0;
      }
      const Crawl& cr = crawls[static_cast<size_t>(id)];
      const int32_t pa = root(static_cast<int32_t>(n));
      for (const auto& [c, end] : cr.ends) {
        const int32_t pb = root(end);
        if (pa == pb) continue;
        const size_t len = crawl_path(cr, cell, c).size();
        const auto k = std::make_tuple(id, pa, pb);
        auto it =
            std::find_if(best.begin(), best.end(), [&](const auto& e) { return e.first == k; });
        if (it == best.end())
          best.push_back({k, {static_cast<int32_t>(n), end, cell, c, len}});
        else if (len < it->second.len)
          it->second = {static_cast<int32_t>(n), end, cell, c, len};
      }
    }
  }
  // Whether he walks from the crawl's cell at `o` back to the node he stepped in from: a node he
  // dropped down from is none he gets back to (jail4's round door, its sill 33 units over the
  // channel: he pushed at it, ducked, for minutes).
  const auto back_to = [&](sh::Vec3f o, sh::Vec3f node) {
    const float dx = node.x - o.x, dy = node.y - o.y;
    const int n = static_cast<int>(std::ceil(std::sqrt(dx * dx + dy * dy) / kCrawlCell));
    const sh::Vec3f from = o;
    for (int i = 1; i <= n; i++) {
      const float u = static_cast<float>(i) / static_cast<float>(n);
      if (!crawl_step(w, o, from.x + dx * u, from.y + dy * u, o)) return false;
    }
    return std::fabs(o.z - node.z) <= 4;
  };
  for (const auto& [k, wy] : best) {
    const Crawl& cr = crawls[static_cast<size_t>(std::get<0>(k))];
    std::vector<sh::Vec3f> path = crawl_path(cr, wy.ca, wy.cb);
    one(wy.a, wy.b, path);
    if (!back_to(path.front(), g.nodes[static_cast<size_t>(wy.a)].origin)) continue;
    std::reverse(path.begin(), path.end());
    one(wy.b, wy.a, path);
  }
  sb::nav_add_links(g, links);
  if (keep != nullptr) *keep = std::move(crawls);
  return static_cast<int>(links.size());
}

}  // namespace ge::shooterbots
