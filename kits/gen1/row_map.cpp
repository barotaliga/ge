// The strips' corners, lines, pieces, cuts and grid (row_map.hpp).
//
// ge:summary Lays rooms in a row and works out the tree, grid and sight table for them
// ge:keywords fixture row rooms strips corner piece branch grid builder
// ge:skill gen1
// ge:test tests/gen1_orders_test.cpp
#include "gen1/row_map.hpp"

#include <algorithm>
#include <array>

namespace ge::gen1 {

namespace {

constexpr int kSouthPiece = 8;
constexpr uint32_t kQuarter = 1u << 30;

struct Builder {
  const Row& row;
  Map map;
  std::vector<int> edges;                     // where each room begins, and the last one ends
  std::vector<std::vector<WallPiece>> walls;  // by room

  int corner(int x, int y) {
    auto& corners = map.form.corners;
    for (size_t i = 0; i < corners.size(); i++)
      if (corners[i].x == from_units(x) && corners[i].y == from_units(y)) return int(i);
    corners.push_back({from_units(x), from_units(y)});
    return int(corners.size()) - 1;
  }
  int wall_picture(const std::string& name) {
    return sectors::picture_number(&map.form, name, sectors::PictureKind::wall);
  }
  int floor_picture(const std::string& name) {
    return sectors::picture_number(&map.form, name, sectors::PictureKind::floor);
  }
  int side(int room, const std::string& upper, const std::string& lower,
           const std::string& middle) {
    sectors::Side s;
    s.upper = wall_picture(upper);
    s.lower = wall_picture(lower);
    s.middle = wall_picture(middle);
    s.room = room;
    map.form.sides.push_back(s);
    return int(map.form.sides.size()) - 1;
  }
  void line(std::array<int, 2> from, std::array<int, 2> to, uint32_t turn, LineKind kind, int front,
            int back) {
    sectors::Line l;
    l.from = corner(from[0], from[1]);
    l.to = corner(to[0], to[1]);
    l.flags = back == kNone ? sectors::kBlocks : sectors::kTwoSided;
    l.kind = kind.kind;
    l.tag = kind.tag;
    l.front = front;
    l.back = back;
    const int number = int(map.form.lines.size());
    map.form.lines.push_back(l);
    walls[size_t(map.form.sides[size_t(front)].room)].push_back(
        {l.from, l.to, turn, number, false, {}});
    if (back == kNone) return;
    walls[size_t(map.form.sides[size_t(back)].room)].push_back(
        {l.to, l.from, turn + 2 * kQuarter, number, true, {}});
  }

