// games/shooters_edge/client/figures/figures_living.hpp: a light of the moment handed to the living
// light falls off as the modern look's does, a light keeps its seat while brighter ones come and
// go, which maps are lit so, a map's family says how it is lit until the player does, a posed
// model's box holds every vertex of it, and what is carried far off in one frame (a teleporter) is
// lit there by the lamps of the new place; and the light at a point, for smoke and marks.
//
// ge:summary Test: the window's living light: guests of the moment's lights, their seats,
// ge:summary a pose's box, a teleport
// ge:keywords test r_living living-light guest_of seat_guests guest-slot pose_box figures
// ge:keywords living_held living_figure teleport living_at smoke-light
// ge:skill testing shooter
#include "shooters_edge/client/figures/figures_living.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "bake/trace.hpp"
#include "bsp/app/draw_data.hpp"
#include "bsp/living.hpp"
#include "bsp/map.hpp"
#include "check.hpp"
#include "relight/field.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/world/world_living.hpp"

namespace {

using namespace shooters_edge::client;
using ge::bsp::app::DynamicLight;

DynamicLight light_at(double x, double bright, int entity = 0) {
  DynamicLight l;
  l.pos[0] = x;
  l.radius = 6;
  l.colour[0] = l.colour[1] = l.colour[2] = bright;
  l.entity = entity;
  return l;
}

}  // namespace

// At 3 m the guest lights a face as the classic's straight line does (radius 6: half), short of
// the edge's easing, and nothing at its reach.
TEST(guest_falls_as_the_modern_look) {
  const ge::bake::Light g = guest_of(light_at(0, 2), 1.5, false);
  const double at3 = g.colour[0] * ge::relight::lamp_fall(g, 3);
  const double eased = std::pow(1 - std::pow(0.5, 4), 2);
  CHECK(std::fabs(at3 - 2 * 1.5 * 0.5 * eased) < 1e-9);
  CHECK(ge::relight::lamp_fall(g, 6) == 0);
}

// A light that ends before those 3 m (a power's glow, a bolt's) is matched halfway out, so it
// lights what it stands beside and throws its shadows.
TEST(guest_of_a_short_reach_still_lights) {
  for (const double reach : {2.0, 3.0, 4.5}) {
    DynamicLight l = light_at(0, 1);
    l.radius = reach;
    const ge::bake::Light g = guest_of(l, 1, false);
    const double eased = std::pow(1 - std::pow(0.5, 4), 2);
    CHECK(g.colour[0] * ge::relight::lamp_fall(g, reach / 2) >= 0.5 * eased - 1e-9);
    CHECK(ge::relight::lamp_fall(g, reach) == 0);
  }
}

// A wide glow (a power's round the whole body) is as bright where it is matched, and gentler on the
// wall right beside it.
TEST(guest_of_a_wide_glow_spares_the_wall_beside_it) {
  DynamicLight l = light_at(0, 1);
  const ge::bake::Light point = guest_of(l, 1, false);
  l.wide_m = 1.5;
  const ge::bake::Light wide = guest_of(l, 1, false);
  const auto at = [](const ge::bake::Light& g, double m) {
    return g.colour[0] * ge::relight::lamp_fall(g, m);
  };
  CHECK(std::fabs(at(wide, 3) - at(point, 3)) < 1e-9);
  CHECK(at(wide, 0.5) < 0.5 * at(point, 0.5));
}

// A light told as a share of what a wall holds lights an ordinary wall by that share: a full one,
// not the third that left a rocket's glow unseen on the wall beside it.
TEST(guest_told_by_the_wall_lights_a_whole_walls_share) {
  DynamicLight l = light_at(0, 1);
  l.of_wall = true;
  const ge::bake::Light g = guest_of(l, 1, false);
  const double eased = std::pow(1 - std::pow(0.5, 4), 2);
  CHECK(std::fabs(g.colour[0] * ge::relight::lamp_fall(g, 3) - 0.5 * eased) < 1e-9);
}

