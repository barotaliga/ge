// The lump writers and the two-room map (write.hpp).
//
// ge:summary The fixture writers' bytes and the sample map's numbers
// ge:keywords fixture write lump bytes sample-map little-endian grid-lists
// ge:skill gen1
// ge:test tests/gen1_map_test.cpp
#include "gen1/write.hpp"

#include <algorithm>

#include "gen1/wall.hpp"

namespace ge::gen1 {

namespace {

struct Out {
  LumpBytes& to;
  void u8(int v) { to.push_back(uint8_t(v & 255)); }
  void u16(int v) {
    u8(v);
    u8(v >> 8);
  }
  void u32(uint32_t v) {
    u16(int(v & 0xffff));
    u16(int(v >> 16));
  }
  void place(Fixed f) { u16(core::floor_of(f)); }
  void name(const std::string& s) {
    for (size_t i = 0; i < 8; i++) u8(i < s.size() ? s[i] : 0);
  }
};

int child_word(const Child& c) { return c.leaf ? c.index | 0x8000 : c.index; }

void write_grid(const Grid& grid, LumpBytes& bytes) {
  Out out{bytes};
  out.place(grid.left);
  out.place(grid.bottom);
  out.u16(grid.columns);
  out.u16(grid.rows);
  size_t at = 4 + grid.blocks.size();
  for (const Grid::Run& run : grid.blocks) {
    out.u16(int(at));
    at += run.count + 1;
  }
  for (const Grid::Run& run : grid.blocks) {
    for (uint32_t i = 0; i < run.count; i++) out.u16(grid.lines[run.first + i]);
    out.u16(0xffff);
  }
}

sectors::Line joined(int from, int to, uint32_t flags, int front, int back) {
  sectors::Line line;
  line.from = from;
  line.to = to;
  line.flags = flags;
  line.front = front;
  line.back = back;
  return line;
}

}  // namespace

Map sample_map() {
  Map map;
  for (const auto& [x, y] :
       {std::array{0, 0}, {256, 0}, {256, 256}, {0, 256}, {384, 0}, {384, 256}})
    map.form.corners.push_back({from_units(x), from_units(y)});
  const auto floor = [&](const char* name) {
    return sectors::picture_number(&map.form, name, sectors::PictureKind::floor);
  };
  const auto wall = [&](const char* name) {
    return sectors::picture_number(&map.form, name, sectors::PictureKind::wall);
  };
  map.form.rooms = {
      {{{}, floor("FLOOR_A"), {}}, {from_units(128), floor("CEIL_A"), {}}, 160, 0, 0},
      {{from_units(16), floor("FLOOR_B"), {}}, {from_units(112), floor("SKY"), {}}, 255, 9, 7}};
  map.form.sky = floor("SKY");
  const sectors::Side west{{}, {}, 0, 0, wall("WALL_A"), 0}, east{{}, {}, 0, 0, wall("WALL_B"), 1};
  map.form.sides = {west, west, west, east, east, east};
  // The joining line's sides: its right hand, going north, is the east room.
  map.form.sides.push_back({from_units(8), from_units(-4), 0, 0, 0, 1});
  map.form.sides.push_back({{}, {}, wall("UP"), wall("STEP"), 0, 0});
  // Each wall runs with its own room on the right hand.
  map.form.lines = {joined(1, 0, sectors::kBlocks, 0, kNone),
                    joined(0, 3, sectors::kBlocks, 1, kNone),
                    joined(3, 2, sectors::kBlocks, 2, kNone),
                    joined(4, 1, sectors::kBlocks, 3, kNone),
                    joined(5, 4, sectors::kBlocks, 4, kNone),
                    joined(2, 5, sectors::kBlocks, 5, kNone),
                    joined(1, 2, sectors::kTwoSided | kLowerFromBottom, 6, 7)};
  map.form.lines[6].kind = 1;
  map.form.lines[6].tag = 7;
  map.things = {{from_units(64), from_units(128), 90, 1, kEasy | kMedium | kHard},
                {from_units(320), from_units(64), 180, 3004, kHard | kWaits}};
  const uint32_t quarter = 1u << 30;
  map.pieces = {{1, 0, 2 * quarter, 0, false, {}}, {0, 3, quarter, 1, false, {}},
                {3, 2, 0, 2, false, {}},           {2, 1, 3 * quarter, 6, true, {}},
                {4, 1, 2 * quarter, 3, false, {}}, {1, 2, quarter, 6, false, {}},
                {2, 5, 0, 5, false, {}},           {5, 4, 3 * quarter, 4, false, {}}};
  map.leaves = {{0, 4, 0}, {4, 4, 1}};
  Branch cut;
  cut.x = from_units(256);
  cut.dy = from_units(256);
  cut.box = {Box{from_units(256), {}, from_units(384), from_units(256)},
             Box{{}, {}, from_units(256), from_units(256)}};
  cut.child = {Child{true, 1}, Child{true, 0}};
  map.branches = {cut};
  map.sight = {0b1000};
  map.grid.left = from_units(-8);
  map.grid.bottom = from_units(-8);
  map.grid.columns = 4;
  map.grid.rows = 3;
  for (int row = 0; row < map.grid.rows; row++) {
    for (int column = 0; column < map.grid.columns; column++) {
      const int left = column * 128 - 8, bottom = row * 128 - 8;
      Grid::Run run{uint32_t(map.grid.lines.size()), 1};
      map.grid.lines.push_back(0);  // the entry every list starts with
      for (size_t i = 0; i < map.form.lines.size(); i++) {
        const sectors::Corner &a = map.form.corners[size_t(map.form.lines[i].from)],
                              &b = map.form.corners[size_t(map.form.lines[i].to)];
        const bool apart = std::max(a.x, b.x) < from_units(left) ||
                           std::min(a.x, b.x) >= from_units(left + 128) ||
                           std::max(a.y, b.y) < from_units(bottom) ||
                           std::min(a.y, b.y) >= from_units(bottom + 128);
        if (apart) continue;
        map.grid.lines.push_back(int(i));
        run.count++;
      }
      map.grid.blocks.push_back(run);
    }
  }
  return map;
}

MapFixture write_map(const Map& map) {
  MapFixture lumps;
  const auto out = [&](MapLump l) { return Out{lumps[size_t(l)]}; };
  for (Out o = out(MapLump::things); const Thing& t : map.things) {
    o.place(t.x);
    o.place(t.y);
    o.u16(t.degrees);
    o.u16(t.type);
    o.u16(int(t.flags));
  }
  for (Out o = out(MapLump::lines); const sectors::Line& l : map.form.lines) {
    for (const int v : {l.from, l.to, int(l.flags), l.kind, l.tag, l.front, l.back}) o.u16(v);
  }
  const auto name = [&](int picture) { return map.form.pictures[size_t(picture)].name; };
  for (Out o = out(MapLump::sides); const sectors::Side& s : map.form.sides) {
    o.place(s.shift_x);
    o.place(s.shift_y);
    for (const int picture : {s.upper, s.lower, s.middle})
      o.name(picture == sectors::kNoPicture ? "-" : name(picture));
    o.u16(s.room);
  }
  for (Out o = out(MapLump::corners); const sectors::Corner& c : map.form.corners) {
    o.place(c.x);
    o.place(c.y);
  }
  for (Out o = out(MapLump::pieces); const WallPiece& p : map.pieces) {
    for (const int v : {p.from, p.to, int(p.angle >> 16), p.line, p.on_back ? 1 : 0}) o.u16(v);
    o.place(p.along);
  }
  for (Out o = out(MapLump::leaves); const Leaf& l : map.leaves) {
    o.u16(l.count);
    o.u16(l.first);
  }
  for (Out o = out(MapLump::branches); const Branch& b : map.branches) {
    for (const Fixed f : {b.x, b.y, b.dx, b.dy}) o.place(f);
    for (const Box& box : b.box)
      for (const Fixed f : {box.top, box.bottom, box.left, box.right}) o.place(f);
    for (const Child& c : b.child) o.u16(child_word(c));
  }
  for (Out o = out(MapLump::rooms); const sectors::Room& r : map.form.rooms) {
    o.place(r.floor.height);
    o.place(r.ceiling.height);
    o.name(name(r.floor.picture));
    o.name(name(r.ceiling.picture));
    for (const int v : {r.light, r.kind, r.tag}) o.u16(v);
  }
  lumps[size_t(MapLump::sight)] = map.sight;
  write_grid(map.grid, lumps[size_t(MapLump::grid)]);
  return lumps;
}

MapLumps map_lumps(const MapFixture& fixture) {
  MapLumps lumps;
  for (size_t i = 0; i < kMapLumps; i++) lumps.bytes[i] = fixture[i];
  return lumps;
}

LumpBytes write_picture(const Pixels& pixels, int left, int top) {
  LumpBytes bytes;
  Out out{bytes};
  for (const int v : {pixels.width, pixels.height, left, top}) out.u16(v);
  const size_t width = size_t(pixels.width);
  LumpBytes columns;
  Out runs{columns};
  for (size_t c = 0; c < width; c++) {
    out.u32(uint32_t(8 + width * 4 + columns.size()));
    for (int row = 0; row < pixels.height;) {
      int end = row;
      while (end < pixels.height && end - row < 128 && pixels.solid[size_t(end) * width + c] != 0)
        end++;
      if (end == row) {
        row++;
        continue;
      }
      runs.u8(row);
      runs.u8(end - row);
      runs.u8(0);
      for (; row < end; row++) runs.u8(pixels.index[size_t(row) * width + c]);
      runs.u8(0);
    }
    runs.u8(255);
  }
  bytes.insert(bytes.end(), columns.begin(), columns.end());
  return bytes;
}

LumpBytes write_patch_names(std::span<const std::string> names) {
  LumpBytes bytes;
  Out out{bytes};
  out.u32(uint32_t(names.size()));
  for (const std::string& name : names) out.name(name);
  return bytes;
}

LumpBytes write_textures(std::span<const Texture> textures) {
  LumpBytes bytes;
  Out out{bytes};
  out.u32(uint32_t(textures.size()));
  size_t at = 4 + textures.size() * 4;
  for (const Texture& t : textures) {
    out.u32(uint32_t(at));
    at += 22 + t.patches.size() * 10;
  }
  for (const Texture& t : textures) {
    out.name(t.name);
    out.u32(0);
    out.u16(t.width);
    out.u16(t.height);
    out.u32(0);
    out.u16(int(t.patches.size()));
    for (const PatchPlace& p : t.patches)
      for (const int v : {p.x, p.y, p.patch, 1, 0}) out.u16(v);
  }
  return bytes;
}

LumpBytes write_sound(int rate, std::span<const uint8_t> samples) {
  LumpBytes bytes;
  Out out{bytes};
  out.u16(3);
  out.u16(rate);
  out.u32(uint32_t(samples.size()));
  bytes.insert(bytes.end(), samples.begin(), samples.end());
  return bytes;
}

}  // namespace ge::gen1
