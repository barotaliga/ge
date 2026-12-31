// LAB `se-q3-walls`: DO THE PLAYERS STICK TO THE WALLS under another game's physics
// (`cr_physics`)? On every map asked for, players run from the match's spawn points for `--seconds`
// each, pressed along whatever wall they meet and hopping half of the time, by Quake III Arena's
// own move and by it wearing each other game's physics (its collision set, traced by the rules that
// go with it). A command that finds the box standing in a solid is counted (in solid), the longest
// run of them is kept, and a player who cannot get a unit away in any of eight directions for most
// of a second is FROZEN: his place and the wall's are printed, and he starts again at the next
// spawn point.
//
// ge:summary Lab: players run and hop along real maps' walls under cr_physics; who gets stuck
// ge:keywords lab se-q3-walls stuck frozen wall start-solid free-place cr_physics sv_physics
// ge:keywords collision-set nudge run hop real-maps
// ge:skill shooter labs
// ge:test tests/shooters_edge_q3_worn_walls_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "core/prng.hpp"
#include "lab/lab.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_move_scenarios.hpp"
#include "shooters_edge/games/q3/labs/q3_lab_maps.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/server/rules_runner.hpp"

namespace {

namespace gl = ge::lab;
namespace br = ge::bsp;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace lm = ge::core::libm;
namespace pr = shooters_edge::profiles;
using ge::core::num::to_fixed;
using sh::Vec3f;

constexpr int kMsec = 8;
constexpr int kSample = 100;  // commands between two looks at how far he got
constexpr double kPi = 3.14159265358979323846;

struct Tally {
  int commands = 0, in_solid = 0, longest = 0, frozen = 0;
  double way = 0;  // units run across
  std::vector<std::string> places;
};

struct Walker {
  gc::Q3BrushWorld brushes;
  const pr::Q3Physics* worn = nullptr;
  gc::Q3PlayerState ps{};

