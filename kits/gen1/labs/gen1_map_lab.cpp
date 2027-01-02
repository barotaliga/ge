// LAB `gen1-map`: a map of flat rooms read by the kit and drawn from above: each room's own floor
// picture at its own light, walls over it, lines with a kind and things marked. With an archive,
// everything else the kit reads is read too: every map, wall picture, floor and sound in it,
// counted, and each refusal told by its lump; and a sheet of its first wall pictures shows that
// they came out whole.
//
// `--archive` is a game's own archive on the player's disk and `--over` a patch archive over it;
// with none, the kit's two-room map. The report names lumps and counts, never their contents.
//
// ge:summary Lab: a map drawn from above with its floors, and an archive's every lump read
// ge:keywords lab gen1 map from-above floor texture-sheet iwad archive read-all
// ge:skill gen1 labs
// ge:test tests/gen1_map_test.cpp
#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "gen1/picture.hpp"
#include "gen1/read_map.hpp"
#include "gen1/sound.hpp"
#include "gen1/texture.hpp"
#include "gen1/tree.hpp"
#include "gen1/write.hpp"
#include "lab/lab.hpp"
#include "lab/raster.hpp"
#include "sectors/check.hpp"
#include "vfs/lumps.hpp"
#include "vfs/palette.hpp"
#include "vfs/search.hpp"

namespace {

namespace core = ge::core;
namespace g1 = ge::gen1;
namespace lab = ge::lab;
namespace sc = ge::sectors;
namespace vfs = ge::vfs;
using lab::Picture;
using lab::Rgba;

constexpr Rgba kVoid{18, 20, 26};
constexpr Rgba kWall{240, 236, 224};
constexpr Rgba kOpening{96, 96, 104};
constexpr Rgba kKind{255, 176, 40};
constexpr Rgba kThing{90, 220, 255};
constexpr Rgba kStart{110, 255, 110};
constexpr int kBiggestStart = 4;  // things 1 to 4 are where players start

const vfs::MarkerRange kFloors{{"F_START", "FF_START"}, {"F_END", "FF_END"}};

// What the pictures are drawn with: the archive's, or plain stand-ins.
struct Look {
  vfs::Palette palette;
  std::vector<vfs::LightRow> light;
  std::map<std::string, g1::Flat> floors;
};

std::string upper(std::string s) {
  for (char& c : s) c = g1::upper(c);
  return s;
}

Rgba colour(const Look& look, uint8_t index) {
  const uint8_t* c = &look.palette.rgb[size_t{index} * 3];
  return {c[0], c[1], c[2]};
}

// A colour at a room's own light, as it is seen from near by.
Rgba lit(const Look& look, uint8_t index, int light) {
  if (look.light.size() >= 32) {
    const int row = 31 - std::clamp(light, 0, 255) / 8;
    return colour(look, look.light[size_t(row)][index]);
  }
  const Rgba c = colour(look, index);
  const int k = std::clamp(light, 0, 255) + 1;
  return {uint8_t(c.r * k / 256), uint8_t(c.g * k / 256), uint8_t(c.b * k / 256)};
}

// Whether a place in a leaf is inside the map: on the right hand of every wall piece round it.
bool inside(const g1::Map& map, const g1::Leaf& leaf, core::Fixed x, core::Fixed y) {
  for (int i = 0; i < leaf.count; i++) {
    const g1::WallPiece& p = map.pieces[size_t(leaf.first) + size_t(i)];
    const sc::Corner &a = map.form.corners[size_t(p.from)], &b = map.form.corners[size_t(p.to)];
    const int64_t dx = (int64_t{b.x.raw} - a.x.raw) >> core::kFixedBits;
    const int64_t dy = (int64_t{b.y.raw} - a.y.raw) >> core::kFixedBits;
    if (dx * (int64_t{y.raw} - a.y.raw) - dy * (int64_t{x.raw} - a.x.raw) > 0) return false;
  }
  return true;
}

Picture from_above(const g1::Map& map, const Look& look, int longest) {
  sc::Box all = map.form.lines.empty() ? sc::Box{} : map.form.lines[0].box;
  for (const sc::Line& l : map.form.lines) {
    all = {std::min(all.left, l.box.left), std::min(all.bottom, l.box.bottom),
           std::max(all.right, l.box.right), std::max(all.top, l.box.top)};
  }
  constexpr int kEdge = 32;  // units of void round the map
  const int left = core::floor_of(all.left) - kEdge, top = core::floor_of(all.top) + kEdge;
  const int wide = core::floor_of(all.right) + kEdge - left;
  const int high = top - (core::floor_of(all.bottom) - kEdge);
  const int most = std::max(wide, high);
  Picture p = lab::create_picture(std::max(1, wide * longest / most),
                                  std::max(1, high * longest / most), kVoid);
  for (int py = 0; py < p.height; py++) {
    for (int px = 0; px < p.width; px++) {
      const int wx = left + px * most / longest, wy = top - py * most / longest;
      const core::Fixed x = g1::from_units(wx), y = g1::from_units(wy);
      const g1::Leaf& leaf = map.leaves[size_t(g1::leaf_at(map, x, y))];
      if (!inside(map, leaf, x, y)) continue;
      const sc::Room& room = map.form.rooms[size_t(leaf.room)];
      const auto floor = look.floors.find(map.form.pictures[size_t(room.floor.picture)].name);
      const uint8_t index =
          floor == look.floors.end()
              ? uint8_t(96)
              : floor->second[size_t(-wy & 63) * size_t{g1::kFlatSide} + size_t(wx & 63)];
      lab::set_pixel(p, px, py, lit(look, index, room.light));
    }
  }
  const auto at = [&](core::Fixed v, int from) {
    return (core::to_double(v) - from) * double(longest) / double(most);
  };
  for (const sc::Line& l : map.form.lines) {
    const sc::Corner &a = map.form.corners[size_t(l.from)], &b = map.form.corners[size_t(l.to)];
    const Rgba c = l.kind != 0 ? kKind : l.back == sc::kNone ? kWall : kOpening;
    lab::draw_line(p, at(a.x, left), -at(a.y, top), at(b.x, left), -at(b.y, top), c);
  }
  for (const g1::Thing& t : map.things) {
    const bool start = t.type >= 1 && t.type <= kBiggestStart;
    lab::fill_disc(p, at(t.x, left), -at(t.y, top), start ? 4 : 2, start ? kStart : kThing);
  }
  return p;
}

void paste(Picture& to, const g1::Pixels& from, const Look& look, int x, int y) {
  for (int row = 0; row < from.height; row++) {
    for (int c = 0; c < from.width; c++) {
      const size_t at = size_t(row) * size_t(from.width) + size_t(c);
      if (from.solid[at] == 0) continue;
      lab::set_pixel(to, x + c, y + row, colour(look, from.index[at]));
    }
  }
}

// An opened archive, and how the reading of it went.
struct Archive {
  explicit Archive(lab::Lab& lab) : l(lab) {}

