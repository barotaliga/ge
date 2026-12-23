// LAB `ragdoll-falls`: how a body dies (engine/ragdoll's corpse), on a made-up human 56 units tall
// that needs no game's files. Three pictures and their numbers:
//
// - `deaths`: a row a killing blow (a round in the chest, the head, the knee, pellets in the back,
//   a blade, a blast, no blow at all), eight moments across, from the last living frame to rest.
// - `tears`: the same body opened by bursts of growing force, a limb torn off, one hanging by its
//   skin: what came off, what is inside, and that a leg stays a leg.
// - `joints`: every joint turned to each end of its flex and its side way, the marks' own ranges.
//
// The numbers a death owes: when it came down and to rest, the widest a joint came open and the
// farthest it went past its range, how far the skin went into the floor, the share of the skin's
// edges stretched past 1.6 times, the most energy a step added and how far the joints swung
// to and fro once it lay. A corpse that never rests, makes energy, wobbles, lies with a joint
// past its range or has its chest up when it is over fails the lab. `--film=1` attaches each death
// as a GIF.
//
// ge:summary Lab: a corpse's deaths by each blow, its tears by force, its joints' ranges
// ge:keywords lab ragdoll corpse death falls blow burst tear gib hang joint range filmstrip gif
// ge:keywords muscles nerves manner mannequin energy wobble
// ge:skill assets labs
// ge:test tests/ragdoll_corpse_test.cpp
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "lab/model_view.hpp"
#include "lab/raster.hpp"
#include "ragdoll/box_world.hpp"
#include "ragdoll/carve.hpp"
#include "ragdoll/corpse.hpp"
#include "ragdoll/hide.hpp"
#include "ragdoll/mannequin.hpp"
#include "ragdoll/turn.hpp"

namespace {

namespace gl = ge::lab;
namespace gr = ge::ragdoll;
namespace gd = ge::detail;
using gr::Vec3;

constexpr double kDt = 1.0 / 120;
constexpr double kMetres = 1.0 / 32;  // a unit, for the view's grid
constexpr int kW = 200, kH = 170;

std::string num(double v, int places) {
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", places, v);
  return b;
}

// The mannequin with all a corpse of it is drawn from, and a wardrobe: a colour a part.
struct Figure {
  gr::Mannequin man = gr::make_mannequin();
  gr::Hide hide = gr::make_hide(man.skeleton, man.mesh());
  gr::Carving carving = gr::carve(hide, man.tris);
  ge::assets::Model look;
  uint8_t meat = 0;

  Figure() {
    for (int32_t i = 0; i < man.skeleton.parts; ++i) {
      const gr::Part& p = man.skeleton.part[static_cast<size_t>(i)];
      ge::assets::Material m;
      m.name = p.name;
      const auto paint = [&](float r, float g, float b) {
        m.rgb[0] = r, m.rgb[1] = g, m.rgb[2] = b;
      };
      switch (p.kind) {
        case gr::PartKind::pelvis:
        case gr::PartKind::thigh:
        case gr::PartKind::shin:
          paint(0.13f, 0.17f, 0.25f);
          break;
        case gr::PartKind::foot:
          paint(0.06f, 0.05f, 0.045f);
          break;
        case gr::PartKind::belly:
        case gr::PartKind::chest:
        case gr::PartKind::upper_arm:
          paint(0.33f, 0.36f, 0.24f);
          break;
        case gr::PartKind::gear:
          paint(0.09f, 0.09f, 0.1f);
          break;
        default:
          paint(0.62f, 0.4f, 0.29f);
          break;
      }
      look.materials.push_back(m);
    }
    ge::assets::Image flesh;
    flesh.width = flesh.height = gr::kFleshSize;
    flesh.rgba = gr::flesh_texture(7);
    look.images.push_back(flesh);
    meat = static_cast<uint8_t>(look.materials.size());
    ge::assets::Material m;
    m.name = "flesh";
    m.texture = 0;
    look.materials.push_back(m);
  }
  std::vector<Vec3> pose(int32_t frame) const {
    const auto first = man.at.begin() + static_cast<std::ptrdiff_t>(frame) * man.verts;
    return {first, first + man.verts};
  }
};

// One corpse of the figure with its skin on, as it is now.
struct Dead {
  const Figure& fig;
  std::vector<Vec3> pose;
  gr::Corpse corpse;
  gr::Pelt skin;
  gr::Raw raw;
  gr::RawIndex index;
  std::vector<Vec3> at;