  Vec3f at() const { return {ps.origin[0], ps.origin[1], ps.origin[2]}; }
  void place(Vec3f origin) {
    ps = gc::q3_spawn_state(origin);
    if (worn != nullptr) ps.speed = worn->speed;
  }
  void step(double yaw, bool jump) {
    gc::Q3Move m;
    if (worn != nullptr) {
      m.feel = worn->feel;
      m.collision = sh::collision_by_number(worn->collision);
    }
    m.cmd.server_time = ps.command_time + kMsec;
    m.cmd.angles[1] = int(std::floor(yaw * 65536 / 360 + 0.5)) & 0xffff;
    m.cmd.forward_move = 127;
    m.cmd.up_move = jump ? int8_t{127} : int8_t{0};
    gc::q3_move(ps, m, brushes.world());
  }
  br::Trace trace(Vec3f from, Vec3f to) const {
    const float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
    const float lo[3] = {-15, -15, -24}, hi[3] = {15, 15, 32};
    return brushes.tracer->trace(a, b, lo, hi, gc::kQ3MaskPlayerSolid);
  }
};

std::string place_text(Vec3f p) {
  return to_fixed(p.x, 3) + " " + to_fixed(p.y, 3) + " " + to_fixed(p.z, 3);
}

// One player from `spawn` for `commands`: he heads some way, and once a wall is ahead he turns to
// press along it. Returns when his time is up, he falls out of the map or he is frozen.
void run(Walker& w, Vec3f spawn, int commands, ge::core::Rng& rng, Tally& out) {
  w.place(spawn);
  double yaw = ge::core::next(rng) * 360;
  bool hops = false;
  int solid_run = 0;
  Vec3f mark = spawn;
  int still = 0;  // samples in a row he did not get away
  for (int i = 0; i < commands; ++i) {
    if (i % 150 == 0) {
      hops = ge::core::next(rng) < 0.5;
      if (ge::core::next(rng) < 0.4) yaw = ge::core::next(rng) * 360;
    }
    const Vec3f from = w.at();
    if (still > 0) {
      if (i % 12 == 0) yaw += 45 * 3;  // every way in turn
    } else if (i % 10 == 0) {
      const Vec3f ahead{from.x + float(lm::cos(yaw * kPi / 180)) * 24,
                        from.y + float(lm::sin(yaw * kPi / 180)) * 24, from.z};
      const br::Trace t = w.trace(from, ahead);
      if (t.fraction < 1 && std::fabs(t.plane.n[2]) < 0.7f) {
        const double wall = lm::atan2(t.plane.n[1], t.plane.n[0]) * 180 / kPi;
        const double side = lm::sin((yaw - wall) * kPi / 180) > 0 ? 1 : -1;
        yaw = wall + side * (95 + ge::core::next(rng) * 60);  // along it, 5 to 65 degrees into it
      }
    }
    w.step(yaw, hops && w.ps.ground_entity != gc::kQ3EntityNone && i % 2 == 0);
    const Vec3f to = w.at();
    ++out.commands;
    out.way += std::sqrt(double(to.x - from.x) * (to.x - from.x) +
                         double(to.y - from.y) * (to.y - from.y));
    if (w.trace(to, to).start_solid) {
      ++out.in_solid;
      out.longest = std::max(out.longest, ++solid_run);
    } else {
      solid_run = 0;
    }
    if (i % kSample != kSample - 1) continue;
    const float dx = to.x - mark.x, dy = to.y - mark.y, dz = to.z - mark.z;
    still = dx * dx + dy * dy + dz * dz < 1 ? still + 1 : 0;
    mark = to;
    if (still < 3) continue;  // the first sample may be a corner; then two with every way tried
    ++out.frozen;
    const br::Trace here = w.trace(to, to);
    if (out.places.size() < 4)
      out.places.push_back(place_text(to) + (here.all_solid     ? " (all solid)"
                                             : here.start_solid ? " (start solid)"
                                                                : " (free)"));
    return;
  }
}

void walls(gl::Lab& lab) {
  const auto read = shooters_edge::labs::packs_reader(lab.arg("pack"), lab.arg("files"));
  const int seconds = std::max(1, std::atoi(lab.arg("seconds").c_str()));
  std::string names = lab.arg("maps") + ",";
  for (size_t cut; (cut = names.find(',')) != std::string::npos; names.erase(0, cut + 1)) {
    const std::string name = names.substr(0, cut);
    if (name.empty()) continue;
    std::string bytes, error;
    br::Map map;
    if (!read("maps/" + name + ".bsp", bytes) ||
        !br::read_bsp({reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()}, &map,
                      &error)) {
      error.insert(0, name + ".bsp does not read: ");
      lab.fail(error, "next: pass --pack=<pak0.pk3> and --maps=<names it holds>");
      return;
    }
    std::vector<Vec3f> spawns;
    for (const br::Entity& e : map.entities) {
      if (e.get("classname") != "info_player_deathmatch") continue;
      Vec3f p;
      if (std::sscanf(std::string(e.get("origin")).c_str(), "%f %f %f", &p.x, &p.y, &p.z) == 3)
        spawns.push_back({p.x, p.y, p.z + 9});
    }
    for (const std::string_view physics : {"q3", "q1", "q2"}) {
      Walker w;
      w.worn = pr::q3_physics_as(physics);
      br::BrushTracer tracer(map, sh::collision_set(physics)->trace_rules);
      w.brushes.tracer = &tracer;
      ge::core::Rng rng = ge::core::make_rng(38);
      Tally t;
      for (const Vec3f& s : spawns) run(w, s, seconds * 1000 / kMsec, rng, t);
      std::string line = name + " " + std::string(physics) + ": " + std::to_string(spawns.size()) +
                         " runs, " + to_fixed(t.way, 0) + " units, " + std::to_string(t.in_solid) +
                         " of " + std::to_string(t.commands) + " commands in solid, longest " +
                         std::to_string(t.longest) + ", frozen " + std::to_string(t.frozen);
      for (const std::string& p : t.places) line += "\n    frozen at " + p;
      lab.note(line);
    }
  }
}

const gl::LabSpec kSpec{
    "se-q3-walls",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "Players run and hop along the walls of Quake III Arena's maps under each game's physics",
    "shooter",
    "Does a player who rests against a wall ever stop dead under `cr_physics` q1 or q2?",
    {{"pack", "", "the game's first pack (pak0.pk3)"},
     {"files", "", "its later packs, by commas"},
     {"maps", "q3dm1", "the maps run on, by commas"},
     {"seconds", "30", "how long each player runs, one from every spawn point"}},
    "off",
    walls,
};
GE_LAB(kSpec);

}  // namespace
