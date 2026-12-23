// The brush tool (tool.hpp): info, ents and check as JSON.
//
// ge:summary The brush tool's commands: counts, entities near a point, liquids, a slice, check
// ge:keywords brush bsp tool info ents check json search-path near liquids slice deepest map-pack
// ge:keywords lids haze-lids floor-over-liquid
// ge:skill brush agent-interface
// ge:test tests/brush_tool_test.cpp
#include "brush/tool.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "brush/anim.hpp"
#include "brush/compile/compile.hpp"
#include "brush/compile/import.hpp"
#include "brush/compile/library.hpp"
#include "brush/compile/map_text.hpp"
#include "brush/compile/plan.hpp"
#include "brush/jpeg.hpp"
#include "brush/material.hpp"
#include "brush/read.hpp"
#include "brush/survey.hpp"
#include "brush/trace.hpp"
#include "vfs/map_pack.hpp"
#include "vfs/search.hpp"

namespace ge::brush {
namespace {

std::string esc(const std::string& s) {
  std::string out = "\"";
  for (char c : s) {
    switch (c) {
      case '"':
        out += "\\\"";
        break;
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      case '\t':
        out += "\\t";
        break;
      default:
        if (static_cast<unsigned char>(c) < 0x20) {
          char buf[8];
          std::snprintf(buf, sizeof buf, "\\u%04x", c);
          out += buf;
        } else {
          out += c;
        }
    }
  }
  return out + "\"";
}

struct Args {
  std::string command;
  std::vector<std::string> words;
  std::string root, game, klass;
  std::string out_path, textures;  // import's .map, export's .bsp; export's pictures
  std::string cases;               // trace's queries
  std::string rules;               // trace's rules: empty the map's own
  bool patches = false;            // trace: the patches' solids instead of queries
  std::string pictures, videos;    // material: files listing the pictures and videos that exist
  std::string name;                // material: the one material to print
  bool no_join = false,
       no_add = false;  // material: the first two stages kept apart; adds kept apart
  int version = 29;     // export's family
  bool near = false, deepest = false, no_light = false;
  bool lids =
      false;  // liquids, check: the spots of each liquid with a floor or a mover close over it
  float at[3] = {};
  double radius = 256, step = 0, plane = 0;
  int hull = 0;  // slice: 0 the drawn leaves, 1..3 a clip hull
  int axis = -1;
};

bool number(const std::string& s, double* v) {
  char* end = nullptr;
  *v = std::strtod(s.c_str(), &end);
  return !s.empty() && end && *end == '\0' && std::isfinite(*v);
}

std::string num(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.6g", v);
  return buf;
}

std::string vec(const float v[3]) {
  return "[" + num(v[0]) + "," + num(v[1]) + "," + num(v[2]) + "]";
}

bool parse(int argc, const char* const* argv, Args* a, std::string* bad) {
  if (argc < 2) {
    *bad = "no command";
    return false;
  }
  a->command = argv[1];
  for (int i = 2; i < argc; ++i) {
    const std::string s = argv[i];
    if (s.rfind("--root=", 0) == 0) {
      a->root = s.substr(7);
    } else if (s.rfind("--game=", 0) == 0) {
      a->game = s.substr(7);
    } else if (s.rfind("--class=", 0) == 0) {
      a->klass = s.substr(8);
    } else if (s.rfind("--near=", 0) == 0) {
      double v[3];
      if (std::sscanf(s.c_str() + 7, "%lf,%lf,%lf", &v[0], &v[1], &v[2]) != 3) {
        *bad = "--near takes x,y,z in map units, as " + s + " does not";
        return false;
      }
      for (int k = 0; k < 3; ++k) a->at[k] = float(v[k]);
      a->near = true;
    } else if (s.rfind("--radius=", 0) == 0) {
      if (!number(s.substr(9), &a->radius) || a->radius < 0) {
        *bad = "--radius takes a distance in map units, as " + s + " does not";
        return false;
      }
    } else if (s.rfind("--hull=", 0) == 0) {
      double h = 0;
      if (!number(s.substr(7), &h) || (h != 0 && h != 1 && h != 2 && h != 3)) {
        *bad = "--hull takes 0 (the drawn leaves), 1, 2 or 3 (a clip hull), as " + s + " does not";
        return false;
      }
      a->hull = int(h);
    } else if (s.rfind("--step=", 0) == 0) {
      if (!number(s.substr(7), &a->step) || a->step <= 0) {
        *bad = "--step takes a cell size in map units above 0, as " + s + " does not";
        return false;
      }
    } else if (s.size() > 4 && s[0] == '-' && s[1] == '-' && s[2] >= 'x' && s[2] <= 'z' &&
               s[3] == '=') {
      if (a->axis >= 0 || !number(s.substr(4), &a->plane)) {
        *bad = "slice takes one plane, --x=, --y= or --z= a coordinate in map units";
        return false;
      }
      a->axis = s[2] - 'x';
    } else if (s == "--deepest") {
      a->deepest = true;
    } else if (s == "--lids") {
      a->lids = true;
    } else if (s.rfind("--out=", 0) == 0) {
      a->out_path = s.substr(6);
    } else if (s.rfind("--textures=", 0) == 0) {
      a->textures = s.substr(11);
    } else if (s.rfind("--cases=", 0) == 0) {
      a->cases = s.substr(8);
    } else if (s.rfind("--rules=", 0) == 0) {
      a->rules = s.substr(8);
      if (a->rules != "q2" && a->rules != "q3" && a->rules != "rtcw-single" &&
          a->rules != "rtcw-multi") {
        *bad =
            "--rules takes q2 or q3 (trace: the game whose collision rules trace the map), or "
            "q3, rtcw-single or rtcw-multi (material: the rules the scripts are read by), as " +
            s + " does not";
        return false;
      }
    } else if (s == "--patches") {
      a->patches = true;
    } else if (s.rfind("--pictures=", 0) == 0) {
      a->pictures = s.substr(11);
    } else if (s.rfind("--videos=", 0) == 0) {
      a->videos = s.substr(9);
    } else if (s.rfind("--name=", 0) == 0) {
      a->name = s.substr(7);
    } else if (s == "--no-join") {
      a->no_join = true;
    } else if (s == "--no-add") {
      a->no_add = true;
    } else if (s == "--no-light") {
      a->no_light = true;
    } else if (s.rfind("--version=", 0) == 0) {
      double v = 0;
      if (!number(s.substr(10), &v) || (v != 29 && v != 38)) {
        *bad = "--version takes 29 or 38, the family the map is built in, as " + s + " does not";
        return false;
      }
      a->version = int(v);
    } else if (s.rfind("--", 0) == 0) {
      *bad = "unknown flag " + s;
      return false;
    } else {
      a->words.push_back(s);
    }
  }
  return true;
}

int fail(std::ostream& out, int code, const std::string& error) {
  out << "{\"ok\":false,\"error\":" << esc(error) << "}\n";
  return code;
}

bool mount(const Args& a, vfs::SearchPath* sp, std::string* error) {
  size_t at = 0;
  while (at <= a.game.size()) {
    size_t end = a.game.find(',', at);
    if (end == std::string::npos) end = a.game.size();
    const std::string g = a.game.substr(at, end - at);
    if (!g.empty() && !vfs::add_game(sp, a.root, g, error)) return false;
    at = end + 1;
  }
  return true;
}

// The map `map_file` ("maps/2forts5.bsp") read out of its MAP PACK (engine/vfs/map_pack.hpp):
// the archive beside where the map would be (`maps/2forts5.pak`, `.pk3`, every ending a pack may
// have, the first first), a loose file or an archive's entry on the search path. `*pack` names the
// pack read. False when no such pack holds the map.
bool from_map_pack(const vfs::SearchPath& sp, const std::string& map_file,
                   std::vector<uint8_t>* bytes, std::string* pack) {
  for (const std::string_view ending : vfs::kMapPackEndings) {
    const std::string name = vfs::map_pack_name(map_file, ending);
    const vfs::FileRef* f = name.empty() ? nullptr : vfs::find(sp, name);
    std::vector<uint8_t> held;
    std::string why;
    if (f == nullptr || !vfs::read(sp, *f, &held, &why)) continue;
    vfs::SearchPath inside;
    if (!vfs::open_map_pack(name, std::move(held), map_file, &inside, &why)) continue;
    const vfs::FileRef* m = vfs::find(inside, map_file);
    if (m == nullptr || !vfs::read(inside, *m, bytes, &why)) continue;
    *pack = name;
    return true;
  }
  return false;
}

// The map's bytes: a name on the search path when --root is given (out of its map pack when no
// mounted file holds it), else a file.
bool load(const Args& a, const std::string& name, std::vector<uint8_t>* bytes, std::string* error) {
  if (!a.root.empty()) {
    vfs::SearchPath sp;
    if (!mount(a, &sp, error)) return false;
    const vfs::FileRef* f = vfs::find(sp, name);
    // A bare name is a map under maps/: `dm4` is maps/dm4.bsp.
    const std::string map_file =
        name.find('/') == std::string::npos ? "maps/" + name + ".bsp" : name;
    if (!f && map_file != name) f = vfs::find(sp, map_file);
    if (f) return vfs::read(sp, *f, bytes, error);
    std::string folded = map_file;
    for (char& c : folded) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    std::string pack;
    if (from_map_pack(sp, folded, bytes, &pack)) return true;
    *error = name + " is not on the search path; next: `check` lists the maps it holds";
    return false;
  }
  std::ifstream in(name, std::ios::binary);
  if (!in) {
    *error = "cannot open " + name + "; next: pass a map file, or --root and --game";
    return false;
  }
  bytes->assign(std::istreambuf_iterator<char>(in), {});
  return true;
}

std::string counts(const Map& m) {
  size_t clusters = size_t(m.clusters);
  std::string s = "\"family\":" + esc(family_name(m.family));
  const auto n = [&](const char* k, size_t v) {
    s += ",\"" + std::string(k) + "\":" + std::to_string(v);
  };
  n("vertices", m.vertices.size());
  n("triangles", m.indices.size() / 3);
  n("surfaces", m.surfaces.size());
  n("textures", m.textures.size());
  n("lightmaps", m.lightmaps.size());
  n("leaves", m.leaves.size());
  n("clusters", clusters);
  n("models", m.models.size());
  n("clip_nodes", m.clip_nodes.size());
  n("entities", m.entities.size());
  n("bspx_lumps", m.bspx.size());
  return s;
}

int info(const Args& a, std::ostream& out) {
  if (a.words.size() != 1) return fail(out, 2, "info takes one map");
  std::vector<uint8_t> bytes;
  std::string error;
  if (!load(a, a.words[0], &bytes, &error)) return fail(out, 1, error);
  Map m;
  if (!read_bsp(bytes, &m, &error)) return fail(out, 1, a.words[0] + ": " + error);
  out << "{\"ok\":true,\"map\":" << esc(a.words[0]) << "," << counts(m);
  const TextureAnims anims = build_texture_anims(m);
  out << ",\"texture_sequences\":[";
  for (size_t i = 0; i < anims.sets.size(); ++i) {
    const TextureSet& t = anims.sets[i];
    out << (i ? "," : "") << "{\"name\":" << esc(t.name) << ",\"kind\":\""
        << (t.random ? "random" : "cycle") << "\",\"frames\":" << t.frames.size()
        << ",\"alternate\":" << t.alt.size() << "}";
  }
  out << "],\"notes\":[";
  for (size_t i = 0; i < anims.notes.size(); ++i) out << (i ? "," : "") << esc(anims.notes[i]);
  out << "],\"bspx\":[";
  for (size_t i = 0; i < m.bspx.size(); ++i) {
    out << (i ? "," : "") << "{\"name\":" << esc(m.bspx[i].name)
        << ",\"bytes\":" << m.bspx[i].bytes.size() << "}";
  }
  out << "]}\n";
  return 0;
}

// The map named by the command's one word, read; false with the answer printed.
bool open_map(const Args& a, const char* command, Map* m, std::ostream& out, int* code) {
  if (a.words.size() != 1) {
    *code = fail(out, 2, std::string(command) + " takes one map");
    return false;
  }
  std::vector<uint8_t> bytes;
  std::string error;
  if (!load(a, a.words[0], &bytes, &error)) {
    *code = fail(out, 1, error);
    return false;
  }
  if (!read_bsp(bytes, m, &error)) {
    *code = fail(out, 1, a.words[0] + ": " + error);
    return false;
  }
  return true;
}

int ents(const Args& a, std::ostream& out) {
  Map m;
  int code = 0;
  if (!open_map(a, "ents", &m, out, &code)) return code;
  struct Hit {
    size_t index;
    double distance;
    float mins[3], maxs[3];
    bool brush;
  };
  std::vector<Hit> hits;
  for (size_t i = 0; i < m.entities.size(); ++i) {
    const Entity& e = m.entities[i];
    if (!a.klass.empty() && !glob_match(a.klass, e.get("classname"))) continue;
    Hit h{i, 0, {}, {}, false};
    if (entity_place(m, e, h.mins, h.maxs)) {
      h.brush = h.mins[0] != h.maxs[0] || h.mins[1] != h.maxs[1] || h.mins[2] != h.maxs[2];
      h.distance = box_distance(h.mins, h.maxs, a.at);
    } else if (a.near) {
      continue;
    }
    if (a.near && h.distance > a.radius) continue;
    hits.push_back(h);
  }
  if (a.near) {
    std::stable_sort(hits.begin(), hits.end(),
                     [](const Hit& x, const Hit& y) { return x.distance < y.distance; });
  }
  out << "{\"ok\":true,\"map\":" << esc(a.words[0]);
  if (a.near) out << ",\"near\":" << vec(a.at) << ",\"radius\":" << num(a.radius);
  out << ",\"entities\":[";
  for (size_t j = 0; j < hits.size(); ++j) {
    const Hit& h = hits[j];
    out << (j ? "," : "") << "{\"index\":" << h.index;
    if (a.near) out << ",\"distance\":" << num(h.distance);
    if (h.brush) out << ",\"mins\":" << vec(h.mins) << ",\"maxs\":" << vec(h.maxs);
    for (const auto& [k, v] : m.entities[h.index].pairs) out << "," << esc(k) << ":" << esc(v);
    out << "}";
  }
  out << "]}\n";
  return 0;
}

// The narrowest pool `liquids --deepest` takes: a standing figure's width, in map units.
constexpr float kEyeRoom = 32;

// THE LIDS OVER A LIQUID (`--lids`): its top sampled kLidStep units apart, each spot that is the
// liquid itself asked what lies within kLidReach over it (the height a haze over slime or a mist
// over water stands, 1.6 m): `floored`, the world's solid (a floor, a grate or a walkway laid over
// the liquid); `moved`, a brush model's underside (a door, a bridge or a platform, where the map
// built it). The places the air over the liquid has to be held under something.
constexpr float kLidStep = 8, kLidReach = 64;

struct Lids {
  size_t spots = 0, floored = 0, moved = 0;
};

// Each brush model a map's entities place (`model "*n"`), as its box in map units.
std::vector<std::array<float, 6>> model_boxes(const Map& m) {
  std::vector<std::array<float, 6>> out;
  for (const Entity& e : m.entities) {
    for (const auto& [k, v] : e.pairs) {
      if (k != "model" || v.size() < 2 || v[0] != '*') continue;
      const unsigned long n = std::strtoul(v.c_str() + 1, nullptr, 10);
      if (n == 0 || n >= m.models.size()) continue;
      const Model& md = m.models[n];
      out.push_back({md.mins[0], md.mins[1], md.mins[2], md.maxs[0], md.maxs[1], md.maxs[2]});
    }
  }
  return out;
}

Lids lids_of(const Map& m, const LiquidBody& b, const std::vector<std::array<float, 6>>& boxes) {
  Lids l;
  const double up[3] = {0, 0, 1};
  const float top = b.maxs[2];
  const int ny = static_cast<int>((b.maxs[1] - b.mins[1]) / kLidStep);
  const int nx = static_cast<int>((b.maxs[0] - b.mins[0]) / kLidStep);
  for (int j = 0; j < ny; ++j) {
    const float y = b.mins[1] + kLidStep * (static_cast<float>(j) + 0.5f);
    for (int i = 0; i < nx; ++i) {
      const float x = b.mins[0] + kLidStep * (static_cast<float>(i) + 0.5f);
      const float in[3] = {x, y, top - 1};
      if (cell_at(m, in) != b.kind) continue;
      ++l.spots;
      const double from[3] = {x, y, top + 1};
      if (march(m, from, up, kLidReach, 2) == Cell::solid) ++l.floored;
      for (const auto& box : boxes) {
        if (x >= box[0] && x <= box[3] && y >= box[1] && y <= box[4] && box[2] >= top - 1 &&
            box[2] <= top + kLidReach) {
          ++l.moved;
          break;
        }
      }
    }
  }
  return l;
}

std::string lids_json(const Lids& l) {
  return "\"lids\":{\"spots\":" + std::to_string(l.spots) +
         ",\"floored\":" + std::to_string(l.floored) + ",\"moved\":" + std::to_string(l.moved) +
         "}";
}

// A map's lids over every lava and slime body, and over its water (the mist over pools).
std::string map_lids_json(const Map& m) {
  const std::vector<std::array<float, 6>> boxes = model_boxes(m);
  Lids hot, water;
  for (const LiquidBody& b : liquid_bodies(m)) {
    const Lids l = lids_of(m, b, boxes);
    Lids& sum = b.kind == Cell::water ? water : hot;
    sum.spots += l.spots, sum.floored += l.floored, sum.moved += l.moved;
  }
  std::string s = lids_json(hot);
  s.replace(1, 4, "lava_slime_lids");
  std::string w = lids_json(water);
  w.replace(1, 4, "water_lids");
  return s + "," + w;
}

int liquids(const Args& a, std::ostream& out) {
  Map m;
  int code = 0;
  if (!open_map(a, "liquids", &m, out, &code)) return code;
  std::vector<LiquidBody> bodies = liquid_bodies(m);
  if (a.deepest && bodies.size() > 1) {
    // The deepest an eye fits in: a slab narrower than a figure is a window, not a pool.
    size_t pick = 0;
    while (pick < bodies.size() && bodies[pick].narrowest() < kEyeRoom) ++pick;
    bodies = {bodies[pick < bodies.size() ? pick : 0]};
  }
  out << "{\"ok\":true,\"map\":" << esc(a.words[0]) << ",\"liquids\":[";
  for (size_t i = 0; i < bodies.size(); ++i) {
    const LiquidBody& b = bodies[i];
    out << (i ? "," : "") << "{\"kind\":\"" << cell_name(b.kind) << "\",\"mins\":" << vec(b.mins)
        << ",\"maxs\":" << vec(b.maxs) << ",\"depth\":" << num(b.depth())
        << ",\"narrowest\":" << num(b.narrowest()) << ",\"leaves\":" << b.leaves;
    if (a.lids) out << "," << lids_json(lids_of(m, b, model_boxes(m)));
    out << "}";
  }
  out << "]";
  if (bodies.empty()) out << ",\"notes\":[\"no leaf holds water, slime or lava\"]";
  out << "}\n";
  return 0;
}

int slice(const Args& a, std::ostream& out) {
  if (a.axis < 0) return fail(out, 2, "slice needs a plane: --x=, --y= or --z= in map units");
  Map m;
  int code = 0;
  if (!open_map(a, "slice", &m, out, &code)) return code;
  Slice s;
  std::string error;
  if (!slice_map(m, a.axis, a.plane, a.step, &s, &error, 400, a.near ? a.at : nullptr, a.radius,
                 a.hull))
    return fail(out, 1, error);
  const char* axes = "xyz";
  out << "{\"ok\":true,\"map\":" << esc(a.words[0]) << ",\"plane\":\"" << axes[s.axis] << "="
      << num(s.at) << "\",\"hull\":" << a.hull << ",\"step\":" << num(s.step) << ",\"columns\":\""
      << axes[s.u_axis] << "\",\"rows\":\"" << axes[s.v_axis] << "\",\"first_column\":" << num(s.u0)
      << ",\"first_row\":" << num(s.v0)
      << ",\"legend\":{\".\":\"empty\",\"#\":\"solid\",\"~\":\"water\",\"%\":\"slime\","
         "\"!\":\"lava\",\"^\":\"sky\"},\"grid\":[";
  for (size_t r = 0; r < s.rows.size(); ++r) out << (r ? "," : "") << esc(s.rows[r]);
  out << "]}\n";
  return 0;
}

int check(const Args& a, std::ostream& out) {
  if (a.root.empty() || a.game.empty())
    return fail(out, 2, "check needs --root=<dir> and --game=<name>");
  vfs::SearchPath sp;
  std::string error;
  if (!mount(a, &sp, &error)) return fail(out, 1, error);
  size_t read = 0, refused = 0;
  std::string maps;
  std::set<std::string> packed;  // maps read out of their packs, each once
  for (const vfs::Listed& l : vfs::list(sp)) {
    const std::string name(l.name);
    std::vector<uint8_t> bytes;
    std::string pack;
    bool ok = false;
    std::string map = name;
    if (name.size() >= 4 && name.compare(name.size() - 4, 4, ".bsp") == 0) {
      ok = vfs::read(sp, l.ref, &bytes, &error);
    } else {
      // A map pack in the maps folder whose map nothing mounted holds: its map, read out of it.
      std::string stem(vfs::map_pack_stem(name));
      for (char& c : stem) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
      if (!stem.starts_with("maps/") || stem.find('/', 5) != std::string::npos) continue;
      map = stem + ".bsp";
      if (vfs::find(sp, map) != nullptr || !packed.insert(map).second) continue;
      if (!from_map_pack(sp, map, &bytes, &pack)) {
        packed.erase(map);
        continue;  // an archive that holds no such map is no map pack
      }
      ok = true;
    }
    Map m;
    ok = ok && read_bsp(bytes, &m, &error);
    maps += std::string(maps.empty() ? "" : ",") + "{\"map\":" + esc(map) +
            (pack.empty() ? "" : ",\"pack\":" + esc(pack)) +
            (ok ? "," + counts(m) + (a.lids ? "," + map_lids_json(m) : "")
                : ",\"error\":" + esc(error)) +
            "}";
    ok ? ++read : ++refused;
  }
  out << "{\"ok\":" << (refused ? "false" : "true") << ",\"read\":" << read
      << ",\"refused\":" << refused << ",\"maps\":[" << maps << "]";
  if (refused)
    out << ",\"error\":" << esc(std::to_string(refused) + " maps were refused; each names why");
  out << "}\n";
  return refused ? 1 : 0;
}

// The map as the editors' text (compile/import.hpp, map_text.hpp), written to --out.
int import_cmd(const Args& a, std::ostream& out) {
  Map m;
  int code = 0;
  if (!open_map(a, "import", &m, out, &code)) return code;
  mapc::Source src;
  mapc::ImportReport rep;
  std::string error;
  if (!mapc::import_map(m, &src, &rep, &error)) return fail(out, 1, error);
  const std::string text = mapc::write_map_text(src);
  std::string path = a.out_path;
  if (path.empty()) {
    const std::string& w = a.words[0];
    const size_t slash = w.find_last_of('/'), dot = w.rfind('.');
    path = w.substr(slash == std::string::npos ? 0 : slash + 1,
                    dot == std::string::npos || (slash != std::string::npos && dot < slash)
                        ? std::string::npos
                        : dot - (slash == std::string::npos ? 0 : slash + 1)) +
           ".map";
  }
  std::ofstream f(path, std::ios::binary);
  if (!f) return fail(out, 1, "cannot write " + path + "; next: pass --out=<a writable file>");
  f << text;
  out << "{\"ok\":true,\"map\":" << esc(a.words[0]) << ",\"family\":" << esc(family_name(m.family))
      << ",\"out\":" << esc(path) << ",\"entities\":" << src.entities.size()
      << ",\"brushes\":" << rep.brushes << ",\"sides\":" << rep.sides
      << ",\"textured_sides\":" << rep.textured_sides << ",\"models\":" << rep.models
      << ",\"bytes\":" << text.size() << "}\n";
  return 0;
}

// The editors' text or a plan built into a map (compile/compile.hpp), written to --out.
int export_cmd(const Args& a, std::ostream& out) {
  if (a.words.size() != 1) return fail(out, 2, "export takes one .map or .plan file");
  const std::string& in = a.words[0];
  std::ifstream f(in, std::ios::binary);
  if (!f) return fail(out, 1, "cannot open " + in + "; next: check the path");
  const std::string text{std::istreambuf_iterator<char>(f), {}};
  mapc::Source src;
  std::string error;
  const bool plan = in.size() > 5 && in.compare(in.size() - 5, 5, ".plan") == 0;
  if (!(plan ? mapc::read_plan(text, &src, &error) : mapc::read_map_text(text, &src, &error)))
    return fail(out, 1, in + ":\n" + error);
  mapc::CompileOptions opt;
  opt.light = !a.no_light;
  opt.version = a.version;
  mapc::TextureLibrary lib;
  if (!a.textures.empty()) {
    if (!mapc::load_texture_library(a.textures, &lib, &error)) return fail(out, 1, error);
    opt.textures = mapc::finder_of(lib);
  }
  std::vector<uint8_t> bytes;
  mapc::CompileReport rep;
  if (!mapc::compile_map(src, opt, &bytes, &rep, &error))
    return fail(
        out, 1,
        in + ": " + error +
            (rep.leaked ? "; next: seal the gap and export again" : "; next: fix the source"));
  std::string path = a.out_path;
  if (path.empty()) {
    const size_t dot = in.rfind('.');
    path = (dot == std::string::npos ? in : in.substr(0, dot)) + ".bsp";
  }
  std::ofstream o(path, std::ios::binary);
  if (!o) return fail(out, 1, "cannot write " + path + "; next: pass --out=<a writable file>");
  o.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  out << "{\"ok\":true,\"source\":" << esc(in) << ",\"out\":" << esc(path)
      << ",\"version\":" << a.version << ",\"bytes\":" << bytes.size()
      << ",\"brushes\":" << rep.brushes << ",\"faces\":" << rep.faces
      << ",\"leaves\":" << rep.leaves << ",\"models\":" << rep.models
      << ",\"textures\":" << rep.textures << ",\"textures_found\":" << rep.textures_found
      << ",\"warnings\":" << rep.warnings.size() << "}\n";
  return 0;
}

uint32_t float_bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}

// `n` words of eight hex digits from `*at` on, each read as its bits.
bool hex_words(const char** at, uint32_t* w, int n) {
  for (int i = 0; i < n; ++i) {
    char* end = nullptr;
    const unsigned long v = std::strtoul(*at, &end, 16);
    if (end == *at || v > 0xfffffffful) return false;
    w[i] = uint32_t(v);
    *at = end;
  }
  return true;
}

// Every patch's solid as lines: `P` its surface, plane and facet counts and bounds, a `p` a plane
// (normal, distance, sign bits), an `f` a facet (its plane, its borders each with its side).
void write_patches(const Map& m, std::FILE* o) {
  for (size_t i = 0; i < m.patch_solids.size(); ++i) {
    const PatchSolid& s = m.patch_solids[i];
    std::fprintf(o, "P %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",
                 unsigned(m.patch_grids[i].surface), unsigned(s.planes.size()),
                 unsigned(s.facets.size()), float_bits(s.lo[0]), float_bits(s.lo[1]),
                 float_bits(s.lo[2]), float_bits(s.hi[0]), float_bits(s.hi[1]),
                 float_bits(s.hi[2]));
    for (const PatchPlane& p : s.planes)
      std::fprintf(o, "p %08x %08x %08x %08x %08x\n", float_bits(p.n[0]), float_bits(p.n[1]),
                   float_bits(p.n[2]), float_bits(p.d), unsigned(p.signbits));
    for (const PatchFacet& f : s.facets) {
      std::fprintf(o, "f %08x %08x", unsigned(f.plane), unsigned(f.borders));
      for (int k = 0; k < f.borders; ++k)
        std::fprintf(o, " %08x %x", unsigned(f.border[k]), f.inward[k] ? 1 : 0);
      std::fprintf(o, "\n");
    }
  }
}

// The map's answers to a file of queries, every number a float's bits or an integer as eight hex
// digits, so an answer can be held to another by text. A line `T` is a sweep (start, end, mins,
// maxs: twelve floats; the mask; the model) and a line `C` the contents at a point (three floats;
// the model); what follows a `|` is not read. Each is written back with the answer after a `|`: a
// sweep's all solid and start solid, fraction, end, plane (normal, distance), surface flags and
// contents; a point's contents.
int trace_cmd(const Args& a, std::ostream& out) {
  if (a.out_path.empty() || (a.cases.empty() && !a.patches))
    return fail(out, 2,
                "trace needs --out=<file> and --cases=<file> of queries (or --patches for the "
                "patches' solids)");
  Map m;
  int code = 0;
  if (!open_map(a, "trace", &m, out, &code)) return code;
  if (m.brushes.empty())
    return fail(out, 1,
                a.words[0] +
                    " holds no brushes to trace (a version 38 or 46 map does); next: "
                    "slice --hull=1 shows a version 29 map's clip hull");
  std::FILE* o = std::fopen(a.out_path.c_str(), "w");
  if (!o)
    return fail(out, 1, "cannot write " + a.out_path + "; next: pass --out=<a writable file>");
  size_t sweeps = 0, points = 0, hits = 0, line_no = 0;
  TraceRules rules = map_rules(m.family);
  if (a.patches) {
    write_patches(m, o);
  } else {
    std::ifstream in(a.cases);
    if (!in) {
      std::fclose(o);
      return fail(out, 1,
                  "cannot open " + a.cases + "; next: pass --cases=<a file of T and C lines>");
    }
    BrushTracer tracer(m);
    if (a.rules == "q2" || a.rules == "q3")
      tracer.set_rules(a.rules == "q3" ? TraceRules::q3 : TraceRules::q2);
    rules = tracer.rules();
    std::string line;
    while (std::getline(in, line)) {
      ++line_no;
      if (line.empty() || line[0] == '#') continue;
      const char* at = line.c_str() + 1;
      uint32_t w[14];
      float f[12];
      const bool sweep = line[0] == 'T';
      if ((!sweep && line[0] != 'C') || !hex_words(&at, w, sweep ? 14 : 4) ||
          w[sweep ? 13 : 3] >= m.models.size()) {
        std::fclose(o);
        return fail(out, 1,
                    a.cases + " line " + std::to_string(line_no) +
                        " is not a query; next: write `T` and fourteen hex words (start, end, "
                        "mins, maxs, mask, model) or `C` and four (point, model), the model "
                        "below " +
                        std::to_string(m.models.size()));
      }
      std::memcpy(f, w, sweep ? 48 : 12);
      if (sweep) {
        const Trace t = tracer.trace(f, f + 3, f + 6, f + 9, int32_t(w[12]), w[13]);
        ++sweeps;
        hits += t.fraction < 1 ? 1 : 0;
        std::fprintf(o, "T");
        for (int k = 0; k < 14; ++k) std::fprintf(o, " %08x", w[k]);
        std::fprintf(o, " | %x %x %08x %08x %08x %08x %08x %08x %08x %08x %08x %08x\n",
                     t.all_solid ? 1 : 0, t.start_solid ? 1 : 0, float_bits(t.fraction),
                     float_bits(t.end[0]), float_bits(t.end[1]), float_bits(t.end[2]),
                     float_bits(t.plane.n[0]), float_bits(t.plane.n[1]), float_bits(t.plane.n[2]),
                     float_bits(t.plane.d), unsigned(t.flags), unsigned(t.contents));
      } else {
        ++points;
        std::fprintf(o, "C %08x %08x %08x %08x | %08x\n", w[0], w[1], w[2], w[3],
                     unsigned(tracer.contents(f, w[3])));
      }
    }
  }
  std::fclose(o);
  out << "{\"ok\":true,\"map\":" << esc(a.words[0]) << ",\"out\":" << esc(a.out_path)
      << ",\"rules\":\"" << (rules == TraceRules::q3 ? "q3" : "q2") << "\",\"sweeps\":" << sweeps
      << ",\"hits\":" << hits << ",\"points\":" << points
      << ",\"patches\":" << m.patch_solids.size() << "}\n";
  return 0;
}

// A file's bytes, whole; false when it cannot be opened.
// Every curved patch's drawn grid as text, a float as its 32 bits: `patch <face> <cols> <rows>`,
// the columns' levels of detail (`c`), the rows' (`r`), then a `v` line a vertex (place, texture
// and lightmap coordinates, normal, colour). To --out, so a grid can be held to another by text.
int grid_cmd(const Args& a, std::ostream& out) {
  Map m;
  int code = 0;
  if (!open_map(a, "grid", &m, out, &code)) return code;
  if (a.out_path.empty()) return fail(out, 2, "grid needs --out=<file>; next: pass one");
  std::FILE* o = std::fopen(a.out_path.c_str(), "w");
  if (!o)
    return fail(out, 1, "cannot write " + a.out_path + "; next: pass --out=<a writable file>");
  const auto bits = [](float f) { return unsigned(std::bit_cast<uint32_t>(f)); };
  size_t vertices = 0;
  for (const PatchGrid& g : m.patch_grids) {
    std::fprintf(o, "patch %u %u %u\nc", g.surface, unsigned(g.cols), unsigned(g.rows));
    for (uint32_t i = 0; i < g.cols; ++i) std::fprintf(o, " %08x", bits(m.patch_fine[g.fine + i]));
    std::fprintf(o, "\nr");
    for (uint32_t i = 0; i < g.rows; ++i) {
      std::fprintf(o, " %08x", bits(m.patch_fine[g.fine + g.cols + i]));
    }
    std::fprintf(o, "\n");
    for (uint32_t i = 0; i < uint32_t(g.cols) * g.rows; ++i) {
      const Vertex& v = m.vertices[g.mesh_vertex + i];
      const uint8_t* c = &m.vertex_rgba[size_t(g.mesh_vertex + i) * 4];
      std::fprintf(o, "v");
      for (const float x : v.pos) std::fprintf(o, " %08x", bits(x));
      for (const float x : v.st) std::fprintf(o, " %08x", bits(x));
      for (const float x : v.lm) std::fprintf(o, " %08x", bits(x));
      for (const float x : v.nrm) std::fprintf(o, " %08x", bits(x));
      std::fprintf(o, " %02x%02x%02x%02x\n", unsigned(c[0]), unsigned(c[1]), unsigned(c[2]),
                   unsigned(c[3]));
    }
    vertices += size_t(g.cols) * g.rows;
  }
  std::fclose(o);
  out << "{\"ok\":true,\"patches\":" << m.patch_grids.size() << ",\"vertices\":" << vertices
      << ",\"out\":" << esc(a.out_path) << "}\n";
  return 0;
}

bool file_bytes(const std::string& path, std::vector<uint8_t>* bytes) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return false;
  bytes->assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  return true;
}