  Dead(const Figure& f, int32_t frame, uint32_t seed) : fig(f), pose(f.pose(frame)) {
    std::array<gr::Placed, gr::kMostParts> now, before;
    gr::place_parts(f.hide, pose, now);
    gr::place_parts(f.hide, f.pose((frame + f.man.frames - 1) % f.man.frames), before);
    corpse = gr::make_corpse(f.hide.physique, now, before, 0.1, {0, 0, 0}, seed);
    skin = gr::tie_skin(f.hide, pose, now);
    raw = gr::lay_bare(f.carving, f.hide, skin);
    carry();
  }
  void carry() {
    at.assign(fig.carving.total(), {0, 0, 0});
    gr::carry_skin(fig.hide, skin, corpse, std::span<Vec3>(at.data(), pose.size()));
    gr::carry_raw(fig.carving, raw, corpse, at);
    gr::raw_index(fig.carving, corpse, index);
  }
};

// The corpse's triangles as the labs' model view draws them, a normal a face, with their shadow
// from straight above.
gl::Shape shape_of(const Dead& d, bool shadow) {
  gl::Shape s;
  const gr::Carving& c = d.fig.carving;
  const auto add = [&](const std::vector<uint32_t>& tris, bool flesh) {
    for (size_t t = 0; t < tris.size(); t += 3) {
      const Vec3 a = d.at[tris[t]], b = d.at[tris[t + 1]], e = d.at[tris[t + 2]];
      const Vec3 n = gd::normalized(gd::mul(gd::cross(gd::sub(b, a), gd::sub(e, a)), c.outward));
      for (size_t k = 0; k < 3; ++k) {
        const uint32_t v = tris[t + k];
        const Vec3 p = gd::mul(d.at[v], kMetres);
        const uint8_t part = flesh         ? d.fig.meat
                             : v < c.verts ? d.fig.hide.owner[v]
                                           : d.raw.part[v - c.verts];
        s.idx.push_back(static_cast<uint32_t>(s.part.size()));
        s.pos.insert(s.pos.end(),
                     {static_cast<float>(p.x), static_cast<float>(p.y), static_cast<float>(p.z)});
        s.nrm.insert(s.nrm.end(),
                     {static_cast<float>(n.x), static_cast<float>(n.y), static_cast<float>(n.z)});
        s.part.push_back(part);
        s.top.push_back(0);
        const std::array<float, 2> uv = flesh && v >= c.stump_verts ? c.stump_uv[v - c.stump_verts]
                                                                    : std::array<float, 2>{0, 0};
        s.uv.insert(s.uv.end(), {uv[0], uv[1]});
      }
    }
  };
  add(d.index.skin, false);
  add(d.index.stumps, true);
  if (c.outward < 0)
    for (size_t t = 0; t < s.idx.size(); t += 3) std::swap(s.idx[t + 1], s.idx[t + 2]);
  if (!shadow) return s;
  // Pressed on the floor, dark, facing up.
  const size_t tris = s.idx.size();
  for (size_t t = 0; t < tris; t += 3) {
    std::array<uint32_t, 3> v{s.idx[t], s.idx[t + 1], s.idx[t + 2]};
    const auto x = [&](size_t k) { return s.pos[size_t{3} * v[k]]; };
    const auto z = [&](size_t k) { return s.pos[size_t{3} * v[k] + 2]; };
    if ((x(1) - x(0)) * (z(2) - z(0)) - (z(1) - z(0)) * (x(2) - x(0)) < 0) continue;
    for (const uint32_t k : {v[0], v[2], v[1]}) {
      s.idx.push_back(static_cast<uint32_t>(s.part.size()));
      s.pos.insert(s.pos.end(), {s.pos[size_t{3} * k], 0.004f, s.pos[size_t{3} * k + 2]});
      s.nrm.insert(s.nrm.end(), {0, 1, 0});
      s.part.push_back(static_cast<uint8_t>(d.fig.meat + 1));
      s.top.push_back(0);
      s.uv.insert(s.uv.end(), {0, 0});
    }
  }
  return s;
}

Vec3 middle_of(const gr::Corpse& c) {
  Vec3 sum{0, 0, 0};
  double m = 0;
  for (size_t i = 0; i < static_cast<size_t>(c.parts); ++i) {
    if (c.body->part[i].tissue == gr::Tissue::gear || c.island[i] != c.island[0]) continue;
    sum = gd::mad(sum, c.part[i].at.p, c.body->part[i].mass), m += c.body->part[i].mass;
  }
  return gd::mul(sum, 1 / m);
}

void draw(gl::Picture& pic, int x, int y, const Dead& d, double wide = 1) {
  const Vec3 m = gd::mul(middle_of(d.corpse), kMetres);
  gl::ViewCam cam;
  // It follows a body thrown up, and looks down on one that lies.
  const Vec3 look{m.x, m.y < 1 ? 0.5 * m.y + 0.3 : m.y - 0.2, m.z};
  const Vec3 eye = gd::add(look, gd::mul({1.7, 1.15, 2.7}, wide));
  cam.eye[0] = eye.x, cam.eye[1] = eye.y, cam.eye[2] = eye.z;
  cam.target[0] = look.x, cam.target[1] = look.y, cam.target[2] = look.z;
  cam.fov_deg = 34;
  gl::ViewStyle style;
  style.background = {38, 41, 48};
  gl::draw_shape(pic, x, y, kW - 2, kH - 2, cam, d.fig.look, shape_of(d, true), style, 0);
}

struct Death {
  const char* id;
  const char* title;
  gr::Blow::Kind kind;
  Vec3 at, push;
  double harm;
};

const Death kDeaths[] = {
    {"chest", "A ROUND IN THE CHEST", gr::Blow::round, {4, 41, 1}, {-70, 5, 0}, 0},
    {"head", "A ROUND IN THE HEAD", gr::Blow::round, {3, 52, 0}, {-60, 5, 5}, 0},
    {"back", "PELLETS IN THE BACK", gr::Blow::shot, {-4, 40, -2}, {110, 10, 0}, 0},
    {"knee", "A ROUND IN THE KNEE", gr::Blow::round, {1, 14, 4}, {-40, 0, 5}, 0},
    {"blade", "A BLADE FROM THE SIDE", gr::Blow::blade, {0, 42, 7}, {10, 0, -80}, 0.5},
    {"blast", "A BLAST AHEAD OF IT", gr::Blow::blast, {40, 3, 10}, {-450, 160, 0}, 0.1},
    {"none", "NO BLOW: IT BLED OUT", gr::Blow::fall, {0, 0, 0}, {0, 0, 0}, 0},
};

double widest_gap(const gr::Corpse& c) {
  double most = 0;
  for (size_t i = 1; i < static_cast<size_t>(c.parts); ++i) {
    const gr::Solid& s = c.body->part[i];
    if (s.parent < 0 || c.joint[i].torn) continue;
    const gr::Placed &a = c.part[static_cast<size_t>(s.parent)].at, &b = c.part[i].at;
    most = std::max(most, gd::length(gd::sub(gd::add(a.p, gr::turn_vec(a.q, s.at_parent)),
                                             gd::add(b.p, gr::turn_vec(b.q, s.at_self)))));
  }
  return most;
}

double past_range(const gr::Corpse& c) {
  double most = 0;
  for (size_t i = 1; i < static_cast<size_t>(c.parts); ++i) {
    if (c.joint[i].torn) continue;
    for (size_t k = 0; k < 3; ++k) {
      const gr::Joint& j = c.joint[i];
      most = std::max({most, c.body->part[i].lo[k] - j.spare_lo[k] - j.angle[k],
                       j.angle[k] - c.body->part[i].hi[k] - j.spare_hi[k]});
    }
  }
  return most * 57.29577951308232;
}

// How far the joints swing to and fro on the floor: all they turn from half a second after he lies
// on his chest or his back, beyond how far they end from where they were.
struct Swing {
  std::array<gr::Quat, gr::kMostParts> first{}, was{};
  double lain_s = 0, turned = 0;