  lab::Lab& l;
  vfs::SearchPath files;
  Look look;
  int refused = 0;

  std::optional<g1::Bytes> lump(std::string_view name) const {
    const vfs::FileRef* f = vfs::find(files, name);
    if (f == nullptr) return std::nullopt;
    return vfs::view(files, *f);
  }
  void refuse(const std::string& why) {
    refused++;
    l.fail("gen1-map: " + why, "next: open the archive the lump came from, or report the map");
  }
  bool open(const std::string& path, const std::string& over);
  bool read_level(const std::string& name, g1::Map* map);
  void read_sounds_and_floors();
  std::vector<g1::Pixels> read_walls();
  void sheet(const std::vector<g1::Pixels>& walls);
};

bool Archive::open(const std::string& path, const std::string& over) {
  std::string error;
  for (const std::string& file : {path, over}) {
    if (file.empty() || vfs::add_archive_file(&files, file, "", &error)) continue;
    l.fail("gen1-map: " + error, "next: point --archive at a game's own archive");
    return false;
  }
  std::vector<vfs::Palette> palettes;
  const auto colours = lump("PLAYPAL"), rows = lump("COLORMAP");
  if (!colours || !rows || !vfs::read_palettes(*colours, 1, &palettes, &error) ||
      !vfs::read_light_rows(*rows, 32, &look.light, &error)) {
    l.fail("gen1-map: " + path + " has no palette and light table that read: " + error,
           "next: give the game's own archive as --archive and a patch as --over");
    return false;
  }
  look.palette = palettes[0];
  return true;
}

bool Archive::read_level(const std::string& name, g1::Map* map) {
  const auto found = vfs::lump_group(files, name, g1::kMapLumpNames);
  g1::MapLumps lumps;
  for (size_t i = 0; i < g1::kMapLumps; i++) {
    const auto lump = i < found.size() ? found[i] : std::nullopt;
    if (!lump) {
      refuse("map " + name + " has no " + std::string(g1::kMapLumpNames[i]));
      return false;
    }
    lumps.bytes[i] = vfs::view(files, *lump);
  }
  std::string error;
  if (g1::read_map(lumps, name, l.arg("sky"), map, &error)) return true;
  refuse(error);
  return false;
}

// Those of the names that are markers of a level.
std::vector<std::string> level_names(const vfs::SearchPath& files,
                                     const std::vector<std::string>& candidates) {
  std::vector<std::string> levels;
  for (const std::string& name : candidates)
    if (!vfs::lump_group(files, name, g1::kMapLumpNames).empty()) levels.push_back(name);
  return levels;
}

// Every name the generation's games give a map.
std::vector<std::string> map_names() {
  std::vector<std::string> names;
  for (char e = '1'; e <= '9'; e++)
    for (char m = '1'; m <= '9'; m++) names.push_back(std::string("E") + e + "M" + m);
  for (char a = '0'; a <= '9'; a++)
    for (char b = '0'; b <= '9'; b++) names.push_back(std::string("MAP") + a + b);
  return names;
}

void Archive::read_sounds_and_floors() {
  std::string error;
  int sounds = 0;
  for (const vfs::Listed& file : vfs::list(files)) {
    const std::string name = upper(std::string(file.name));
    const g1::Bytes bytes = vfs::view(files, file.ref);
    if (name.rfind("DS", 0) != 0 || bytes.empty()) continue;  // no sound, or a marker
    g1::Sound sound;
    if (g1::read_sound(bytes, name, &sound, &error)) {
      sounds++;
    } else {
      refuse(error);
    }
  }
  std::vector<vfs::FileRef> refs;
  if (!vfs::lumps_between(files, kFloors, &refs, &error)) refuse(error);
  for (const vfs::FileRef& f : refs) {
    const std::string name = upper(std::string(vfs::stored_name(files, f)));
    if (!g1::read_flat(vfs::view(files, f), name, &look.floors[name], &error)) refuse(error);
  }
  l.metric("sounds", sounds, "count");
  l.metric("floors", double(look.floors.size()), "count");
}

// Every wall picture put together; the first few kept for the sheet.
std::vector<g1::Pixels> Archive::read_walls() {
  std::vector<g1::Pixels> kept;
  std::string error;
  std::vector<std::string> names;
  std::vector<g1::Texture> textures;
  const auto patch_list = lump("PNAMES");
  if (!patch_list || !g1::read_patch_names(*patch_list, "PNAMES", &names, &error)) {
    refuse(patch_list ? error : "no PNAMES");
    return kept;
  }
  for (const char* list : {"TEXTURE1", "TEXTURE2"}) {
    const auto bytes = lump(list);
    if (bytes && !g1::read_textures(*bytes, list, names.size(), &textures, &error)) refuse(error);
  }
  std::map<int, g1::Picture> patches;
  const g1::FindPatch find = [&](int n) -> const g1::Picture* {
    const auto known = patches.find(n);
    if (known != patches.end()) return &known->second;
    const auto bytes = lump(names[size_t(n)]);
    g1::Picture patch;
    if (!bytes || !g1::read_picture(*bytes, names[size_t(n)], &patch, &error)) return nullptr;
    return &patches.emplace(n, std::move(patch)).first->second;
  };
  int built = 0;
  for (size_t i = 0; i < textures.size(); i++) {
    g1::BuiltTexture t;
    if (!g1::build_texture(textures[i], names, find, &t, &error)) {
      refuse(error);
      continue;
    }
    built++;
    if (int(i) != g1::kNoTexture && kept.size() < 20) kept.push_back(std::move(t.grate));
  }
  l.metric("wall-pictures", built, "count");
  l.metric("patches", double(patches.size()), "count");
  return kept;
}

void Archive::sheet(const std::vector<g1::Pixels>& walls) {
  constexpr int kGap = 8, kWide = 1000;
  Picture p = lab::create_picture(kWide, 440, {58, 60, 70});
  int x = kGap, y = kGap, row = 0;
  for (const g1::Pixels& wall : walls) {
    if (x + wall.width + kGap > kWide) {
      x = kGap;
      y += row + kGap;
      row = 0;
    }
    paste(p, wall, look, x, y);
    x += wall.width + kGap;
    row = std::max(row, wall.height);
  }
  l.shot({"pictures",
          "WALL PICTURES PUT TOGETHER",
          "The archive's first wall pictures, each built from its patches.",
          "Pictures are whole, and gaps are open.",
          {{"pictures", std::to_string(walls.size())}}},
         p);
}

void draw(lab::Lab& l, const std::string& name, const g1::Map& map, const Look& look) {
  for (const std::string& m : map.mended) l.note(std::string(name).append(": ").append(m));
  l.metric("rooms", double(map.form.rooms.size()), "count");
  l.metric("lines", double(map.form.lines.size()), "count");
  l.metric("things", double(map.things.size()), "count");
  l.shot({"map",
          name + " FROM ABOVE",
          "Each room's floor at its own light. White: walls. Grey: openings. Orange: lines that "
          "do something. Blue: things. Green: where a player starts.",
          "Floors fill every room up to its walls, and things stand inside rooms.",
          {{"map", name}}},
         from_above(map, look, int(l.arg_num("size"))));
}

// What is odd in a level: rooms with an open outline, lines with a room on both sides, rooms whose
// ceiling is under the floor, and the rest.
struct Odd {
  int open = 0, twice = 0, shut = 0, other = 0;
};
Odd count_odd(const std::vector<sc::Fault>& faults) {
  Odd odd;
  for (const sc::Fault& f : faults) {
    (f.kind == sc::FaultKind::open_outline          ? odd.open
     : f.kind == sc::FaultKind::same_room_twice     ? odd.twice
     : f.kind == sc::FaultKind::ceiling_under_floor ? odd.shut
                                                    : odd.other)++;
  }
  return odd;
}

void run(lab::Lab& l) {
  if (l.arg("archive").empty()) {
    Look look;
    for (size_t i = 0; i < look.palette.rgb.size(); i++) look.palette.rgb[i] = uint8_t(i / 3);
    look.palette.rgb[size_t{96} * 3] = 170;
    const g1::MapFixture lumps = g1::write_map(g1::sample_map());
    g1::Map map;
    std::string error;
    if (!g1::read_map(g1::map_lumps(lumps), "the fixture", "SKY", &map, &error)) {
      l.fail("gen1-map: " + error, "next: run tests/gen1_map_test.cpp");
      return;
    }
    draw(l, "FIXTURE", map, look);
    return;
  }
  Archive a(l);
  if (!a.open(l.arg("archive"), l.arg("over"))) return;
  a.read_sounds_and_floors();
  const std::vector<std::string> levels = level_names(a.files, map_names());
  std::string wanted = upper(l.arg("map"));
  if (wanted.empty() && !levels.empty()) wanted = levels[0];
  lab::LabTable table{
      "maps",
      {"map", "rooms", "lines", "things", "leaves", "mended", "open", "twice", "shut", "other"},
      {}};
  int broken = 0;
  bool drawn = false;
  for (const std::string& name : levels) {
    g1::Map map;
    if (!a.read_level(name, &map)) continue;
    const std::vector<sc::Fault> faults = sc::check_form(map.form);
    if (sc::is_broken(faults)) {
      broken++;
      a.refuse(name + ": " + faults[0].what);
      continue;
    }
    const Odd odd = count_odd(faults);
    table.rows.push_back({name, std::to_string(map.form.rooms.size()),
                          std::to_string(map.form.lines.size()), std::to_string(map.things.size()),
                          std::to_string(map.leaves.size()), std::to_string(map.mended.size()),
                          std::to_string(odd.open), std::to_string(odd.twice),
                          std::to_string(odd.shut), std::to_string(odd.other)});
    if (name != wanted) continue;
    draw(l, name, map, a.look);
    drawn = true;
  }
  l.metric("maps", double(table.rows.size()), "count");
  l.table(std::move(table));
  if (!drawn)
    l.fail("gen1-map: no map " + wanted + " in the archive", "next: pick one of the table");
  a.sheet(a.read_walls());
  l.metric("refused", a.refused, "count");
  l.metric("broken-forms", broken, "count");
}

const lab::LabSpec kSpec{
    "gen1-map",
    lab::LabKind::picture,
    "plugin:gen1",
    "kits/gen1 (read_map, tree, picture, texture, sound)",
    "gen1",
    "Does a map read whole, with every floor in its room, and does everything else in the archive "
    "read too?",
    {
        {"archive", "", "a game's own archive (none: the kit's two-room map)"},
        {"over", "", "a patch archive over it"},
        {"map", "", "the map drawn (none: the archive's first)"},
        {"sky", "F_SKY1", "the floor picture that is the open sky"},
        {"size", "960", "the picture's longer side in pixels"},
    },
    "--size=320",
    run,
};
GE_LAB(kSpec);

}  // namespace
