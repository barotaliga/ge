// games/shooters_edge/client/figures/figure_box.hpp and acid_things.hpp: a lying body is cut into
// pieces along its length and only those in the slime are told; a thing falling in splashes once,
// by its size and speed, and is eaten from then on; what lay there when it was first seen makes no
// splash, nor does a body handed to another entity; a thing leaping out throws some up; a jump of
// the clock makes everything resident; a wall's far side and the pool's box hold; a shot counts
// once, a held bolt strikes once and burns on, a blast by the surface heaves it; what the classic
// packs' models are made of.
//
// ge:summary Tests for the things in a slime told to the acid: bodies, items, shots and blasts
// ge:keywords test figure-memo
// ge:keywords test acid slime contact figure_box watch_acid resident splash strike held-bolt blast
// ge:skill shooter water testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/figures/figure_box.hpp"
#include "shooters_edge/client/world/acid_things.hpp"

namespace {

namespace cl = shooters_edge::client;
using ge::water::Matter;

const double kEye[3] = {0, 1.6, -3};
// A pool 10 m across whose surface is at 0 and floor at -2, and a map that is wet under it.
const cl::AcidPool kPool{.body = 3, .box = {-5, -5, 5, 5}, .level = 0, .floor = -2};

cl::AcidMap open_map() {
  cl::AcidMap m;
  m.wet = [](const void*, const double at[3]) { return at[1] < 0; };
  return m;
}

void watch(cl::AcidWatch& w, std::vector<cl::FigureBox> figures, double t,
           std::vector<cl::LiquidStrike> strikes = {}, const cl::AcidMap& map = open_map()) {
  cl::watch_acid(w, {&kPool, 1}, map, figures, strikes, kEye, t);
}

cl::FigureBox item(int entity, double x, double y, double z, Matter matter = Matter::metal) {
  const double at[3] = {x, y, z};
  return cl::small_figure(entity, at, 0.2, matter);
}

std::string told(const cl::AcidWatch& w) {
  return std::to_string(w.contacts.size()) + " contacts, " + std::to_string(w.entries.size()) +
         " entries";
}

}  // namespace

TEST(a_lying_body_is_cut_along_its_length_and_a_standing_one_is_not) {
  std::vector<float> lying, standing;
  for (int i = 0; i <= 20; ++i)
    for (const float side : {-0.2f, 0.2f}) {
      const float s = 1.8f * float(i) / 20;
      // Slantwise on the plan, a hand's breadth off the floor at one end.
      lying.insert(lying.end(), {s * 0.8f - side * 0.6f, 0.1f * s, s * 0.6f + side * 0.8f});
      standing.insert(standing.end(), {side, s, side});
    }
  cl::FigureBox a, b, none;
  CHECK(cl::measure_figure(lying, a) && cl::measure_figure(standing, b));
  CHECK(!cl::measure_figure({}, none) && none.parts == 0);
  CHECK_MSG(a.parts == 4, std::to_string(a.parts));
  CHECK_MSG(b.parts == 1, std::to_string(b.parts));
  CHECK(std::hypot(a.part[3].x - a.part[0].x, a.part[3].z - a.part[0].z) > 1.2f);
  CHECK(a.part[0].radius > 0.15f && a.part[0].radius < 0.35f);
  CHECK(std::fabs(b.part[0].hi - 1.8f) < 1e-4f);
}