  static double between(const gr::Quat& a, const gr::Quat& b) {
    return gd::length(gr::turn_of(ge::core::multiply(b, gr::inverse(a))));
  }
  void step(const gr::Corpse& c, size_t chest) {
    lain_s = lain_s > 0 || c.touching[chest] ? lain_s + kDt : 0;
    for (size_t i = 1; i < static_cast<size_t>(c.parts); ++i) {
      const auto up = static_cast<size_t>(c.body->part[i].parent);
      const gr::Quat now = ge::core::multiply(gr::inverse(c.part[up].at.q), c.part[i].at.q);
      if (lain_s <= 0.5 || c.joint[i].torn)
        first[i] = now;
      else
        turned += between(was[i], now);
      was[i] = now;
    }
  }
  double each(int32_t parts) const {  // radians a joint
    double sum = turned;
    for (size_t i = 1; i < static_cast<size_t>(parts); ++i) sum -= between(first[i], was[i]);
    return sum / (parts - 1);
  }
};

double stretched_share(const Dead& d) {
  int64_t edges = 0, far = 0;
  const std::vector<uint32_t>& t = d.index.skin;
  for (size_t k = 0; k < t.size(); ++k) {
    const uint32_t a = t[k], b = t[k % 3 == 2 ? k - 2 : k + 1];
    if (a >= d.pose.size() || b >= d.pose.size()) continue;
    const double was = std::max(gd::length(gd::sub(d.pose[a], d.pose[b])), 1.1);
    ++edges, far += gd::length(gd::sub(d.at[a], d.at[b])) > 1.6 * was;
  }
  return 100.0 * static_cast<double>(far) / static_cast<double>(std::max<int64_t>(edges, 1));
}

void deaths(gl::Lab& lab, const Figure& fig) {
  constexpr double kMoments[8] = {0, 0.15, 0.3, 0.5, 0.75, 1.1, 1.8, 3.9};
  const auto rows_n = static_cast<int>(std::size(kDeaths));
  gl::Picture sheet = gl::create_picture(8 * kW, rows_n * (kH + 14), {18, 19, 22});
  std::vector<std::vector<std::string>> rows;
  const gr::BoxWorld floor;
  const gr::World world = gr::world_of(floor);
  const gr::CorpseSettings set;
  double step_us = 0;
  int64_t steps = 0;
  for (int r = 0; r < rows_n; ++r) {
    const Death& death = kDeaths[r];
    Dead d(fig, 5 + 2 * r, static_cast<uint32_t>(r + 1));
    gr::Blow b;
    b.kind = death.kind, b.at = death.at, b.push = death.push, b.harm = death.harm;
    gr::strike(d.corpse, b);
    const int32_t chest = fig.man.skeleton.find("chest");
    double gap = 0, past = 0, low = 0, lies = 0, stretch = 0, rest = -1, down = -1;
    // The most energy a step ever added, and how far the joints swing on the floor.
    double made = 0, had = gr::energy(d.corpse, set.gravity);
    Swing swing;
    std::vector<gl::Picture> film;
    size_t shown = 0;
    gl::draw_text(sheet, 4, r * (kH + 14) + 3,
                  std::string(death.title) + ": " + gr::manner_name(d.corpse.nerves.manner),
                  {230, 230, 235});
    for (int i = 0; i <= 6 * 120; ++i) {
      const double t = i * kDt;
      const bool now = shown < 8 && t >= kMoments[shown] - 1e-9;
      const bool frame = lab.arg_bool("film") && i % 4 == 0 && t < 4;
      if (now || frame || i % 12 == 0) {
        d.carry();
        lies = 0;
        for (size_t v = 0; v < d.pose.size(); ++v) lies = std::min(lies, d.at[v].y);
        low = std::min(low, lies);
        stretch = std::max(stretch, stretched_share(d));
      }
      if (now) {
        const int x = static_cast<int>(shown) * kW, y = r * (kH + 14) + 13;
        draw(sheet, x, y, d);
        gl::draw_text(sheet, x + 4, y + 4, num(t, 2) + " S", {200, 205, 215});
        ++shown;
      }
      if (frame) {
        film.push_back(gl::create_picture(kW, kH, {18, 19, 22}));
        draw(film.back(), 0, 0, d);
      }
      const auto t0 = std::chrono::steady_clock::now();
      gr::step_corpse(d.corpse, world, set, kDt);
      if (t < 1.5) {
        step_us += std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0)
                       .count();
        ++steps;
      }
      const double has = gr::energy(d.corpse, set.gravity);
      if (!d.corpse.squats) made = std::max(made, has - had);
      had = has;
      swing.step(d.corpse, static_cast<size_t>(chest));
      gap = std::max(gap, widest_gap(d.corpse));
      past = std::max(past, past_range(d.corpse));
      const bool low_now = d.corpse.part[static_cast<size_t>(chest)].at.p.y < 0.2 * d.corpse.height;
      down = !low_now ? -1 : down < 0 ? d.corpse.time : down;
      rest = !gr::resting(d.corpse) ? -1 : rest < 0 ? d.corpse.time : rest;
    }
    const std::string which = std::string("death '") + death.id + "'";
    if (rest < 0) lab.fail(which + " is not at rest after 6 s", "see settle in corpse_step.cpp");
    if (down < 0) lab.fail(which + " ends with its chest up", "see topples in corpse_step.cpp");
    if (made > 0.001)
      lab.fail(which + " gained " + num(100 * made, 2) + "% of its weight x height in one step",
               "a dead body makes no energy: see speeds_after in corpse_solve.cpp");
    const double wobble = swing.each(d.corpse.parts);
    if (wobble > 0.1)
      lab.fail(which + " wobbles on the floor: its joints swung " + num(wobble, 2) + " rad each",
               "see joint_holds in corpse_solve.cpp");
    if (past_range(d.corpse) > 15)
      lab.fail(which + " lies with a joint past its range", "see joint_range in corpse_solve.cpp");
    // A heel may dip for a moment as a leg gives way; what lies there lies on the floor.
    if (low < -0.04 * d.corpse.height || lies < -0.01 * d.corpse.height)
      lab.fail(which + " has its skin in the floor", "see bear in corpse_solve.cpp and press.hpp");
    rows.push_back({death.id, gr::manner_name(d.corpse.nerves.manner), num(down, 2), num(rest, 2),
                    num(gap, 2), num(past, 0), num(-low, 2), num(stretch, 2), num(100 * made, 3),
                    num(wobble, 2)});
    lab.metric(std::string(death.id) + "-rest", rest, "s");
    if (!film.empty())
      lab.attach(std::string(death.id) + ".gif", gl::encode_gif_frames(film, 3), gl::Det::measured);
  }
  lab.table({"every death",
             {"death", "manner", "down-s", "rest-s", "gap-units", "past-range-deg", "sunk-units",
              "skin-stretched-%", "energy-made-%", "wobble-rad"},
             rows});
  lab.metric("step", step_us / static_cast<double>(std::max<int64_t>(steps, 1)), "us",
             gl::Det::measured);
  lab.shot(
      {"deaths",
       "HOW IT DIES, BY WHAT KILLED IT",
       "A made-up human 56 units tall with a rifle, walking when it is killed; a row a blow, "
       "eight moments from the last living frame (0 s) to rest. Beside each blow the way its "
       "nerves let go.",
       "knees and hips give before the trunk comes down, limbs bend only the way they can, "
       "nothing floats or sinks, each death differs, and the last picture is a body lying down",
       {{"gravity", "800"}, {"step", "1/120 s"}}},
      sheet);
}

