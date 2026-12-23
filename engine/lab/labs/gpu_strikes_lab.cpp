// LAB `gpu-strikes`: ROUNDS STRIKING SURFACES (render/strikes.hpp) on the software adapter, on the
// explosion labs' yard: each surface the engine knows struck by each round, on the wall and on the
// ground. Named views: the craters close up, a square a surface and round, once all is still; one
// nail's life from 10 ms to 2 s on each surface; a shotgun's spread and a nailgun's stream from
// where a player stands; the furrow at a graze; the same hits under water; the molten marks of the
// energy rounds as they cool; a saw's blade held to metal, stone and wood. Measured: how even the
// saw's stream is from frame to frame and how much of the picture it burns white; the two passes'
// GPU time with the ring full, and with a shotgun's spread in the air. It fails on a GPU error or a
// pipeline made after the load. Without an adapter it notes that, with grey cards.
//
// ge:summary Lab: rounds striking each surface: craters close up, a hit's life, spread, graze, cost
// ge:keywords lab gpu strikes strike hit crater nail pellet shotgun nailgun plasma rail graze
// ge:keywords saw blade held steady furrow underwater wet stone metal wood dirt tile sand picture
// ge:keywords cost
// ge:skill render labs
// ge:test tests/render_strike_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/prng.hpp"
#include "gpu/device.hpp"
#include "lab/diff.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/water_scene.hpp"
#include "render/strikes.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::render;
namespace es = ge::lab::explosion_scene;
using ge::lab::water_scene::fixed;
using ge::lab::water_scene::gpu_required;
using ge::lab::water_scene::placeholders;
using gl::Det;

// A surface, where it is met and what it is painted.
struct Face {
  const char* surface;
  const char* name;
  bool wall;
  float paint[3];
};
constexpr std::array<Face, 8> kFaces{{
    {"stone", "STONE", true, {0.39f, 0.35f, 0.29f}},
    {"metal", "METAL", true, {0.39f, 0.35f, 0.29f}},
    {"wood", "WOOD", true, {0.39f, 0.35f, 0.29f}},
    {"tile", "TILE", true, {0.39f, 0.35f, 0.29f}},
    {"dirt", "DIRT", false, {0.18f, 0.12f, 0.07f}},
    {"grass", "GRASS", false, {0.18f, 0.12f, 0.07f}},
    {"sand", "SAND", false, {0.18f, 0.12f, 0.07f}},
    {"metal", "DARK PLATE", true, {0.11f, 0.1f, 0.06f}},
}};
constexpr std::array<const char*, 7> kRounds{"round.pellet", "round.bullet", "round.nail",
                                             "round.spike",  "round.slug",   "round.plasma",
                                             "round.bolt"};

struct Shot {
  double x = 0, y = 0;  // on the face, m off its middle
  double from[3] = {es::kMid + 1.4, 1.5, 135.5};
  bool wet = false;
};

gr::Strike aim(const Face& f, const char* round, const Shot& o, uint32_t seed, double born_s) {
  gr::Strike h;
  if (f.wall) {
    const double y = 1.3 + o.y, n = std::sqrt(1 + es::kWallH * es::kWallH);
    h.at[0] = es::kMid + o.x;
    h.at[1] = y;
    h.at[2] = 139 + y / es::kWallH;
    h.normal[0] = 0;
    h.normal[1] = 1 / n;
    h.normal[2] = -es::kWallH / n;
  } else {
    h.at[0] = es::kMid + o.x;
    h.at[1] = 0;
    h.at[2] = 138.0 + o.y;
  }
  double l = 0;
  for (int k = 0; k < 3; ++k) {
    h.dir[k] = h.at[k] - o.from[k];
    l += h.dir[k] * h.dir[k];
  }
  for (double& d : h.dir) d /= std::sqrt(l);
  h.surface = gr::strike_surface(f.surface);
  h.round = gr::strike_round(round);
  for (int k = 0; k < 3; ++k) h.wall[k] = f.paint[k];
  for (float& lit : h.light)
    lit = 1.9f;  // the yard's sun and sky on the face, as the walls show it
  h.floor_y = 0;
  h.seed = seed;
  h.born_s = born_s;
  h.wet = o.wet;
  return h;
}