TEST(guests_keep_their_seats) {
  GuestSeats seats;
  const double eye[3] = {0, 0, 0};
  const std::vector<DynamicLight> first = {light_at(1, 1, 7), light_at(3, 2, 9)};
  seat_guests(seats, first, 1, false, eye);
  CHECK(seats.lights.size() == 2);
  const auto seat_of = [&](int entity) {
    return std::find(seats.entity.begin(), seats.entity.end(), entity) - seats.entity.begin();
  };
  const auto seven = seat_of(7);
  // A brighter light comes and 9 goes: 7 stays where it was, moved on.
  const std::vector<DynamicLight> second = {light_at(2, 9, 11), light_at(1.5, 1, 7)};
  seat_guests(seats, second, 1, false, eye);
  CHECK(seat_of(7) == seven);
  CHECK(seats.lights[size_t(seven)].pos[0] == 1.5);
  CHECK(seat_of(11) != seven);
  // More than there are seats for: the brightest at the eye are kept.
  std::vector<DynamicLight> many;
  many.reserve(40);
  for (int i = 0; i < 40; i++) many.push_back(light_at(i * 0.1, 1 + i, 100 + i));
  seat_guests(seats, many, 1, false, eye);
  CHECK(seats.lights.size() == ge::render::kRelightGuests);
  CHECK(size_t(seat_of(139)) < seats.lights.size());
  CHECK(size_t(seat_of(100)) == seats.lights.size());
  // A bright detail of a wall is no guest.
  DynamicLight accent = light_at(1, 5);
  accent.accent = true;
  seat_guests(seats, std::vector<DynamicLight>{accent}, 1, false, eye);
  CHECK(seats.lights.empty());
  // A light told as a share of the wall's own (a Quake III Arena gun's flash) is one, softer on a
  // wall right beside it.
  DynamicLight flash = light_at(1, 5);
  flash.of_wall = true;
  seat_guests(seats, std::vector<DynamicLight>{flash}, 1, false, eye);
  CHECK(seats.lights.size() == 1 && seats.lights[0].colour[0] > 0);
  const ge::bake::Light plain = guest_of(light_at(1, 5), 1, false);
  const auto beside = [](const ge::bake::Light& l) {
    return l.colour[0] * ge::relight::lamp_fall(l, 0.3);
  };
  CHECK(beside(seats.lights[0]) < 0.5 * beside(plain));
}

TEST(a_seat_is_not_lost_to_a_light_hardly_brighter) {
  const double eye[3] = {0, 0, 0};
  // Fifteen seats, sixteen lights: the last two trade places in brightness, and the seated one
  // stays until the other is well past it.
  const auto round = [&](GuestSeats& seats, double a, double b) {
    std::vector<DynamicLight> l;
    l.reserve(ge::render::kRelightGuests + 1);
    for (int i = 0; i < int(ge::render::kRelightGuests) - 1; i++)
      l.push_back(light_at(i * 0.1, 50, 100 + i));
    l.push_back(light_at(2, a, 1));
    l.push_back(light_at(2, b, 2));
    seat_guests(seats, l, 1, false, eye);
    const auto in = [&](int e) {
      return std::find(seats.entity.begin(), seats.entity.end(), e) != seats.entity.end();
    };
    CHECK(in(1) != in(2));
    return in(1);
  };
  GuestSeats seats;
  CHECK(round(seats, 10, 9));
  CHECK(round(seats, 10, 12));
  CHECK(!round(seats, 10, 15));
  CHECK(!round(seats, 12, 10));
}