void tears(gl::Lab& lab, const Figure& fig) {
  constexpr double kMoments[6] = {0, 0.1, 0.25, 0.5, 1.0, 3.0};
  struct Row {
    const char* title;
    double force;  // a burst's; 0: the joint named
    const char* joint;
    bool hangs;
  };
  const Row kRows[] = {{"A LEG TORN OFF AT THE HIP", 0, "thigh.r", false},
                       {"AN ARM HANGING BY ITS SKIN", 0, "arm.r", true},
                       {"A BURST OF FORCE 1.6", 1.6, "", false},
                       {"A BURST OF FORCE 3", 3, "", false},
                       {"A BURST OF FORCE 8", 8, "", false}};
  const auto n = static_cast<int>(std::size(kRows));
  gl::Picture sheet = gl::create_picture(6 * kW, n * (kH + 14), {18, 19, 22});
  const gr::BoxWorld floor;
  const gr::World world = gr::world_of(floor);
  for (int r = 0; r < n; ++r) {
    const Row& row = kRows[r];
    Dead d(fig, 7, 3);
    if (row.force > 0) {
      gr::burst(d.corpse, {14, 18, 3}, {-150, 130, 0}, row.force);
    } else {
      gr::Blow b;
      b.kind = gr::Blow::blade;
      b.at = {2, 36, 9};
      b.push = {-50, 0, -40};
      gr::strike(d.corpse, b);
      const int32_t part = fig.man.skeleton.find(row.joint);
      if (row.hangs)
        gr::hang(d.corpse, part);
      else
        gr::tear(d.corpse, part);
    }
    gl::draw_text(sheet, 4, r * (kH + 14) + 3, row.title, {230, 230, 235});
    size_t shown = 0;
    for (int i = 0; shown < 6; ++i) {
      if (i * kDt >= kMoments[shown] - 1e-9) {
        d.carry();
        const int x = static_cast<int>(shown) * kW, y = r * (kH + 14) + 13;
        draw(sheet, x, y, d, row.force > 0 ? 1.15 : 0.9);
        gl::draw_text(sheet, x + 4, y + 4, num(i * kDt, 2) + " S", {200, 205, 215});
        ++shown;
      }
      gr::step_corpse(d.corpse, world, {}, kDt);
    }
  }
  lab.shot({"tears",
            "HOW IT COMES APART, BY FORCE",
            "The same body opened at a joint, held by a strip of skin, and burst with growing "
            "force; six moments from the blow on.",
            "stumps show flesh round a bone and close the hole, a torn leg keeps its knee and its "
            "foot, the hanging arm swings from its shoulder, more comes off the harder it is hit",
            {{"gravity", "800"}, {"seed", "3"}}},
           sheet);

  // By force, over seeds: how many joints open.
  std::vector<std::vector<std::string>> rows;
  double last = 0;
  for (const double force : {0.8, 1.6, 3.0, 5.0, 8.0}) {
    double torn = 0, hung = 0, pieces = 0;
    constexpr int kSeeds = 12;
    for (int s = 1; s <= kSeeds; ++s) {
      Dead d(fig, s, static_cast<uint32_t>(s));
      gr::burst(d.corpse, {14, 18, 3}, {-150, 130, 0}, force);
      for (size_t i = 1; i < static_cast<size_t>(d.corpse.parts); ++i) {
        if (d.corpse.body->part[i].tissue == gr::Tissue::gear) continue;
        torn += d.corpse.joint[i].torn && !d.corpse.joint[i].hanging;
        hung += d.corpse.joint[i].hanging;
        pieces += d.corpse.island[i] == static_cast<int32_t>(i);
      }
    }
    if (torn < last)
      lab.fail("a burst of force " + num(force, 1) + " tears fewer joints than a softer one",
               "see burst in corpse_make.cpp");
    last = torn;
    rows.push_back(
        {num(force, 1), num(torn / kSeeds, 2), num(hung / kSeeds, 2), num(1 + pieces / kSeeds, 2)});
  }
  lab.table({"joints opened by a burst, mean of 12 bodies",
             {"force", "torn", "hanging", "pieces"},
             rows});
}