// The eye `back` m off the middle of a face, a little to the left.
gr::FrameView eye_on(const Face& f, double back, double sun_el) {
  gr::FrameView v;
  if (f.wall) {
    v = es::eye_at(es::kMid - 0.3 * back, 1.3 + 0.15 * back, 139.3 - back, -0.15, sun_el, 0, 0);
    v.heading = 0.29;
  } else {
    v = es::eye_at(es::kMid, 0.8 * back, 138.0 - 0.6 * back, -0.92, sun_el, 0, 0);
  }
  v.fov_y = back < 1 ? 0.6 : 1.0;
  return v;
}

std::vector<gr::Strike> spread(const Face& f, const char* round, int n, double r, uint32_t seed,
                               double born_s, bool wet = false) {
  ge::core::Rng rng = ge::core::make_rng(seed);
  std::vector<gr::Strike> out;
  out.reserve(static_cast<size_t>(n));
  for (int i = 0; i < n; ++i) {
    const double a = ge::core::range(rng, 0, 6.283185307179586);
    const double d = r * std::sqrt(ge::core::next(rng));
    Shot o;
    o.x = d * ge::core::libm::cos(a);
    o.y = d * ge::core::libm::sin(a);
    o.wet = wet;
    out.push_back(aim(f, round, o, seed * 31 + static_cast<uint32_t>(i), born_s));
  }
  return out;
}

// A blade held to `f` for `held_s`, ten strikes a second, its teeth going `way`; `sweep` m/s it
// moves along.
std::vector<gr::Strike> sawn(const Face& f, const double (&way)[3], double held_s,
                             double sweep = 0) {
  std::vector<gr::Strike> out;
  for (int i = 0; i * 0.1 < held_s; ++i) {
    Shot o;
    // No hand is still: a centimetre to and fro.
    o.x = 0.01 * ((i * 7) % 3 - 1) + sweep * 0.1 * i;
    o.y = 0.01 * ((i * 5) % 3 - 1);
    gr::Strike s = aim(f, "round.saw", o, 300 + static_cast<uint32_t>(i), 0.1 * i);
    double n = 0, l = 0;
    for (int k = 0; k < 3; ++k) n += way[k] * s.normal[k];
    for (int k = 0; k < 3; ++k) s.dir[k] = way[k] - n * s.normal[k];
    for (const double d : s.dir) l += d * d;
    for (double& d : s.dir) d /= std::sqrt(l);
    out.push_back(s);
  }
  return out;
}

// The mean of a picture, 0..255, and the share of it burnt white.
std::array<double, 2> burnt(const gl::Picture& p) {
  double sum = 0, white = 0;
  const size_t n = p.rgba.size() / 4;
  for (size_t i = 0; i < n; ++i) {
    const uint8_t* c = &p.rgba[4 * i];
    sum += (c[0] + c[1] + c[2]) / 3.0;
    white += std::min({c[0], c[1], c[2]}) >= 250 ? 1 : 0;
  }
  const double all = static_cast<double>(std::max<size_t>(n, 1));
  return {sum / all, white / all};
}