  void rooms() {
    edges.push_back(0);
    for (const RowRoom& r : row.rooms) {
      edges.push_back(edges.back() + r.width);
      sectors::Room room;
      room.floor = {from_units(r.floor),
                    floor_picture(r.floor_picture.empty() ? row.floor_picture : r.floor_picture),
                    {}};
      room.ceiling = {from_units(r.ceiling), floor_picture(row.ceiling_picture), {}};
      room.light = r.light;
      room.kind = r.kind;
      room.tag = r.tag;
      map.form.rooms.push_back(room);
    }
    walls.resize(row.rooms.size());
  }
  void joints() {
    for (size_t i = 1; i < row.rooms.size(); i++) {
      const RowRoom& r = row.rooms[i];
      const std::vector<LineKind> kinds = r.joint.empty() ? std::vector<LineKind>(1) : r.joint;
      const int piece = row.depth / int(kinds.size());
      for (size_t k = 0; k < kinds.size(); k++) {
        const int x = edges[i], low = int(k) * piece, high = low + piece;
        const int before = side(int(i) - 1, row.wall, r.step, ""),
                  after = side(int(i), row.wall, r.step, "");
        if (r.front_is_before) {  // a line has its front on its right hand
          line({x, high}, {x, low}, 3 * kQuarter, kinds[k], before, after);
        } else {
          line({x, low}, {x, high}, kQuarter, kinds[k], after, before);
        }
      }
    }
  }
  void outer_walls() {
    int x = edges[1];
    for (const LineKind& kind : row.south) {
      line({x, 0}, {x - kSouthPiece, 0}, 2 * kQuarter, kind, side(0, "", "", row.switch_wall),
           kNone);
      x -= kSouthPiece;
    }
    if (x > 0) line({x, 0}, {0, 0}, 2 * kQuarter, {}, side(0, "", "", row.wall), kNone);
    line({0, 0}, {0, row.depth}, kQuarter, {}, side(0, "", "", row.wall), kNone);
    const int last = int(row.rooms.size()) - 1, end = edges.back();
    line({end, row.depth}, {end, 0}, 3 * kQuarter, {}, side(last, "", "", row.wall), kNone);
    for (int i = 0; i <= last; i++) {
      const int from = edges[size_t(i)], to = edges[size_t(i) + 1];
      line({from, row.depth}, {to, row.depth}, 0, {}, side(i, "", "", row.wall), kNone);
      if (i > 0) line({to, 0}, {from, 0}, 2 * kQuarter, {}, side(i, "", "", row.wall), kNone);
    }
  }
  void tree() {
    const int rooms = int(row.rooms.size());
    for (int i = 0; i < rooms; i++) {
      const auto& pieces = walls[size_t(i)];
      map.leaves.push_back({int(map.pieces.size()), int(pieces.size()), i});
      map.pieces.insert(map.pieces.end(), pieces.begin(), pieces.end());
    }
    // From the last joint to the first, which is the root.
    for (int i = rooms - 1; i > 0; i--) {
      const Fixed x = from_units(edges[size_t(i)]), top = from_units(row.depth);
      Branch cut;
      cut.x = x;
      cut.dy = top;
      cut.box = {Box{x, {}, from_units(edges.back()), top},
                 Box{from_units(edges[size_t(i) - 1]), {}, x, top}};
      const Child east =
          map.branches.empty() ? Child{true, i} : Child{false, int(map.branches.size()) - 1};
      cut.child = {east, Child{true, i - 1}};
      map.branches.push_back(cut);
    }
    map.sight.assign((row.rooms.size() * row.rooms.size() + 7) / 8, 0);
  }
  void grid() {
    Grid& g = map.grid;
    g.left = g.bottom = from_units(-8);
    g.columns = (edges.back() + 16) / 128 + 1;
    g.rows = (row.depth + 16) / 128 + 1;
    const auto apart = [](Fixed a, Fixed b, Fixed low) {
      return std::max(a, b) < low || std::min(a, b) >= low + from_units(128);
    };
    for (int i = 0; i < g.columns * g.rows; i++) {
      const Fixed left = g.left + from_units(i % g.columns * 128),
                  bottom = g.bottom + from_units(i / g.columns * 128);
      Grid::Run run{uint32_t(g.lines.size()), 1};
      g.lines.push_back(0);  // the entry every list starts with
      for (size_t k = 0; k < map.form.lines.size(); k++) {
        const sectors::Corner& a = map.form.corners[size_t(map.form.lines[k].from)];
        const sectors::Corner& b = map.form.corners[size_t(map.form.lines[k].to)];
        if (apart(a.x, b.x, left) || apart(a.y, b.y, bottom)) continue;
        g.lines.push_back(int(k));
        run.count++;
      }
      g.blocks.push_back(run);
    }
  }
};

}  // namespace

int joint_lines(const Row& row) {
  int count = 0;
  for (size_t i = 1; i < row.rooms.size(); i++)
    count += std::max(1, int(row.rooms[i].joint.size()));
  return count;
}

Map row_map(const Row& row) {
  Builder b{row, {}, {}, {}};
  b.map.things = row.things;
  b.rooms();
  b.joints();
  b.outer_walls();
  b.map.form.sky = b.floor_picture(row.sky);
  sectors::finish_form(&b.map.form);
  b.tree();
  b.grid();
  return b.map;
}

}  // namespace ge::gen1
