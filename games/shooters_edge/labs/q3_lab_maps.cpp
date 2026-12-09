// The Quake III Arena labs' maps (q3_lab_maps.hpp). A Quake or Quake II map is played dressed in
// Quake III Arena's items (each of the same role) and on its clip hulls when it has no brushes.
//
// ge:summary Quake III Arena labs' maps: the hall or a pack's map, the plan view
// ge:keywords lab q3 plan-view match-map pk3 real-map foreign-map dressed-items
// ge:skill labs shooter
// ge:test tests/shooters_edge_q3_server_test.cpp
#include "shooters_edge/labs/q3_lab_maps.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>

#include "brush/cells.hpp"
#include "brush/read.hpp"
#include "progs/entity_text.hpp"
#include "shooters_edge/profiles/remix.hpp"
#include "shooters_edge/q3/defs/q3_item_roles.hpp"
#include "shooters_edge/q3/server/q3_scenarios.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace shooters_edge::labs {

namespace br = ge::brush;

bool read_whole(const std::string& path, std::vector<uint8_t>& out) {
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (f == nullptr) return false;
  uint8_t chunk[65536];
  for (size_t n; (n = std::fread(chunk, 1, sizeof chunk, f)) > 0;)
    out.insert(out.end(), chunk, chunk + n);
  std::fclose(f);
  return true;
}

std::function<bool(std::string_view, std::string&)> packs_reader(const std::string& pack,
                                                                 std::string_view files) {
  std::vector<std::function<bool(std::string_view, std::string&)>> packs;
  while (!files.empty()) {
    const size_t comma = std::min(files.find(','), files.size());
    if (comma > 0) packs.insert(packs.begin(), pack_reader(std::string(files.substr(0, comma))));
    files.remove_prefix(std::min(comma + 1, files.size()));
  }
  packs.push_back(pack_reader(pack));
  return [packs](std::string_view path, std::string& bytes) {
    for (const auto& one : packs)
      if (one(path, bytes)) return true;
    return false;
  };
}

std::function<bool(std::string_view, std::string&)> pack_reader(const std::string& path) {
  struct Pack {
    bool tried = false;
    std::vector<uint8_t> bytes;
    ge::vfs::Zip zip;
    ge::vfs::Pak pak;  // a classic pack, when the file is one
  };
  auto pack = std::make_shared<Pack>();
  return [pack, path](std::string_view name, std::string& out) {
    std::string error;
    if (!pack->tried) {
      pack->tried = true;
      if (!read_whole(path, pack->bytes)) return false;
      if (!ge::vfs::read_zip(pack->bytes, &pack->zip, &error)) {
        pack->zip = {};
        if (!ge::vfs::read_pak(pack->bytes, &pack->pak, &error)) pack->pak = {};
      }
    }
    if (const ge::vfs::PakEntry* e = ge::vfs::pak_find(pack->pak, name); e != nullptr) {
      const std::span<const uint8_t> file = ge::vfs::pak_file(pack->bytes, *e);
      out.assign(file.begin(), file.end());
      return true;
    }
    for (const ge::vfs::ZipEntry& entry : pack->zip.entries) {
      if (entry.name != name) continue;
      std::vector<uint8_t> bytes;
      if (!ge::vfs::zip_unpack(pack->bytes, entry, &bytes, &error)) return false;
      out.assign(bytes.begin(), bytes.end());
      return true;
    }
    return false;
  };
}