// The colours a game tells its flashes in: a pure yellow gets its blue and leans to red at the same
// luminance, an orange one deepens, white stays white, and the brightest channel's rule raises it.
TEST(guest_colours_are_light) {
  const auto of = [](double r, double g, double b, bool as_grey) {
    DynamicLight l = light_at(0, 1);
    l.colour[0] = r, l.colour[1] = g, l.colour[2] = b;
    return guest_of(l, 1, as_grey);
  };
  const auto luma = [](const ge::bake::Light& l) {
    return 0.2126 * l.colour[0] + 0.7152 * l.colour[1] + 0.0722 * l.colour[2];
  };
  const ge::bake::Light white = of(1, 1, 1, false), yellow = of(1, 1, 0, false);
  CHECK(white.colour[0] == white.colour[1] && white.colour[1] == white.colour[2]);
  CHECK(std::fabs(yellow.colour[1] / yellow.colour[0] - 0.8) < 1e-9);
  CHECK(std::fabs(yellow.colour[2] / yellow.colour[0] - 0.32) < 1e-9);
  CHECK(std::fabs(luma(yellow) / luma(white) - (0.2126 + 0.7152)) < 1e-9);
  const ge::bake::Light gun = of(1, 0.7, 0.35, false), raised = of(1, 0.7, 0.35, true);
  CHECK(gun.colour[1] / gun.colour[0] < 0.6);
  CHECK(luma(raised) > 1.4 * luma(gun) && luma(raised) <= luma(white) + 1e-9);
  CHECK(of(1, 1, 1, true).colour[0] == white.colour[0]);
}

TEST(pose_box_holds_the_model) {
  ge::render::MorphModel shape;
  shape.positions = {{-1, 0, 0, 2, 0, 0, 0, 3, 0}};
  ge::render::MorphPose pose;
  pose.position[0] = 10;
  pose.rotation[1] = pose.rotation[3] = std::sqrt(0.5f);  // a quarter turn about y: x to -z
  pose.scale = 2;
  float lo[3], hi[3];
  pose_box(shape, pose, lo, hi);
  CHECK(std::fabs(lo[0] - 10) < 1e-4 && std::fabs(hi[0] - 10) < 1e-4);
  CHECK(std::fabs(lo[1]) < 1e-4 && std::fabs(hi[1] - 6) < 1e-4);
  CHECK(std::fabs(lo[2] + 4) < 1e-4 && std::fabs(hi[2] - 2) < 1e-4);
}

// A long floor with four lamps over one end and one over the other.
ge::bsp::app::BspLiving two_ends() {
  auto light = std::make_shared<ge::bsp::LivingLight>();
  ge::bake::Scene& scene = light->world.scene;
  scene.positions = {0, 0, 0, 0, 0, 4, 30, 0, 4, 30, 0, 0};
  scene.indices = {0, 1, 2, 0, 2, 3};
  scene.materials.resize(1);
  scene.tri_material = {0, 0};
  scene.tri_chart = {ge::bake::kNoChart, ge::bake::kNoChart};
  for (const double x : {1.0, 1.5, 2.0, 2.5, 28.0}) {
    ge::bake::Light l;
    l.pos[0] = x;
    l.pos[1] = 2;
    l.pos[2] = 2;
    l.reach = 6;
    scene.lights.push_back(l);
  }
  light->tree = ge::bake::build_bvh(scene);
  ge::relight::Spec spec;
  spec.spacing = 0.25;
  light->field = ge::relight::build_field(scene, spec);
  ge::bsp::app::BspLiving world;
  world.light = light;
  world.levels.assign(scene.lights.size(), 1.0f);
  world.share = 0.1f;
  return world;
}

// A held weapon at the first end has every seat for a lamp taken; carried to the other end between
// two frames it is lit by that end's lamp at once, not by four that fade.
TEST(held_light_follows_a_teleport) {
  const ge::bsp::app::BspLiving world = two_ends();
  FiguresLiving::Kept kept;
  ge::viewmodel::Probe probe;
  std::vector<ge::viewmodel::PointLight> lamps;
  const double first[3] = {1.75, 1, 2}, other[3] = {28, 1, 2};
  living_held(kept, world, first, 1.0, probe, lamps);
  CHECK(lamps.size() == 4);
  lamps.clear();
  living_held(kept, world, other, 1.016, probe, lamps);
  CHECK(lamps.size() == 1);
  if (lamps.size() == 1) CHECK(std::fabs(lamps[0].position[0] - 28.0) < 1e-6);
}

