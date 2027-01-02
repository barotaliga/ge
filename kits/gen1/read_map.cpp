// Each lump read record by record, then held against the others: a line's corners and sides, a
// side's room, a wall piece's line, a leaf's run, the tree's shape, the sight table's size and
// every list of the grid.
//
// ge:summary The map reader: records, references between lumps, the tree's shape, grid lists
// ge:keywords read map check reference range tree cycle grid list sight size
// ge:skill gen1
// ge:test tests/gen1_map_test.cpp
#include "gen1/read_map.hpp"

#include <limits>
#include <utility>

#include "gen1/wall.hpp"

namespace ge::gen1 {

namespace {

constexpr uint16_t kNoSide = 0xffff;
constexpr uint16_t kLeafBit = 0x8000;
constexpr uint16_t kListEnd = 0xffff;

// One lump of the map being read, and what its faults are called.
class Records {
 public:
  Records(const MapLumps& lumps, MapLump which, std::string_view map, size_t size, const char* each,
          std::string* error)
      : where_(std::string(map) + ", " + std::string(kMapLumpNames[size_t(which)])),
        each_(each),
        reader_(lumps[which], where_, error) {
    const size_t bytes = lumps[which].size();
    if (bytes % size != 0) {
      reader_.fail("its " + std::to_string(bytes) + " bytes are no whole number of records of " +
                   std::to_string(size));
      return;
    }
    count_ = bytes / size;
  }
  size_t count() const { return count_; }
  bool ok() const { return reader_.ok(); }
  void begin(size_t record) { record_ = record; }
  int i16() { return reader_.i16(each_); }
  int u16() { return reader_.u16(each_); }
  Fixed place() { return from_units(reader_.i16(each_)); }
  std::string name() { return reader_.name(each_); }
  // `value` held to 0..limit-1.
  int index(int value, size_t limit, const char* field) {
    if (value < 0 || size_t(value) >= limit) {
      fail(std::string("names ") + field + " " + std::to_string(value) + " of " +
           std::to_string(limit));
      return 0;
    }
    return value;
  }
  void fail(const std::string& what) {
    reader_.fail(std::string(each_) + " " + std::to_string(record_) + " " + what);
  }

 private:
  std::string where_;
  const char* each_;
  LumpReader reader_;
  size_t count_ = 0, record_ = 0;
};

struct Reading {
  const MapLumps& lumps;
  std::string_view where;
  std::string* error;
  Map& map;