TEST(a_figure_measured_off_its_points_is_the_one_measured_off_its_corners) {
  // A lying strip of quads: its points once with the corners that name them, and the corners spelt
  // out. A point no triangle names (far off) counts for nothing.
  std::vector<float> points, spelt;
  std::vector<uint32_t> corners;
  for (int i = 0; i <= 12; ++i)
    for (const float side : {-0.25f, 0.15f})
      points.insert(points.end(), {0.15f * float(i) + side, 0.02f * float(i % 3), side - 1});
  for (uint32_t i = 0; i < 24; i += 2)
    corners.insert(corners.end(), {i, i + 1, i + 2, i + 1, i + 3, i + 2});
  points.insert(points.end(), {50, 50, 50});
  for (const uint32_t c : corners)
    for (uint32_t k = 0; k < 3; ++k) spelt.push_back(points[c * 3 + k]);
  cl::FigureBox a, b;
  CHECK(cl::measure_figure(points, a, corners) && cl::measure_figure(spelt, b));
  CHECK_MSG(a.parts == b.parts && a.parts > 1, std::to_string(a.parts));
  for (size_t k = 0; k < 3; ++k) CHECK(a.lo[k] == b.lo[k] && a.hi[k] == b.hi[k]);
  for (size_t i = 0; i < size_t(a.parts); ++i) {
    CHECK(std::fabs(a.part[i].x - b.part[i].x) < 1e-5f);
    CHECK(std::fabs(a.part[i].z - b.part[i].z) < 1e-5f);
    CHECK(std::fabs(a.part[i].radius - b.part[i].radius) < 1e-5f);
    CHECK(a.part[i].lo == b.part[i].lo && a.part[i].hi == b.part[i].hi);
  }
}

TEST(a_figure_keeps_its_box_only_while_it_stands_as_it_stood) {
  const float frame[3] = {0, 0, 0}, next[3] = {0, 0, 0};
  cl::FigureMemo memo;
  const auto stand = [&](int entity) {
    return cl::FigureMemo::Stand{.entity = entity, .a = frame, .b = frame, .at = {1, 2, 3}};
  };
  for (const int e : {7, 8, 9}) {
    cl::FigureBox b;
    b.entity = e;
    memo.was.push_back({stand(e), b});
  }
  for (const int e : {8, 9, 7}) {  // whatever order they come in
    const cl::FigureBox* kept = memo.find(stand(e));
    CHECK(kept != nullptr && kept->entity == e);
  }
  cl::FigureMemo::Stand moved = stand(8), turned = stand(8), posed = stand(8), between = stand(8);
  moved.at[1] += 0.125f;
  turned.angles[1] = 90;
  posed.a = next;
  between.f = 0.5f;
  for (const cl::FigureMemo::Stand& s : {moved, turned, posed, between, stand(10)})
    CHECK(memo.find(s) == nullptr);
}

TEST(a_thing_falling_in_splashes_once_and_is_eaten_on) {
  cl::AcidWatch w;
  watch(w, {item(70, 0, 0.6, 0)}, 1.0);
  CHECK_MSG(w.contacts.empty() && w.entries.empty(), told(w));
  watch(w, {item(70, 0, 0.1, 0)}, 1.1);  // 5 m/s down: its lower half is in
  CHECK_MSG(w.contacts.size() == 1 && w.entries.size() == 1, told(w));
  CHECK(w.contacts[0].body == 3 && w.contacts[0].matter == Matter::metal);
  CHECK(w.contacts[0].push > 0.2 && w.contacts[0].soaked == 0 && w.contacts[0].vy < -4);
  CHECK(!w.entries[0].out && !w.entries[0].wades && w.entries[0].body == 3);
  const uint64_t id = w.contacts[0].id;
  watch(w, {item(70, 0, 0.0, 0)}, 1.2);
  CHECK_MSG(w.contacts.size() == 1 && w.entries.empty(), told(w));
  CHECK(w.contacts[0].id == id && w.contacts[0].push == 0);
  CHECK(std::fabs(w.contacts[0].soaked - 0.1) < 1e-9);
  // The same frame again (a paused game) says nothing new.
  watch(w, {item(70, 0, 0.0, 0)}, 1.2);
  CHECK_MSG(w.contacts.empty() && w.entries.empty(), told(w));
  watch(w, {item(70, 0, 0.0, 0)}, 1.3);
  CHECK(w.contacts.size() == 1 && std::fabs(w.contacts[0].soaked - 0.2) < 1e-9);
}