// A figure back in sight where it stood still knows its light: at once after a moment away, and
// looked at again a part a frame after a long time. Carried off, it asks for everything anew.
TEST(a_figure_back_in_sight_keeps_its_light) {
  const ge::bsp::app::BspLiving world = two_ends();
  FiguresLiving f;
  const auto frame = [&](double t, double x, bool shown) {
    begin_living_figures(f, &world, t);
    const float lo[3] = {float(x) - 0.4f, 0, 1.6f}, hi[3] = {float(x) + 0.4f, 1.8f, 2.4f};
    if (shown) CHECK(living_figure(f, 7, lo, hi) == 0);
  };
  const auto looked = [&](uint32_t turn) {  // the parts looked at on that turn
    const ge::relight::BodyMemory& m = f.kept.at(7).memory;
    return std::ranges::count_if(m.part, [&](const auto& p) { return p.turn == turn; });
  };
  frame(1.0, 1.75, true);
  const uint32_t first = f.kept.at(7).memory.turn - 1;
  CHECK(looked(first) == 4);
  frame(1.1, 1.75, false);
  frame(1.2, 1.75, true);
  CHECK(looked(first) == 4 && f.kept.at(7).memory.turn == first + 2);
  frame(3.0, 1.75, true);  // long away
  CHECK(looked(first + 2) == 1 && looked(first) == 0);
  for (uint32_t n = 3; n < 6; ++n) frame(3.0 + 0.01 * n, 1.75, true);
  for (uint32_t n = 2; n < 6; ++n) CHECK(looked(first + n) == 1);
  frame(3.2, 28, true);  // carried to the other end
  CHECK(looked(f.kept.at(7).memory.turn - 1) == 4);
}

// A gun's flash beside a figure with four lamps already: named among them on the frame it shines,
// so it lights him and throws his shadow in the frame or two it lasts, and gone with it. How far he
// reaches is the box's corners', or what the caller says.
TEST(a_flash_takes_a_place_among_a_figures_lamps_at_once) {
  const ge::bsp::app::BspLiving world = two_ends();
  const auto still = uint16_t(world.light->world.scene.lights.size());
  FiguresLiving f;
  const float lo[3] = {1.35f, 0, 1.6f}, hi[3] = {2.15f, 1.8f, 2.4f};
  const auto named = [&](double t, float round) {
    begin_living_figures(f, &world, t);
    CHECK(living_figure(f, 7, lo, hi, nullptr, round) == 0);
    return std::ranges::count(f.kept.at(7).shown.lamp, still);
  };
  CHECK(named(1.0, 0) == 0);
  CHECK(std::ranges::count(f.kept.at(7).shown.lamp, ge::relight::kNoLamp) == 0);
  CHECK(f.figures[0].radius > 1.0f);
  f.guests.lights = {guest_of(light_at(4.5, 40), 1, false)};
  f.guests.entity = {0};
  CHECK(named(1.014, 0.7f) == 1);
  CHECK(f.figures[0].radius == 0.7f);
  f.guests.lights.clear();
  f.guests.entity.clear();
  for (int n = 2; n < 200; ++n) named(1 + 0.014 * n, 0);
  CHECK(named(4.0, 0) == 0);
}