void run(gl::Lab& lab) {
  const auto w = static_cast<uint32_t>(lab.arg_num("width"));
  const auto h = static_cast<uint32_t>(lab.arg_num("height"));
  if (w < 64 || h < 36 || w > 4096 || h > 4096) {
    lab.fail("--width must be 64..4096 and --height 36..4096", "next: pass --width=320.");
    return;
  }
  auto device = ge::gpu::create_device({.label = "gpu-strikes", .validation = 1});
  if (!device) {
    if (gpu_required()) {
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    }
    placeholders(
        lab, {"craters", "life", "spread", "graze", "wet", "molten", "blast", "room", "saw"}, w, h);
    return;
  }
  es::Scene s;
  if (!es::make_scene(*device, s, w, h, 10)) {
    lab.fail("the strikes' pipelines did not build", "Read the gpu: lines above. Skill: render.");
    return;
  }
  std::vector<gl::Picture> pics;
  std::vector<std::string> names;
  const auto still = [&](const std::vector<gr::Strike>& hits, gr::FrameView v, double t) {
    gr::clear_strikes(s.strikes);
    for (const gr::Strike& x : hits)
      if (x.born_s <= t) gr::add_strike(s.strikes, x);
    v.time_s = t;
    return es::draw(*device, s, v, {}, 0);
  };
  const auto take = [&](const std::vector<gr::Strike>& hits, const gr::FrameView& v, double t,
                        std::string name) {
    pics.push_back(still(hits, v, t).pic);
    names.push_back(std::move(name));
  };
  const auto show = [&](const char* id, const char* title, const char* what, const char* look_for,
                        int cols) {
    lab.shot({id, title, what, look_for, {}}, es::sheet_of(pics, names, cols), Det::measured);
    pics.clear();
    names.clear();
  };

  for (const Face& f : kFaces)
    for (const char* r : kRounds)
      take({aim(f, r, {}, 7, 0)}, eye_on(f, 0.7, 0.6), 9,
           std::string(f.name) + " " + std::string(r + 6));
  show("craters", "EVERY ROUND INTO EVERY SURFACE, CLOSE UP",
       "One hit in each square, 9 s old, seen from 70 cm.",
       "stone spalled pale round a small dark hole; metal dished with a bright lip; wood torn "
       "along its grain; dirt slumped with a crumbled rim; nails standing where they hit",
       static_cast<int>(kRounds.size()));

  constexpr std::array<double, 6> kMoments{0.01, 0.04, 0.09, 0.2, 0.5, 2.0};
  for (const Face& f : kFaces)
    for (const double t : kMoments)
      take({aim(f, "round.nail", {}, 3, 0)}, eye_on(f, 1.1, 0.6), t,
           std::string(f.name) + " " + fixed(t, 2) + " S");
  show("life", "ONE NAIL'S LIFE", "A nail into each surface at six moments, seen from 1.1 m.",
       "chips thrown out and falling, a thin powder gone by 0.3 s, metal's sparks, the nail hot "
       "then grey",
       static_cast<int>(kMoments.size()));

  for (const Face& f : {kFaces[0], kFaces[1], kFaces[2], kFaces[4]}) {
    const auto hits = spread(f, "round.pellet", 10, 0.3, 3, 0);
    for (const double t : {0.03, 0.12, 2.8})
      take(hits, eye_on(f, 2.6, 0.6), t, std::string(f.name) + " PELLETS " + fixed(t, 2) + " S");
    std::vector<gr::Strike> stream;
    for (int i = 0; i < 12; ++i) {
      Shot o;
      o.x = -0.5 + 0.09 * i;
      o.y = 0.05 * ((i * 7) % 3 - 1);
      stream.push_back(aim(f, "round.nail", o, 90 + static_cast<uint32_t>(i), 0.1 * i));
    }
    take(stream, eye_on(f, 2.6, 0.6), 1.13, std::string(f.name) + " NAILS");
  }
  show("spread", "A SHOTGUN'S SPREAD AND A NAILGUN'S STREAM",
       "Ten pellets at three moments, then twelve nails a tenth of a second apart, from 2.6 m.",
       "each hit its own shape; no cloud of smoke; nails left standing in a row", 4);

  for (const Face& f : {kFaces[0], kFaces[1], kFaces[2], kFaces[4]}) {
    for (const double side : {1.0, 3.0, 8.0}) {
      Shot o;
      o.from[0] = es::kMid + side;
      o.from[1] = f.wall ? 1.4 : 0.5;
      o.from[2] = f.wall ? 138.2 : 137.6;
      take({aim(f, "round.bullet", o, 11, 0)}, eye_on(f, 0.7, 0.6), 4,
           std::string(f.name) + " FROM " + fixed(side, 0) + " M ASIDE");
    }
  }
  show("graze", "GRAZING HITS", "A bullet from three sides, flatter each time.",
       "the crater drawn out along the round's way", 3);

  for (const Face& f : {kFaces[0], kFaces[1], kFaces[4]})
    for (const double t : {0.05, 0.4, 1.4})
      take(spread(f, "round.nail", 4, 0.2, 5, 0, true), eye_on(f, 1.4, 0.6), t,
           std::string(f.name) + " WET " + fixed(t, 2) + " S");
  show("wet", "UNDER WATER", "Four nails into each surface as if under water.",
       "silt instead of powder, chips sinking, a few bubbles, no sparks nor glow", 3);

  for (const Face& f : {kFaces[0], kFaces[1]})
    for (const char* r : {"round.plasma", "round.bolt", "round.slug"})
      for (const double t : {0.03, 0.25, 0.8, 4.0})
        take({aim(f, r, {}, 21, 0)}, eye_on(f, 1.1, -0.04), t,
             std::string(f.name) + " " + std::string(r + 6) + " " + fixed(t, 2) + " S");
  show("molten", "THE ENERGY ROUNDS COOLING", "Plasma, a blaster's bolt and a rail's slug at dusk.",
       "a pool in the round's own colour going through orange and red to dark glass", 4);

  // A gun held on one spot: ten rounds a second for two seconds.
  for (const char* r : {"round.plasma", "round.bolt"}) {
    std::vector<gr::Strike> poured;
    for (int i = 0; i < 20; ++i) {
      Shot o;
      o.x = 0.02 * ((i * 7) % 5 - 2);
      o.y = 0.02 * ((i * 11) % 5 - 2);
      poured.push_back(aim(kFaces[0], r, o, 140 + static_cast<uint32_t>(i), 0.1 * i));
    }
    for (const double t : {1.92, 1.98, 2.5, 4.0})
      take(poured, eye_on(kFaces[0], 1.6, -0.04), t,
           "STONE " + std::string(r + 6) + " HELD " + fixed(t, 2) + " S");
  }
  show("poured", "ENERGY ROUNDS POURED INTO ONE SPOT", "Twenty rounds, a tenth of a second apart.",
       "the last round's own colour over one glowing pool; the heat never adds up to a white wall",
       4);

  for (const Face& f : {kFaces[0], kFaces[1], kFaces[2], kFaces[4]})
    for (const double t : {0.06, 0.25, 0.7, 4.0})
      take({aim(f, "round.blast", {}, 5, 0)}, eye_on(f, 3.2, 0.6), t,
           std::string(f.name) + " BLAST " + fixed(t, 2) + " S");
  for (const double t : {0.06, 0.25, 0.7, 4.0})
    take({aim(kFaces[0], "round.great", {}, 5, 0)}, eye_on(kFaces[0], 3.2, -0.04), t,
         "STONE GREAT BALL " + fixed(t, 2) + " S");
  show("blast", "WHAT A BLAST LEAVES",
       "A rocket's mark on four surfaces without its fireball, then the great ball's.",
       "lumps torn out of a wide broken bowl, paler inside than the sooted wall round it, soot in "
       "rays; metal dented and glowing a moment; the great ball's pool cooling to dark glass",
       4);

  // As a player sees them: standing height, a room's floor and wall of dark plate and dark stone.
  const std::array<Face, 3> rooms{{{"stone", "DARK STONE FLOOR", false, {0.12f, 0.09f, 0.055f}},
                                   {"metal", "DARK PLATE FLOOR", false, {0.12f, 0.09f, 0.055f}},
                                   {"stone", "DARK STONE WALL", true, {0.12f, 0.09f, 0.055f}}}};
  for (const Face& f : rooms)
    for (const char* r : {"round.pellet", "round.nail"}) {
      const bool nail = std::string_view(r) == "round.nail";
      const auto hits = spread(f, r, nail ? 4 : 10, nail ? 0.12 : 0.3, 3, 0);
      for (const double t : {0.06, 0.2, 0.7})
        take(hits, eye_on(f, 2.2, 0.6), t,
             std::string(f.name) + " " + std::string(r + 6) + " " + fixed(t, 2) + " S");
    }
  show("room", "FROM WHERE A PLAYER STANDS", "Ten pellets or four nails into dark surfaces, 2.2 m.",
       "pieces no darker than the ground they came from, solid, most of them small; the dust pale "
       "at the hit and gone by 0.2 s; the holes and the nails seen from here",
       3);

  constexpr double kDown[3] = {-0.35, -1, 0}, kAside[3] = {1, 0.12, 0.3};
  const std::array<Face, 6> sawn_on{{{"metal", "DARK PLATE FLOOR", false, {0.12f, 0.1f, 0.07f}},
                                     {"metal", "METAL WALL", true, {0.3f, 0.29f, 0.27f}},
                                     {"stone", "DARK STONE FLOOR", false, {0.12f, 0.09f, 0.055f}},
                                     {"stone", "STONE WALL", true, {0.39f, 0.35f, 0.29f}},
                                     {"wood", "WOOD WALL", true, {0.26f, 0.17f, 0.09f}},
                                     {"dirt", "DIRT", false, {0.18f, 0.12f, 0.07f}}}};
  for (const Face& f : sawn_on) {
    const auto hits = sawn(f, f.wall ? kDown : kAside, 1.5);
    for (const double t : {0.06, 1.44, 1.75, 4.5})
      take(hits, eye_on(f, 1.8, 0.1), t, std::string(f.name) + " " + fixed(t, 2) + " S");
  }
  show("saw", "A SAW'S BLADE HELD TO IT FOR A SECOND AND A HALF",
       "Ten strikes a second in one place, from 1.8 m: starting, held, just let go, and after.",
       "metal: a narrow fan of long sparks skipping off the floor and a bright scored line; stone: "
       "pale dust and chips and a straight gouge; wood: chips, sawdust, a pale cut, no spark",
       4);
  for (const Face& f : {sawn_on[0], sawn_on[1], sawn_on[3], sawn_on[4]}) {
    take(sawn(f, f.wall ? kDown : kAside, 1.5), eye_on(f, 0.6, 0.6), 4.5,
         std::string(f.name) + " HELD");
    take(sawn(f, f.wall ? kDown : kAside, 1.0, 0.3), eye_on(f, 0.9, 0.6), 4.5,
         std::string(f.name) + " SWEPT");
  }
  show("cuts", "THE CUTS IT LEAVES, CLOSE UP", "Held in one place, then drawn aside at 30 cm/s.",
       "one straight cut where it was held; a cut every few centimetres where it moved", 4);

  // Twelve frames over two strikes: the stream must neither pulse nor burn white.
  double least = 1e9, most = 0, white = 0;
  const auto held = sawn(sawn_on[0], kAside, 2);
  const double empty = burnt(still({}, eye_on(sawn_on[0], 1.8, 0.1), 1).pic)[0];
  for (int i = 0; i < 12; ++i) {
    const auto b = burnt(still(held, eye_on(sawn_on[0], 1.8, 0.1), 1.5 + i / 60.0).pic);
    least = std::min(least, b[0] - empty);
    most = std::max(most, b[0] - empty);
    white = std::max(white, b[1]);
  }
  lab.metric("saw.steady", most > 0 ? least / most : 0, "least over most", Det::measured);
  lab.metric("saw.white", white, "of the picture", Det::measured);
  if (least < 0.5 * most || white > 0.02) {
    lab.fail("a saw's stream pulses with its strikes, or burns white",
             "Look at saw_spark and kSawBeat in strikes_flying.wgsl. Skill: render.");
  }

  // A mark as wide as a player, the eye 40 cm off it and so inside its box, then the same mark a
  // metre behind the wall: the share of the picture it changes, nearly all of it and none.
  const auto share = [&](const gr::Strike& hit) {
    const gr::FrameView v = eye_on(kFaces[0], 0.4, 0.6);
    const ge::lab::Picture bare = still({}, v, 4).pic;
    return ge::lab::diff_pictures(bare, still({hit}, v, 4).pic, nullptr, {}).all.changed;
  };
  gr::Strike great = aim(kFaces[0], "round.great", {}, 5, 0);
  const double close = share(great);
  for (int i = 0; i < 3; ++i) great.at[i] -= great.normal[i];
  const double behind = share(great);
  lab.metric("mark.close.share", close, "of the picture", Det::measured);
  lab.metric("mark.behind.share", behind, "of the picture", Det::measured);
  if (close < 0.5 || behind > 0) {
    lab.fail("a mark is lost to an eye close to it, or seen through a wall",
             "Look at vs_mark's lid and the depth test of strikes.marks. Skill: render.");
  }

  const auto cost = [&](const std::vector<gr::Strike>& hits, const gr::FrameView& v, double t,
                        std::string_view pass) {
    std::vector<double> ms;
    for (int k = 0; k < 25; ++k) {
      still(hits, v, t);
      for (int i = 0; i < s.rec.stats.count; ++i) {
        const gr::PassStat& p = s.rec.stats.passes[static_cast<size_t>(i)];
        if (p.name == pass && p.gpu_ms == p.gpu_ms) ms.push_back(p.gpu_ms);
      }
    }
    if (ms.empty()) return 0.0;
    return *std::min_element(ms.begin(), ms.end());  // what else the machine does only adds
  };
  const auto full = spread(kFaces[0], "round.nail", 512, 1.6, 9, 0);
  lab.metric("pass.marks.full", cost(full, eye_on(kFaces[0], 4, 0.6), 9, "strikes.marks"), "ms",
             Det::measured);
  // What a fight with rockets leaves: broad soot, most of it lying on unbroken wall.
  lab.metric("pass.marks.blasts",
             cost(spread(kFaces[0], "round.blast", 24, 1.6, 9, 0), eye_on(kFaces[0], 4, 0.6), 9,
                  "strikes.marks"),
             "ms", Det::measured);
  // The next room's marks: in the view, a metre behind this wall.
  std::vector<gr::Strike> hidden = full;
  for (gr::Strike& one : hidden)
    for (int i = 0; i < 3; ++i) one.at[i] -= one.normal[i];
  lab.metric("pass.marks.hidden", cost(hidden, eye_on(kFaces[0], 4, 0.6), 9, "strikes.marks"), "ms",
             Det::measured);
  lab.metric("pass.nails.full", cost(full, eye_on(kFaces[0], 4, 0.6), 9, "strikes.flying"), "ms",
             Det::measured);
  lab.metric("pass.flying.spread",
             cost(spread(kFaces[0], "round.pellet", 10, 0.3, 3, 0), eye_on(kFaces[0], 2.6, 0.6),
                  0.05, "strikes.flying"),
             "ms", Det::measured);

  const uint32_t errors = device->errors.load();
  const uint32_t late = device->pipelines_after_load;
  lab.metric("gpu-errors", errors, "count");
  lab.metric("pipelines-after-load", late, "count");
  if (errors != 0) {
    lab.fail(std::to_string(errors) + " GPU errors while drawing",
             "Read the gpu: lines above (each names its object's label). Skill: render.");
  }
  if (late != 0) {
    lab.fail("a pipeline was made after the load",
             "Add it to create_strikes' manifest. Skill: gpu, § Pipelines.");
  }
}

const gl::LabSpec kSpec{
    "gpu-strikes",
    gl::LabKind::picture,
    "engine",
    "engine/render/strikes.hpp",
    "render",
    "Does a round leave each surface broken as that surface breaks, and at what cost?",
    {
        {"width", "320", "each view's width, px"},
        {"height", "240", "each view's height, px"},
    },
    "--width=64 --height=48",
    run,
};

GE_LAB(kSpec);

}  // namespace