TEST(a_bigger_and_a_faster_thing_hits_harder) {
  const auto push = [](double radius, double from) {
    cl::AcidWatch w;
    double at[3] = {0, radius + from, 0};
    watch(w, {cl::small_figure(70, at, radius, Matter::flesh)}, 1.0);
    at[1] = radius - 0.01;
    watch(w, {cl::small_figure(70, at, radius, Matter::flesh)}, 1.1);
    return w.entries.empty() ? 0.0 : w.entries[0].strength;
  };
  CHECK_MSG(push(0.3, 0.5) > 1.5 * push(0.1, 0.5) && push(0.3, 0.5) > 1.5 * push(0.3, 0.2),
            std::to_string(push(0.3, 0.5)) + " " + std::to_string(push(0.1, 0.5)));
}

TEST(what_lies_there_when_first_seen_makes_no_splash) {
  cl::AcidWatch w;
  watch(w, {item(70, 0, -0.5, 0)}, 1.0);
  CHECK_MSG(w.contacts.size() == 1 && w.entries.empty(), told(w));
  CHECK(w.contacts[0].soaked > 5 && w.contacts[0].push == 0);
  // One that turns up near by a frame later is new; one at the edge of what is told is not.
  watch(w, {item(70, 0, -0.5, 0), item(71, 2, -0.1, 0), item(72, 4, -0.1, 4.9)}, 1.1);
  CHECK_MSG(w.contacts.size() == 3 && w.entries.size() == 2, told(w));
  // After a jump of the clock (a recording skipped through) everything lies there again.
  watch(w, {item(80, 1, -0.1, 0)}, 30);
  CHECK_MSG(w.contacts.size() == 1 && w.entries.empty() && w.contacts[0].soaked > 5, told(w));
}

TEST(a_body_handed_to_another_entity_goes_on_from_it) {
  cl::AcidWatch w;
  watch(w, {item(2, 0, 0.6, 0, Matter::flesh)}, 1.0);
  watch(w, {item(2, 0, 0, 0, Matter::flesh)}, 1.1);
  CHECK(w.entries.size() == 1 && w.entries[0].wades);  // the players' own numbers wade
  watch(w, {item(2, 0, 0, 0, Matter::flesh)}, 1.2);
  watch(w, {item(90, 0.1, 0, 0, Matter::flesh)}, 1.3);
  CHECK_MSG(w.contacts.size() == 1 && w.entries.empty(), told(w));
  CHECK(std::fabs(w.contacts[0].soaked - 0.2) < 1e-9);
}

TEST(a_second_model_on_a_number_is_the_same_thing_and_a_picture_is_none) {
  cl::AcidWatch w;
  cl::FigureBox smoke = item(75, 1, 0, 0);
  smoke.matter.reset();
  watch(w, {item(70, 0, 0, 0, Matter::flesh), item(70, 0, 0, 0), smoke}, 1.0);
  CHECK_MSG(w.contacts.size() == 1, told(w));
  CHECK(w.contacts[0].matter == Matter::flesh);
}

TEST(a_leap_out_throws_some_up) {
  cl::AcidWatch w;
  watch(w, {item(70, 0, 0, 0)}, 1.0);
  watch(w, {item(70, 0, 0.6, 0)}, 1.1);
  CHECK_MSG(w.contacts.empty() && w.entries.size() == 1 && w.entries[0].out, told(w));
  watch(w, {item(70, 0, 1.2, 0)}, 1.2);
  CHECK_MSG(w.entries.empty(), told(w));
}

TEST(nothing_past_the_pool_or_the_walls_is_in_it) {
  cl::AcidWatch w;
  watch(w, {item(70, 6, -0.5, 0), item(71, 0, -9, 0)}, 1.0);
  CHECK_MSG(w.contacts.empty(), told(w));
  cl::AcidMap dry = open_map();
  dry.wet = [](const void*, const double at[3]) { return at[1] < 0 && at[0] < 0; };
  cl::AcidWatch v;
  watch(v, {item(70, 1, -0.5, 0), item(71, -1, -0.5, 0)}, 1.0, {}, dry);
  CHECK_MSG(v.contacts.size() == 1 && v.contacts[0].x < 0, told(v));
}