// The glow of a powerup he carries, far brighter on him than a blast across the room, is no lamp of
// his and takes none of the blast's place among the lamps that throw his shadow.
TEST(a_figures_own_glow_leaves_a_blast_his_shadow) {
  const ge::bsp::app::BspLiving world = two_ends();
  const auto still = uint16_t(world.light->world.scene.lights.size());
  const float lo[3] = {1.35f, 0, 1.6f}, hi[3] = {2.15f, 1.8f, 2.4f};
  FiguresLiving f;
  f.guests.lights = {guest_of(light_at(1.9, 40), 50, false), guest_of(light_at(4.5, 40), 1, false)};
  f.guests.entity = {7, 0};
  begin_living_figures(f, &world, 1.0);
  CHECK(living_figure(f, 7, lo, hi) == 0);
  const auto& lamps = f.figures[0].light->lamp;
  CHECK(std::ranges::count(lamps, still) == 0);
  CHECK(std::ranges::count(lamps, uint16_t(still + 1)) == 1);
}

// Without figures' shadows (a ruleset's r_shadows_live 0) a flash still lights the figure beside
// it, but takes no place among the lamps that throw its shadow, and the figure throws none.
TEST(without_shadows_a_flash_lights_a_figure_and_throws_none) {
  const ge::bsp::app::BspLiving world = two_ends();
  const auto still = uint16_t(world.light->world.scene.lights.size());
  const float lo[3] = {1.35f, 0, 1.6f}, hi[3] = {2.15f, 1.8f, 2.4f};
  const auto lit = [&](bool flash) {
    FiguresLiving f;
    if (flash) {
      f.guests.lights = {guest_of(light_at(4.5, 40), 1, false)};
      f.guests.entity = {0};
    }
    begin_living_figures(f, &world, 1.0, false);
    CHECK(living_figure(f, 7, lo, hi) == 0);
    CHECK(f.figures[0].radius == 0);
    CHECK(std::ranges::count(f.figures[0].light->lamp, still) == 0);
    float all = 0;
    for (const auto& side : f.figures[0].light->cube) all += side[0] + side[1] + side[2];
    return all;
  };
  CHECK(lit(true) > lit(false));
}

// The least light a game gives its figures: one the lamps light better is left alone, one in the
// dark takes it from the room in its colour, a side turned from the lamps has the game's, and a
// lamp is raised so far and no further.
TEST(a_figure_keeps_the_least_light_its_game_gives_it) {
  const ge::bsp::app::BspLiving world = two_ends();
  FiguresLiving f;
  const auto lit =
      [&](double x,
          const std::array<std::array<float, 3>, 6>& least) -> const ge::relight::BodyLight& {
    begin_living_figures(f, &world, 1);
    const float lo[3] = {float(x) - 0.4f, 0, 1.6f}, hi[3] = {float(x) + 0.4f, 1.8f, 2.4f};
    CHECK(living_figure(f, 7, lo, hi) == 0);
    float sides[6][3];
    for (size_t s = 0; s < 6; ++s) std::copy_n(least[s].data(), 3, sides[s]);
    least_living_light(f, 7, sides);
    return *f.figures[0].light;
  };
  const auto even = [](std::array<float, 3> c) {
    return std::array<std::array<float, 3>, 6>{c, c, c, c, c, c};
  };
  const auto light_of = [](const float side[3]) {
    return 0.2126f * side[0] + 0.7152f * side[1] + 0.0722f * side[2];
  };
  CHECK(world.relight.settings.bright == 1 && world.relight.settings.dark == 0);
  CHECK(&lit(1.75, even({0, 0, 0})) == &f.kept.at(7).shown);
  // In the dark between the lamps: every side as bright as asked for, in its colour.
  const ge::relight::BodyLight& far = lit(15, even({0.4f, 0.2f, 0.1f}));
  CHECK(&far == &f.kept.at(7).lifted);
  CHECK(std::fabs(far.cube[3][0] / far.cube[3][1] - 2) < 0.05f);
  const float asked = 0.2126f * 0.4f + 0.7152f * 0.2f + 0.0722f * 0.1f;
  for (const auto& side : far.cube) CHECK(light_of(side) <= asked + 0.01f);
  CHECK(std::fabs(light_of(far.cube[3]) - asked) < 0.01f);  // under it, where no lamp is
  // Under the lamps, bright enough on the whole: only the side turned from them is helped.
  lit(1.75, even({0, 0, 0}));
  std::array<std::array<float, 3>, 6> below = even({0, 0, 0});
  const float off_floor = f.kept.at(7).shown.cube[3][0];
  below[3].fill(2 * off_floor);
  const ge::relight::BodyLight& lee = lit(1.75, below);
  CHECK(lee.gain == f.kept.at(7).shown.gain);
  CHECK(std::fabs(light_of(lee.cube[3]) - 2 * off_floor) < 0.01f);
  CHECK(lee.cube[2][0] == f.kept.at(7).shown.cube[2][0]);
  const ge::relight::BodyLight& raised = lit(28, even({500, 500, 500}));
  CHECK(raised.gain == 4 * f.kept.at(7).shown.gain);
  CHECK(raised.cube[0][0] > f.kept.at(7).shown.cube[0][0]);
}