namespace {

// THE ITEMS OF ANOTHER GAME'S MAP AS QUAKE III ARENA'S: each item the map's game reads takes the
// Quake III Arena item of its role, dropped where none has it, its floor's middle kept where it
// was (a Quake III Arena item is a box 15 each way about its origin) and a unit above it; and a
// teleporter's landing by Quake III Arena's name.
bool dressed_in_q3(std::string_view text, std::string_view game, std::string& out,
                   std::string& error) {
  namespace pf = shooters_edge::profiles;
  const ge::classic::GameItems* from = pf::game_items(game);
  std::vector<ge::progs::EntityBlock> blocks;
  const std::string owned(text);
  if (from == nullptr || !ge::progs::parse_entity_text(owned.c_str(), blocks, error)) return false;
  out.clear();
  for (ge::progs::EntityBlock& b : blocks) {
    std::string* cls = nullptr;
    std::string* flags = nullptr;
    std::string* origin = nullptr;
    for (auto& [k, v] : b.pairs) {
      if (k == "classname") cls = &v;
      if (k == "spawnflags") flags = &v;
      if (k == "origin") origin = &v;
    }
    // Quake's teleporter's landing is Quake III Arena's by its own name.
    if (cls != nullptr && *cls == "info_teleport_destination") *cls = "misc_teleporter_dest";
    if (cls != nullptr) {
      const int32_t bits = flags != nullptr ? std::atoi(flags->c_str()) : 0;
      const ge::classic::ItemSwap swap =
          ge::classic::swap_item(*from, ge::classic::kQ3GameItems, *cls, bits);
      if (swap.known && swap.becomes.empty()) continue;
      if (swap.known) {
        const float* foot = pf::item_foot(game, *cls);
        float at[3] = {0, 0, 0};
        if (origin != nullptr && foot != nullptr &&
            std::sscanf(origin->c_str(), "%f %f %f", &at[0], &at[1], &at[2]) == 3) {
          char place[96];
          std::snprintf(place, sizeof place, "%g %g %g", double(at[0] + foot[0]),
                        double(at[1] + foot[1]), double(at[2] + foot[2] + 15 + pf::kFootLift));
          *origin = place;
        }
        *cls = std::string(swap.becomes);
      }
    }
    out += "{\n";
    for (const auto& [k, v] : b.pairs) {
      out += '"';
      out += k;
      out += "\" \"";
      out += v;
      out += "\"\n";
    }
    out += "}\n";
  }
  return true;
}

}  // namespace

bool match_map(gl::Lab& lab, sv::MapSpec& spec) {
  std::string error;
  const std::string pack_path = lab.arg("pack"), name = lab.arg("map");
  if (pack_path.empty()) {
    const std::shared_ptr<sv::Q3ScenarioHall> hall = sv::q3_scenario_hall(&error);
    if (hall == nullptr) {
      lab.fail("the hall did not build: " + error, "next: read the reason above. Skill: brush.");
      return false;
    }
    spec.name = "hall";
    spec.entities = std::string(sv::q3_scenario_entities());
    spec.brushes = std::shared_ptr<const br::Map>(hall, &hall->map);
    return true;
  }
  // The map from the pack, or from the packs under it (`--files`, a classic game's later packs).
  const std::string entry_name = "maps/" + name + ".bsp";
  std::string file;
  if (!packs_reader(pack_path, lab.arg("files"))(entry_name, file)) {
    lab.fail("the packs hold no " + entry_name,
             "next: pass --pack=<the game's first pack> (and --files=<its later packs>) and "
             "--map=<a map in them, such as q3dm17>");
    return false;
  }
  auto map = std::make_shared<br::Map>();
  const std::vector<uint8_t> bytes(file.begin(), file.end());
  if (!br::read_bsp(bytes, map.get(), &error)) {
    lab.fail(entry_name + " does not read: " + error,
             "next: check the pack against its checksum. Skill: brush.");
    return false;
  }
  // A map that keeps no brushes (Quake's) is given its tree's cells as brushes, as classic remix
  // gives them to rules that trace brushes.
  if (map->brushes.empty()) br::cells_as_brushes(*map);
  spec.name = name;
  spec.brushes = map;
  // Another game's map gets Quake III Arena's items in place of its own, by their shared roles.
  if (map->family != br::Family::v46 &&
      !dressed_in_q3(map->entity_text, map->family == br::Family::v38 ? "q2" : "q1", spec.entities,
                     error)) {
    lab.fail(entry_name + "'s entities do not read: " + error,
             "next: read the entity text's parse error. Skill: shooter.");
    return false;
  }
  return true;
}