TEST(a_shot_counts_once_and_only_where_it_goes_in) {
  cl::LiquidStrike s;
  s.from[1] = 2, s.from[2] = -2;
  s.to[1] = -2, s.to[2] = 2;
  s.key = cl::strike_key(1.0, s.to);
  cl::AcidWatch w;
  watch(w, {}, 1.0, {s});
  CHECK_MSG(w.contacts.size() == 1 && w.entries.size() == 1, told(w));
  CHECK(w.contacts[0].id == 0 && std::fabs(w.contacts[0].z) < 1e-9);
  watch(w, {}, 1.05, {s});  // drawn still, not fired again
  CHECK_MSG(w.contacts.empty() && w.entries.empty(), told(w));
  cl::LiquidStrike high = s;
  high.to[1] = 0.5, high.key = 7;
  cl::AcidMap wall = open_map();
  wall.clear = [](const void*, const double*, const double*) { return false; };
  watch(w, {}, 1.1, {high});
  CHECK_MSG(w.contacts.empty(), told(w));
  s.key = 9;
  watch(w, {}, 1.15, {s}, wall);
  CHECK_MSG(w.contacts.empty(), told(w));
}

TEST(a_held_bolt_strikes_once_and_burns_on) {
  cl::LiquidStrike s;
  s.from[1] = 2, s.to[1] = -2;
  s.held = 3, s.push = 0.5, s.matter = Matter::energy;
  cl::AcidWatch w;
  watch(w, {}, 1.0, {s});
  CHECK(w.contacts.size() == 1 && w.entries.size() == 1 && w.contacts[0].push == 0.5);
  const uint64_t id = w.contacts[0].id;
  CHECK(id != 0);
  watch(w, {}, 1.1, {s});
  CHECK_MSG(w.contacts.size() == 1 && w.entries.empty(), told(w));
  CHECK(w.contacts[0].id == id && w.contacts[0].push == 0);
  watch(w, {}, 1.5, {});
  watch(w, {}, 1.9, {s});  // let go and pressed again
  CHECK_MSG(w.entries.size() == 1, told(w));
}

TEST(a_blast_by_the_surface_heaves_it) {
  cl::LiquidStrike s;
  s.blast = true, s.push = 1.5, s.radius = 0.55, s.matter = Matter::energy;
  const auto heave = [&](double y) {
    cl::AcidWatch w;
    s.from[1] = s.to[1] = y;
    s.key = cl::strike_key(1, s.to);
    watch(w, {}, 1.0, {s});
    return w.entries.empty() ? 0.0 : w.entries[0].strength;
  };
  CHECK_MSG(heave(0) > heave(0.8) && heave(0.8) > 0 && heave(2) == 0 && heave(-1.9) == 0,
            std::to_string(heave(0)) + " " + std::to_string(heave(0.8)));
}

TEST(what_the_packs_models_are_made_of) {
  const struct {
    const char* path;
    int matter;  // -1 none
  } rows[] = {{"progs/player.mdl", 0},
              {"progs/gib1.mdl", 0},
              {"progs/h_ogre.mdl", 0},
              {"progs/zom_gib.mdl", 0},
              {"progs/g_rock2.mdl", 1},
              {"progs/armor.mdl", 1},
              {"progs/backpack.mdl", 1},
              {"progs/missile.mdl", 1},
              {"progs/lavaball.mdl", 2},
              {"progs/laser.mdl", 3},
              {"maps/b_shell0.bsp", 1},
              {"models/objects/gibs/sm_meat/tris.md2", 0},
              {"models/objects/gibs/sm_metal/tris.md2", 1},
              {"models/monsters/soldier/tris.md2", 0},
              {"models/weapons/g_rail/tris.md2", 1},
              {"models/objects/laser/tris.md2", 3},
              {"models/objects/debris1/tris.md2", 2},
              {"models/objects/explode/tris.md2", -1},
              {"players/male/tris.md2", 0}};
  for (const auto& r : rows) {
    const auto m = cl::matter_of_model(r.path);
    CHECK_MSG((m ? int(*m) : -1) == r.matter,
              std::string(r.path) + " is taken for " + std::to_string(m ? int(*m) : -1));
  }
}