// Picture files read as the game's textures are (a JPEG, a TGA or a PNG, told by the name's
// ending): each one's size and the FNV-1a hash of its RGBA bytes, so a decode can be held to
// another by text. With --out the lines go to that file (`<path> <width> <height> <hash>`, or
// `<path> refused <why>`) and the answer counts them.
int picture_cmd(const Args& a, std::ostream& out) {
  if (a.words.empty())
    return fail(out, 2,
                "picture needs a file; next: picture <file.jpg|.tga|.png>... [--out=<file>]");
  std::FILE* o = nullptr;
  if (!a.out_path.empty()) {
    o = std::fopen(a.out_path.c_str(), "w");
    if (!o)
      return fail(out, 1, "cannot write " + a.out_path + "; next: pass --out=<a writable file>");
  }
  size_t read = 0, refused = 0;
  std::string rows;
  for (const std::string& path : a.words) {
    std::vector<uint8_t> bytes;
    std::string why;
    std::optional<assets::Image> image;
    std::string ending = path.size() > 4 ? path.substr(path.size() - 4) : std::string();
    for (char& c : ending) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (!file_bytes(path, &bytes)) {
      why = "it cannot be opened";
    } else if (ending == ".tga") {
      image = assets::decode_tga(bytes, &why);
    } else if (ending == ".png") {
      image = assets::decode_png(bytes);
      if (!image) why = "it is not a PNG the reader takes";
    } else {
      image = decode_jpeg(bytes, &why);
    }
    char hash[24] = "";
    if (image) {
      uint64_t h = 0xcbf29ce484222325ull;
      for (uint8_t b : image->rgba) h = (h ^ b) * 0x100000001b3ull;
      std::snprintf(hash, sizeof(hash), "%016llx", static_cast<unsigned long long>(h));
      ++read;
    } else {
      ++refused;
    }
    if (o != nullptr) {
      if (image)
        std::fprintf(o, "%s %d %d %s\n", path.c_str(), image->width, image->height, hash);
      else
        std::fprintf(o, "%s refused %s\n", path.c_str(), why.c_str());
      continue;
    }
    rows += rows.empty() ? "" : ",";
    rows += "{\"file\":" + esc(path);
    if (image)
      rows += ",\"width\":" + std::to_string(image->width) +
              ",\"height\":" + std::to_string(image->height) + ",\"hash\":\"" + hash + "\"}";
    else
      rows += ",\"refused\":" + esc(why) + "}";
  }
  if (o != nullptr) std::fclose(o);
  out << "{\"ok\":true,\"read\":" << read << ",\"refused\":" << refused;
  if (o != nullptr)
    out << ",\"out\":" << esc(a.out_path);
  else
    out << ",\"pictures\":[" << rows << "]";
  out << "}\n";
  return 0;
}