Plan plan_of(const br::Map& map) {
  Plan p;
  const br::Model& world = map.models[0];
  for (int k = 0; k < 2; ++k) {
    p.lo[k] = world.mins[k];
    p.hi[k] = world.maxs[k];
  }
  const double wide = std::max(p.hi[0] - p.lo[0], p.hi[1] - p.lo[1]);
  p.scale = wide > 0 ? 900.0 / wide : 1;
  const int w = static_cast<int>((p.hi[0] - p.lo[0]) * p.scale) + 2 * p.pad;
  const int h = static_cast<int>((p.hi[1] - p.lo[1]) * p.scale) + 2 * p.pad;
  const float none = -1e9f;
  std::vector<float> top(static_cast<size_t>(w) * static_cast<size_t>(h), none);
  for (uint32_t s = world.first_surface; s < world.first_surface + world.surface_count; ++s) {
    const br::Surface& surface = map.surfaces[s];
    if (surface.kind == br::SurfaceKind::sky) continue;
    for (uint32_t t = surface.first; t + 2 < surface.first + surface.count; t += 3) {
      const float* a = map.vertices[map.indices[t]].pos;
      const float* b = map.vertices[map.indices[t + 1]].pos;
      const float* c = map.vertices[map.indices[t + 2]].pos;
      const double ax = p.px(a[0]), ay = p.py(a[1]), bx = p.px(b[0]), by = p.py(b[1]),
                   cx = p.px(c[0]), cy = p.py(c[1]);
      const double area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay);
      if (std::fabs(area) < 1e-6) continue;  // edge on from above
      // Only faces that look up: a floor's normal, not a ceiling's.
      const double nz = double(b[0] - a[0]) * (c[1] - a[1]) - double(c[0] - a[0]) * (b[1] - a[1]);
      const double ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
      const double vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
      const double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz;
      const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
      if (len <= 0 || std::fabs(nz) / len < 0.5) continue;
      const int x0 = std::max(0, static_cast<int>(std::floor(std::min({ax, bx, cx}))));
      const int x1 = std::min(w - 1, static_cast<int>(std::ceil(std::max({ax, bx, cx}))));
      const int y0 = std::max(0, static_cast<int>(std::floor(std::min({ay, by, cy}))));
      const int y1 = std::min(h - 1, static_cast<int>(std::ceil(std::max({ay, by, cy}))));
      for (int y = y0; y <= y1; ++y)
        for (int x = x0; x <= x1; ++x) {
          const double qx = x + 0.5, qy = y + 0.5;
          const double wa = ((bx - qx) * (cy - qy) - (cx - qx) * (by - qy)) / area;
          const double wb = ((cx - qx) * (ay - qy) - (ax - qx) * (cy - qy)) / area;
          const double wc = 1 - wa - wb;
          if (wa < 0 || wb < 0 || wc < 0) continue;
          const auto z = static_cast<float>(wa * a[2] + wb * b[2] + wc * c[2]);
          float& kept =
              top[static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x)];
          kept = std::max(kept, z);
        }
    }
  }
  float low = 1e9f, high = -1e9f;
  for (const float z : top)
    if (z > none) {
      low = std::min(low, z);
      high = std::max(high, z);
    }
  p.picture = gl::create_picture(w, h, gl::Rgba{14, 20, 30, 255});
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const size_t at = static_cast<size_t>(y) * static_cast<size_t>(w) + static_cast<size_t>(x);
      if (top[at] <= none) continue;
      const float share = high > low ? (top[at] - low) / (high - low) : 0.5f;
      float shade = 70 + 120 * share;
      const float beside = x + 1 < w ? top[at + 1] : none;
      const float below = y + 1 < h ? top[at + static_cast<size_t>(w)] : none;
      if (beside <= none || below <= none || std::fabs(beside - top[at]) > 12 ||
          std::fabs(below - top[at]) > 12)
        shade *= 0.45f;  // a drop or a wall's foot
      const auto v = static_cast<uint8_t>(shade);
      gl::set_pixel(p.picture, x, y, gl::Rgba{v, v, static_cast<uint8_t>(shade * 0.92f), 255});
    }
  return p;
}

}  // namespace shooters_edge::labs