  int floor(const std::string& name) {
    return sectors::picture_number(&map.form, name, sectors::PictureKind::floor);
  }
  // A wall picture's name that starts with a dash is no picture.
  int wall(const std::string& name) {
    return name.starts_with('-')
               ? sectors::kNoPicture
               : sectors::picture_number(&map.form, name, sectors::PictureKind::wall);
  }
};

bool read_corners(Reading& in) {
  Records r(in.lumps, MapLump::corners, in.where, 4, "corner", in.error);
  for (size_t i = 0; i < r.count(); i++) {
    sectors::Corner c;
    c.x = r.place();
    c.y = r.place();
    in.map.form.corners.push_back(c);
  }
  return r.ok();
}

bool read_rooms(Reading& in) {
  Records r(in.lumps, MapLump::rooms, in.where, 26, "room", in.error);
  for (size_t i = 0; i < r.count(); i++) {
    sectors::Room room;
    room.floor.height = r.place();
    room.ceiling.height = r.place();
    room.floor.picture = in.floor(r.name());
    room.ceiling.picture = in.floor(r.name());
    room.light = r.i16();
    room.kind = r.i16();
    room.tag = r.i16();
    in.map.form.rooms.push_back(room);
  }
  if (r.ok() && in.map.form.rooms.empty())
    return refuse(in.error, in.where, "the map has no rooms");
  return r.ok();
}

bool read_sides(Reading& in) {
  Records r(in.lumps, MapLump::sides, in.where, 30, "side", in.error);
  for (size_t i = 0; i < r.count() && r.ok(); i++) {
    r.begin(i);
    sectors::Side s;
    s.shift_x = r.place();
    s.shift_y = r.place();
    s.upper = in.wall(r.name());
    s.lower = in.wall(r.name());
    s.middle = in.wall(r.name());
    s.room = r.index(r.u16(), in.map.form.rooms.size(), "room");
    in.map.form.sides.push_back(s);
  }
  return r.ok();
}

bool read_lines(Reading& in) {
  Map& map = in.map;
  Records r(in.lumps, MapLump::lines, in.where, 14, "line", in.error);
  for (size_t i = 0; i < r.count() && r.ok(); i++) {
    r.begin(i);
    sectors::Line line;
    line.from = r.index(r.u16(), map.form.corners.size(), "corner");
    line.to = r.index(r.u16(), map.form.corners.size(), "corner");
    line.flags = uint32_t(r.u16());
    line.kind = r.u16();
    line.tag = r.i16();
    const int front = r.u16(), back = r.u16();
    if (r.ok() && front == kNoSide) r.fail("has no front side");
    line.front = r.index(front, map.form.sides.size(), "side");
    if (back != kNoSide) line.back = r.index(back, map.form.sides.size(), "side");
    if (!r.ok()) break;
    if (line.back == kNone && (line.flags & sectors::kTwoSided) != 0) {
      line.flags &= ~sectors::kTwoSided;
      map.mended.push_back("line " + std::to_string(i) +
                           " is flagged two-sided and has no back side: made one-sided");
    }
    map.form.lines.push_back(line);
  }
  if (!r.ok()) return false;
  sectors::finish_form(&map.form);
  hang_pictures(&map.form);
  return r.ok();
}

bool read_things(Reading& in) {
  Records r(in.lumps, MapLump::things, in.where, 10, "thing", in.error);
  for (size_t i = 0; i < r.count(); i++) {
    Thing t;
    t.x = r.place();
    t.y = r.place();
    t.degrees = r.i16();
    t.type = r.i16();
    t.flags = uint32_t(r.u16());
    in.map.things.push_back(t);
  }
  return r.ok();
}

bool read_pieces(Reading& in) {
  Map& map = in.map;
  Records r(in.lumps, MapLump::pieces, in.where, 12, "wall piece", in.error);
  for (size_t i = 0; i < r.count() && r.ok(); i++) {
    r.begin(i);
    WallPiece p;
    p.from = r.index(r.u16(), map.form.corners.size(), "corner");
    p.to = r.index(r.u16(), map.form.corners.size(), "corner");
    p.angle = uint32_t(r.u16()) << 16;
    p.line = r.index(r.u16(), map.form.lines.size(), "line");
    const int side = r.u16();
    p.along = r.place();
    if (r.ok() && side > 1) r.fail("runs along side " + std::to_string(side) + ", not 0 or 1");
    p.on_back = side == 1;
    if (r.ok() && p.on_back && map.form.lines[size_t(p.line)].back == kNone)
      r.fail("runs along the back of line " + std::to_string(p.line) + ", which has none");
    map.pieces.push_back(p);
  }
  return r.ok();
}

bool read_leaves(Reading& in) {
  Map& map = in.map;
  Records r(in.lumps, MapLump::leaves, in.where, 4, "leaf", in.error);
  for (size_t i = 0; i < r.count() && r.ok(); i++) {
    r.begin(i);
    Leaf leaf;
    leaf.count = r.u16();
    leaf.first = r.u16();
    if (leaf.count == 0) r.fail("has no wall pieces");
    if (r.ok() && size_t(leaf.first) + size_t(leaf.count) > map.pieces.size()) {
      r.fail("takes wall pieces " + std::to_string(leaf.first) + " to " +
             std::to_string(leaf.first + leaf.count - 1) + " of " +
             std::to_string(map.pieces.size()));
    }
    if (!r.ok()) break;
    const WallPiece& piece = map.pieces[size_t(leaf.first)];
    const sectors::Line& line = map.form.lines[size_t(piece.line)];
    leaf.room = piece.on_back ? line.back_room : line.front_room;
    map.leaves.push_back(leaf);
  }
  if (r.ok() && map.leaves.empty())
    return refuse(in.error, in.where, "the map has no leaves: its tree was never built");
  return r.ok();
}

// Every branch and leaf under the root met at most once, so a walk down the tree ends.
bool check_tree(Reading& in) {
  const Map& map = in.map;
  std::vector<uint8_t> met(map.branches.size(), 0);
  std::vector<int> open;
  if (!map.root().leaf) open.push_back(map.root().index);
  while (!open.empty()) {
    const int at = open.back();
    open.pop_back();
    if (met[size_t(at)] != 0) {
      return refuse(in.error, in.where,
                    "NODES: branch " + std::to_string(at) + " is reached twice, so the tree loops");
    }
    met[size_t(at)] = 1;
    for (const Child& c : map.branches[size_t(at)].child)
      if (!c.leaf) open.push_back(c.index);
  }
  return true;
}

bool read_branches(Reading& in) {
  Map& map = in.map;
  Records r(in.lumps, MapLump::branches, in.where, 28, "branch", in.error);
  for (size_t i = 0; i < r.count() && r.ok(); i++) {
    r.begin(i);
    Branch b;
    b.x = r.place();
    b.y = r.place();
    b.dx = r.place();
    b.dy = r.place();
    for (Box& box : b.box) {
      box.top = r.place();
      box.bottom = r.place();
      box.left = r.place();
      box.right = r.place();
    }
    for (Child& c : b.child) {
      const int raw = r.u16();
      c.leaf = (raw & kLeafBit) != 0;
      c.index = c.leaf ? r.index(raw & ~kLeafBit, map.leaves.size(), "leaf")
                       : r.index(raw, r.count(), "branch");
    }
    map.branches.push_back(b);
  }
  return r.ok() && check_tree(in);
}

bool read_sight(Reading& in) {
  const Bytes bytes = in.lumps[MapLump::sight];
  const size_t rooms = in.map.form.rooms.size(), want = (rooms * rooms + 7) / 8;
  if (bytes.size() < want) {
    return refuse(in.error, in.where,
                  "REJECT: holds " + std::to_string(bytes.size()) + " bytes, and " +
                      std::to_string(rooms) + " rooms need " + std::to_string(want));
  }
  in.map.sight.assign(bytes.begin(), bytes.begin() + std::ptrdiff_t(want));
  return true;
}

// Blocks may share a list, so the lists' lengths are worked out once from the back.
bool read_grid(Reading& in) {
  Grid& grid = in.map.grid;
  const std::string where = std::string(in.where) + ", BLOCKMAP";
  LumpReader r(in.lumps[MapLump::grid], where, in.error);
  grid.left = from_units(r.i16("the grid's left edge"));
  grid.bottom = from_units(r.i16("the grid's bottom edge"));
  grid.columns = r.u16("the grid's columns");
  grid.rows = r.u16("the grid's rows");
  const size_t blocks = size_t(grid.columns) * size_t(grid.rows);
  if (r.ok() && blocks == 0) r.fail("the grid has no blocks");
  if (!r.need(blocks * 2, "the blocks' places")) return false;
  const size_t words = in.lumps[MapLump::grid].size() / 2;
  grid.lines.reserve(words);
  r.seek(0, "the grid");
  for (size_t i = 0; i < words; i++) grid.lines.push_back(r.u16("a block's line"));
  constexpr uint32_t kEndless = std::numeric_limits<uint32_t>::max();
  std::vector<uint32_t> length(words + 1, kEndless);
  for (size_t i = words; i-- > 0;) {
    if (grid.lines[i] == kListEnd) {
      length[i] = 0;
    } else if (length[i + 1] != kEndless && size_t(grid.lines[i]) < in.map.form.lines.size()) {
      length[i] = length[i + 1] + 1;
    }
  }
  constexpr size_t kHeader = 4;
  grid.blocks.reserve(blocks);
  for (size_t b = 0; b < blocks; b++) {
    const auto first = uint32_t(grid.lines[kHeader + b]);
    if (first >= words || length[first] == kEndless) {
      r.fail("block " + std::to_string(b) + "'s list at word " + std::to_string(first) +
             " never ends or names a line past the map's " +
             std::to_string(in.map.form.lines.size()));
      return false;
    }
    grid.blocks.push_back({first, length[first]});
  }
  return true;
}

}  // namespace

bool read_map(const MapLumps& lumps, std::string_view where, std::string_view sky, Map* out,
              std::string* error) {
  Map map;
  Reading in{lumps, where, error, map};
  map.form.sky = in.floor(std::string(sky));
  // In this order: each step checks its numbers against the ones before it.
  if (!read_corners(in) || !read_rooms(in) || !read_sides(in) || !read_lines(in) ||
      !read_things(in) || !read_pieces(in) || !read_leaves(in) || !read_branches(in) ||
      !read_sight(in) || !read_grid(in))
    return false;
  *out = std::move(map);
  return true;
}

}  // namespace ge::gen1