// A file of names, one a line, folded to lower case and sorted; false when it cannot be opened.
bool name_list(const std::string& path, std::vector<std::string>* names) {
  std::ifstream in(path);
  if (!in) return false;
  for (std::string line; std::getline(in, line);) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
    for (char& c : line) c = char(std::tolower(static_cast<unsigned char>(c)));
    if (!line.empty()) names->push_back(line);
  }
  std::sort(names->begin(), names->end());
  return true;
}

bool listed(const std::vector<std::string>& names, std::string_view name) {
  std::string key(name);
  for (char& c : key) c = char(std::tolower(static_cast<unsigned char>(c)));
  return std::binary_search(names.begin(), names.end(), key);
}

// Material scripts read as a 46-family game reads them (material.hpp): the scripts in the order
// the game lists them, the first searched first. With --out every material's text goes to that
// file, sorted by name, so one reading is held to another by text; with --name one material's
// text is the answer; otherwise the counts and every refused material with its reason.
int material_cmd(const Args& a, std::ostream& out) {
  if (a.words.empty())
    return fail(out, 2,
                "material needs a script; next: material <file.shader>... [--name=<material>] "
                "[--pictures=<list>] [--videos=<list>] [--no-join] [--no-add] [--out=<file>] "
                "[--rules=q3|rtcw-single|rtcw-multi]");
  std::vector<ScriptFile> scripts;
  for (const std::string& path : a.words) {
    std::vector<uint8_t> bytes;
    if (!file_bytes(path, &bytes))
      return fail(out, 1, "cannot open " + path + "; next: pass the script's path on disk");
    const size_t slash = path.find_last_of("/\\");
    scripts.push_back({"scripts/" + path.substr(slash == std::string::npos ? 0 : slash + 1),
                       std::string(bytes.begin(), bytes.end())});
  }
  std::vector<std::string> pictures, videos;
  if (!a.pictures.empty() && !name_list(a.pictures, &pictures))
    return fail(out, 1, "cannot open " + a.pictures + "; next: pass --pictures=<a file of names>");
  if (!a.videos.empty() && !name_list(a.videos, &videos))
    return fail(out, 1, "cannot open " + a.videos + "; next: pass --videos=<a file of names>");
  MaterialFiles files;
  if (!a.pictures.empty())
    files.has_picture = [&](std::string_view name) {
      return !picture_file(name, [&](std::string_view f) { return listed(pictures, f); }).empty();
    };
  if (!a.videos.empty())
    files.has_video = [&](std::string_view name) { return listed(videos, name); };
  MaterialOptions options;
  options.merge_layers = !a.no_join;
  options.merge_add = !a.no_add;
  if (a.rules == "rtcw-single") options.rules = MaterialRules::rtcw_single;
  if (a.rules == "rtcw-multi") options.rules = MaterialRules::rtcw_multi;
  const MaterialBook book = read_materials(scripts, files, options);

  if (!a.name.empty()) {
    const Material* m = book.find(a.name);
    if (m == nullptr)
      return fail(out, 1,
                  "no script defines " + a.name +
                      "; next: it is drawn as its picture, or check the name with --out");
    out << "{\"ok\":true,\"name\":" << esc(m->name)
        << ",\"refused\":" << (m->refused() ? "true" : "false")
        << ",\"text\":" << esc(material_text(*m)) << ",\"notes\":[";
    for (size_t i = 0; i < m->notes.size(); ++i) out << (i ? "," : "") << esc(m->notes[i]);
    out << "]}\n";
    return 0;
  }
  size_t refused = 0, notes = 0;
  std::string faults;
  for (const Material& m : book.materials()) {
    notes += m.notes.size();
    if (!m.refused()) continue;
    if (refused++ != 0) faults.append(",");
    faults.append(esc(m.fault));
  }
  if (!a.out_path.empty()) {
    std::ofstream o(a.out_path, std::ios::binary);
    if (!o)
      return fail(out, 1, "cannot write " + a.out_path + "; next: pass --out=<a writable file>");
    for (const Material& m : book.materials()) o << material_text(m);
  }
  out << "{\"ok\":true,\"scripts\":" << book.files << ",\"definitions\":" << book.definitions
      << ",\"materials\":" << book.materials().size() << ",\"shadowed\":" << book.shadowed
      << ",\"unreachable\":" << book.unreachable << ",\"refused\":" << refused
      << ",\"notes\":" << notes;
  if (!a.out_path.empty())
    out << ",\"out\":" << esc(a.out_path);
  else
    out << ",\"faults\":[" << faults << "]";
  out << "}\n";
  return 0;
}

}  // namespace