// The body as marked with the joint over `part` turned to `angle` round its axis `axis` (0 flex,
// 2 the side way: the frame's x and z), and all below it along.
void bend(Dead& d, int32_t part, size_t axis, double angle) {
  for (size_t i = 0; i < static_cast<size_t>(d.corpse.parts); ++i) {
    const gr::Solid& s = d.corpse.body->part[i];
    gr::Placed& at = d.corpse.part[i].at;
    if (s.parent < 0) {
      at = {s.bind_q, s.bind_p};
      continue;
    }
    const gr::Solid& up = d.corpse.body->part[static_cast<size_t>(s.parent)];
    const gr::Placed& p = d.corpse.part[static_cast<size_t>(s.parent)].at;
    const gr::Quat back = gr::inverse(up.bind_q);
    gr::Quat own = ge::core::multiply(back, s.bind_q);
    if (static_cast<int32_t>(i) == part)
      own =
          ge::core::multiply(s.neutral, ge::core::from_axis_angle(axis == 0, 0, axis == 1, angle));
    at.q = ge::core::multiply(p.q, own);
    at.p = gd::sub(gd::add(p.p, gr::turn_vec(p.q, s.at_parent)), gr::turn_vec(at.q, s.at_self));
  }
}

void joints(gl::Lab& lab, const Figure& fig) {
  constexpr const char* kNames[] = {"arm.r",  "fore.r", "hand.r", "thigh.r",
                                    "shin.r", "foot.r", "chest",  "head"};
  gl::Picture sheet = gl::create_picture(8 * kW, 4 * (kH + 14), {18, 19, 22});
  std::vector<std::vector<std::string>> rows;
  constexpr double kDeg = 57.29577951308232;
  for (int j = 0; j < 8; ++j) {
    const int32_t part = fig.man.skeleton.find(kNames[j]);
    const gr::Solid& s = fig.hide.physique.part[static_cast<size_t>(part)];
    for (int k = 0; k < 4; ++k) {
      const size_t axis = k < 2 ? 0 : 1;
      const double angle = k % 2 == 0 ? s.lo[axis] : s.hi[axis];
      Dead d(fig, 0, 1);
      bend(d, part, axis, angle);
      d.carry();
      const int x = j * kW, y = k * (kH + 14);
      draw(sheet, x, y + 13, d, 0.95);
      gl::draw_text(
          sheet, x + 4, y + 3,
          std::string(kNames[j]) + (axis == 0 ? " FLEX " : " SIDE ") + num(angle * kDeg, 0),
          {230, 230, 235});
    }
    rows.push_back({kNames[j], num(s.lo[0] * kDeg, 0), num(s.hi[0] * kDeg, 0),
                    num(s.lo[1] * kDeg, 0), num(s.hi[1] * kDeg, 0), num(s.lo[2] * kDeg, 0),
                    num(s.hi[2] * kDeg, 0)});
  }
  lab.table({"how far each joint bends, degrees",
             {"part", "flex-lo", "flex-hi", "side-lo", "side-hi", "twist-lo", "twist-hi"},
             rows});
  lab.shot({"joints",
            "HOW FAR EACH JOINT BENDS",
            "The body standing with one joint turned to the end of its range: flex to its lowest "
            "and highest angle above, the side way below.",
            "no pose a person could not take: a knee and an elbow fold one way only, a head never "
            "reaches its back, skin stays whole round every bend",
            {}},
           sheet);
}

void run(gl::Lab& lab) {
  Figure fig;
  ge::assets::Material shadow;
  shadow.name = "shadow";
  shadow.rgb[0] = shadow.rgb[1] = shadow.rgb[2] = 0.012f;
  fig.look.materials.push_back(shadow);
  deaths(lab, fig);
  tears(lab, fig);
  joints(lab, fig);
}

const gl::LabSpec kSpec{
    "ragdoll-falls",
    gl::LabKind::scenario,
    "engine",
    "engine/ragdoll (the corpse: solver, nerves, tears, the hide and the cut)",
    "assets",
    "How does a body die, come apart and bend?",
    {{"film", "0", "attach every death as a GIF beside the report", true}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