// What the shots leave takes the light where it is: most under the lamps, some under the one, none
// far from both, and a face turned from every lamp less than one turned to them.
TEST(a_point_is_lit_by_the_lamps_it_sees) {
  const ge::bsp::app::BspLiving world = two_ends();
  const double four[3] = {1.75, 0, 2}, one[3] = {28, 0, 2}, dark[3] = {15, 0, 2};
  const double up[3] = {0, 1, 0}, down[3] = {0, -1, 0}, air[3] = {1.75, 1, 2};
  float at_four[3], at_one[3], at_dark[3], above[3], below[3], round[3];
  living_at(world, four, up, at_four);
  living_at(world, one, up, at_one);
  living_at(world, dark, up, at_dark);
  CHECK(at_four[0] > 2 * at_one[0]);
  CHECK(at_one[0] > 0);
  CHECK(at_dark[0] < 0.05f * at_one[0]);
  living_at(world, air, up, above);
  living_at(world, air, down, below);
  living_at(world, air, nullptr, round);  // smoke: no face of its own
  CHECK(above[0] > 2 * below[0]);
  CHECK(round[0] > below[0] && round[0] < above[0]);
}

// A flash lights the smoke that hangs in its sight, less the farther it is, and not at all past its
// reach, through a wall, or when it is the smoke's own fire.
TEST(a_flash_lights_the_smoke_it_sees) {
  const ge::bsp::app::BspLiving world = two_ends();
  std::vector<ge::bake::Light> guests(1);
  guests[0].pos[0] = 5, guests[0].pos[1] = 1, guests[0].pos[2] = 2;
  guests[0].core = 0.6, guests[0].reach = 8;
  const auto lit = [&](double x, double y, double own_m) {
    const double at[3] = {x, y, 2};
    float light[3] = {0, 0, 0};
    guests_on_smoke(world, guests, at, 1, own_m, 0, light);
    return light[0];
  };
  CHECK(lit(7, 1, 0) > lit(10, 1, 0));
  CHECK(lit(10, 1, 0) > 0);
  CHECK(lit(14, 1, 0) == 0);  // past its reach
  CHECK(lit(5, -2, 0) == 0);  // under the floor
  CHECK(lit(5.2, 1, 1) == 0);
  CHECK(lit(5.2, 1, 0) > lit(7, 1, 0));
  CHECK(lit(5.2, 1, 0) < 1 / (0.6 * 0.6));  // in the cloud, no point of it burnt out
}

// The modern look lights every game's maps by their lamps unless the player says no; the classic
// look and rays never do.
TEST(the_modern_look_is_lit_by_its_lamps) {
  ge::classic::look::Picture picture;
  using ge::classic::look::Look;
  picture.living = -1;
  CHECK(living_wanted(Look::modern, picture));
  picture.living = 0;
  CHECK(!living_wanted(Look::modern, picture));
  picture.living = 1;
  CHECK(living_wanted(Look::modern, picture));
  picture.raytrace = 1;
  CHECK(!living_wanted(Look::modern, picture));
  picture.raytrace = 0;
  CHECK(!living_wanted(Look::classic, picture));
}