int bsp_main(int argc, const char* const* argv, std::ostream& out) {
  Args a;
  std::string bad;
  if (!parse(argc, argv, &a, &bad))
    return fail(out, 2,
                bad +
                    "; next: info <map> | ents <map> [--class=<glob>] [--near=x,y,z] | liquids "
                    "<map> | slice <map> --x=<u> | check, with --root=<dir> --game=<name> for a "
                    "search path");
  if (a.command == "help") {
    out << "{\"ok\":true,\"commands\":[\"info <map>\","
           "\"ents <map> [--class=<glob>] [--near=x,y,z [--radius=<units>]]\","
           "\"liquids <map> [--deepest] [--lids]\",\"slice <map> --x=|--y=|--z=<units> "
           "[--step=<units>] "
           "[--near=x,y,z --radius=<units>] [--hull=1]\","
           "\"check [--lids]\",\"trace <map> --cases=<file>|--patches --out=<file> "
           "[--rules=q2|q3]\","
           "\"grid <map> --out=<file>\","
           "\"picture <file.jpg|.tga|.png>... [--out=<file>]\","
           "\"material <file.shader>... [--name=<material>] [--pictures=<list>] "
           "[--videos=<list>] [--no-join] [--no-add] [--out=<file>] "
           "[--rules=q3|rtcw-single|rtcw-multi]\","
           "\"import <map> [--out=<file.map>]\","
           "\"export <file.map|file.plan> [--out=<file.bsp>] [--version=29] [--textures=<dir>] "
           "[--no-light]\"],\"flags\":[\"--root=<dir>\",\"--game=<name>[,<mod>...]\"]}\n";
    return 0;
  }
  if (a.command == "info") return info(a, out);
  if (a.command == "ents") return ents(a, out);
  if (a.command == "liquids") return liquids(a, out);
  if (a.command == "slice") return slice(a, out);
  if (a.command == "check") return check(a, out);
  if (a.command == "trace") return trace_cmd(a, out);
  if (a.command == "grid") return grid_cmd(a, out);
  if (a.command == "picture") return picture_cmd(a, out);
  if (a.command == "material") return material_cmd(a, out);
  if (a.command == "import") return import_cmd(a, out);
  if (a.command == "export") return export_cmd(a, out);
  return fail(
      out, 2,
      "unknown command " + a.command +
          "; next: info, ents, liquids, slice, check, trace, grid, picture, material, import, "
          "export or help");
}

}  // namespace ge::brush