// A map with no lamp to be lit by keeps its painted light: the work ends with none, and no error.
TEST(a_map_without_lamps_keeps_its_painted_light) {
  const ge::bsp::app::Scene scene;
  Living living;
  start_living(living, scene, {});
  CHECK(living.unlit || living.job.valid());
  if (living.job.valid()) CHECK(living.job.get() == nullptr);
}

// A version 29 map is lit by its lamps at their word; a later family's learn from its painted
// light. What the player set wins over either, a mood of 0 too.
// A map's fog gives back the light in it, leaning to the colour the map gave it.
TEST(a_fog_keeps_its_maps_hue) {
  const LivingLook look = {.fog = 0.3};
  const double grey[3] = {0.1, 0.1, 0.1}, green[3] = {0, 0.4, 0}, none[3] = {0, 0, 0};
  double t[3];
  fog_tint(look, grey, t);
  CHECK(std::fabs(t[0] - 0.3) < 1e-9 && std::fabs(t[2] - 0.3) < 1e-9);  // however dark the grey
  fog_tint(look, green, t);
  CHECK(std::fabs(t[1] - 0.3) < 1e-9 && t[0] < 0.5 * t[1] && t[0] > 0);
  fog_tint(look, none, t);
  CHECK(std::fabs(t[1] - 0.3) < 1e-9);
}

TEST(a_family_is_lit_as_suits_it) {
  using ge::bsp::Family;
  const auto map_of = [](Family family, int32_t version) {
    ge::bsp::Map map;
    map.family = family, map.version = version;
    return map;
  };
  ge::classic::look::Picture picture;
  const LivingLook old = living_look(map_of(Family::v29, 29), picture);
  CHECK(old.learn == 0 && old.mood == 0 && old.bright == 1.2 && old.dark == 0);
  CHECK(old.shadows == 0);
  const LivingLook later = living_look(map_of(Family::v46, 46), picture);
  CHECK(later.learn > 0 && later.mood == 1 && later.bright == 2.6 && later.dark == 0.7);
  CHECK(later.shadows == 1);
  // Open ground painted dark takes far less of the sky, and is alike in the rest.
  const LivingLook night = living_look(map_of(Family::v46, 47), picture);
  CHECK(night.sky < later.sky / 5 && night.learn == later.learn && night.bright == later.bright);
  CHECK(night.shadows == 0);
  picture.living_mood = 0, picture.living_bright = 1.5, picture.living_dark = 0;
  picture.living_shadows = 0.5;
  const LivingLook asked = living_look(map_of(Family::v38, 38), picture);
  CHECK(asked.learn == later.learn && asked.mood == 0 && asked.bright == 1.5 && asked.dark == 0);
  CHECK(asked.shadows == 0.5);
}

// Until its light is worked out a fog is no brighter than what stands round the eye, and never more
// than the colour its map gave it: a red fog in a dark hall is dark from the first frame.
TEST(a_fog_waiting_for_its_light_takes_the_light_round_the_eye) {
  const double tint[3] = {0.3, 0.2, 0.1};
  const double dark[3] = {0.1, 0.1, 0.1}, bright[3] = {50, 50, 50}, none[3] = {0, -1, 0};
  double c[3] = {0.97, 0.27, 0.05};
  waiting_fog(dark, tint, c);
  CHECK(std::abs(c[0] - 0.03) < 1e-12);
  CHECK(std::abs(c[1] - 0.02) < 1e-12);
  CHECK(std::abs(c[2] - 0.01) < 1e-12);
  double full[3] = {0.97, 0.27, 0.05};
  waiting_fog(bright, tint, full);
  CHECK(full[0] == 0.97 && full[1] == 0.27 && full[2] == 0.05);
  waiting_fog(none, tint, full);
  CHECK(full[0] == 0 && full[1] == 0 && full[2] == 0);
}
