// Paths, sight and shots (kits/gen1/path.hpp, sight.hpp, aim.hpp). On a hand-made map of steps, a
// ledge, pillars, a pit and low ceilings, who sees whom and what 1920 aims find are held to
// numbers measured of the generation's own program (tests/golden/gen1_course.txt).
//
// ge:summary Tests sight and aim against measured answers, a shot's stops, and paths nearest first
// ge:keywords test gen1 path sight aim auto-aim shot golden measured course along_path
// ge:skill gen1 testing
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "gen1/aim.hpp"
#include "gen1/path.hpp"
#include "gen1/sight.hpp"
#include "gen1/write.hpp"

namespace g1 = ge::gen1;
using g1::Body;
using g1::Fixed;
using g1::from_units;
using g1::Level;

namespace {

constexpr int kTurns = 32;  // aims from each place

struct Stand {
  g1::Corner at;
  Fixed z;
  uint32_t facing = 0;  // of the first aim
  struct Found {
    Fixed slope;
    int body = g1::kNone;
  };
  Found ahead[kTurns], any[kTurns];
};

struct Course {
  Level level;
  std::vector<std::string> sees;
  std::vector<Stand> stands;
};

Course load_course() {
  const char* kGolden = "tests/golden/gen1_course.txt";
  std::ifstream in(ge::test::root_path(kGolden));
  CHECK_MSG(in.good(), std::string(kGolden) + " is missing: take it from the repository");
  g1::MapFixture lumps;
  std::vector<Body> bodies;
  Course course;
  for (std::string text; std::getline(in, text);) {
    std::istringstream row(text);
    std::string word;
    row >> word;
    if (word == "lump") {
      size_t lump = 0;
      std::string hex;
      row >> lump >> hex;
      for (size_t i = 0; i + 1 < hex.size(); i += 2) {
        lumps[lump].push_back(uint8_t(std::stoi(hex.substr(i, 2), nullptr, 16)));
      }
    } else if (word == "body") {
      Body b;
      row >> b.x.raw >> b.y.raw >> b.z.raw >> b.height.raw >> b.radius.raw >> b.facing.raw;
      b.flags = g1::kSolid | g1::kShootable;
      bodies.push_back(b);
    } else if (word == "sees") {
      row >> course.sees.emplace_back();
    } else if (word == "stand") {
      Stand& s = course.stands.emplace_back();
      row >> s.at.x.raw >> s.at.y.raw >> s.z.raw >> s.facing;
    } else if (word == "aim") {
      size_t turn = 0;
      row >> turn;
      Stand::Found &ahead = course.stands.back().ahead[turn], &any = course.stands.back().any[turn];
      row >> ahead.slope.raw >> ahead.body >> any.slope.raw >> any.body;
    }
  }
  g1::Map map;
  std::string error;
  CHECK_MSG(g1::read_map(g1::map_lumps(lumps), "COURSE", &map, &error), error);
  course.level = g1::make_level(std::move(map));
  course.level.sky = "F_SKY1";
  for (const Body& b : bodies) g1::add_body(course.level, b);
  return course;
}

// The two rooms of write.hpp with a shooter in the west, facing east.
Level rooms() {
  g1::Map map;
  std::string error;
  CHECK_MSG(g1::read_map(g1::map_lumps(g1::write_map(g1::sample_map())), "TEST", &map, &error),
            error);
  return g1::make_level(std::move(map));
}
Body& put(Level& level, int x, int y, uint32_t flags) {
  Body b;
  b.x = from_units(x);
  b.y = from_units(y);
  b.radius = from_units(16);
  b.height = from_units(56);
  b.flags = flags;
  Body& added = g1::add_body(level, b);
  added.z = added.floor;
  return added;
}

}  // namespace

TEST(who_sees_whom) {
  Course c = load_course();
  CHECK(c.sees.size() == 14 && c.level.bodies.size() == 14);
  for (size_t a = 0; a < c.sees.size(); ++a) {
    for (size_t b = 0; b < c.sees.size(); ++b) {
      if (a == b) continue;
      const bool got = g1::sees(c.level, c.level.bodies[a], c.level.bodies[b]);
      CHECK_MSG(got == (c.sees[a][b] == '1'),
                "body " + std::to_string(a) + " looking at " + std::to_string(b));
    }
  }
}

TEST(what_an_aim_finds) {
  Course c = load_course();
  CHECK(c.stands.size() == 60);
  Body& player = c.level.bodies[0];
  int found = 0;
  for (size_t i = 0; i < c.stands.size(); ++i) {
    const Stand& s = c.stands[i];
    g1::unlink_body(c.level, player);
    player.x = s.at.x;
    player.y = s.at.y;
    player.z = s.z;
    g1::link_body(c.level, player);
    for (size_t turn = 0; turn < kTurns; ++turn) {
      player.facing = {s.facing + uint32_t(turn) * (1u << 27)};
      const g1::Aim ahead = g1::aim_along(c.level, player, player.facing, g1::kAimRange);
      const g1::Aim any = g1::aim_ahead(c.level, player);
      const bool same = ahead.target == s.ahead[turn].body && ahead.slope == s.ahead[turn].slope &&
                        any.target == s.any[turn].body && any.slope == s.any[turn].slope;
      CHECK_MSG(same, "place " + std::to_string(i) + ", turn " + std::to_string(turn));
      found += ahead.target != g1::kNone;
    }
  }
  CHECK(found == 301);
}

TEST(a_path_meets_things_nearest_first) {
  Level level = rooms();
  put(level, 200, 100, g1::kSolid);
  put(level, 100, 100, g1::kSolid);
  std::vector<std::pair<char, int>> met;
  const auto visit = [&](const g1::Ray&, const g1::Crossing& c) {
    met.push_back(c.line != g1::kNone ? std::pair{'l', c.line} : std::pair{'b', c.body});
    return true;
  };
  const g1::Corner from{from_units(40), from_units(100)}, to{from_units(300), from_units(101)};
  const unsigned all = g1::kPathLines | g1::kPathBodies;
  CHECK(g1::along_path(level, from, to, all, visit));
  CHECK((met == std::vector<std::pair<char, int>>{{'b', 1}, {'b', 0}, {'l', 6}}));
  met.clear();
  CHECK(!g1::along_path(level, from, to, all, [&](const g1::Ray& r, const g1::Crossing& c) {
    return visit(r, c) && met.size() < 2;
  }));
  CHECK(met.size() == 2);
  // Dead along one unit up for one across a path runs along a body's diagonal, and misses it.
  met.clear();
  const g1::Corner low{from_units(60), from_units(60)}, high{from_units(140), from_units(140)};
  g1::along_path(level, low, high, g1::kPathBodies, visit);
  CHECK(met.empty());
}

TEST(what_stops_a_shot) {
  Level level = rooms();
  struct Told {
    std::vector<int> lines;
  } told;
  level.hooks.game = &told;
  level.hooks.shot = [](void* game, Level&, int line, Body&) {
    static_cast<Told*>(game)->lines.push_back(line);
  };
  Body& shooter = put(level, 40, 100, g1::kSolid | g1::kShootable);
  const auto shoot = [&](Fixed slope) {
    told.lines.clear();
    return g1::shoot_along(level, shooter, {0}, from_units(2048), slope);
  };
  // Level, 36 over the floor: through the gap to the east wall, and told of the line on the way.
  g1::ShotHit hit = shoot({0});
  CHECK(hit.line == 4 && hit.body == g1::kNone && hit.z == from_units(36));
  CHECK(hit.x > from_units(379) && hit.x < from_units(381));  // its mark 4 short of x 384
  CHECK(told.lines == std::vector<int>({6}));
  hit = shoot({-(1 << 16) / 8});  // down into the step of 16 at x 256
  CHECK(hit.line == 6 && hit.z < from_units(16) && told.lines == std::vector<int>({6}));
  Body& other = put(level, 200, 100, g1::kSolid | g1::kShootable);
  hit = shoot({0});
  CHECK(hit.body == other.self && hit.line == g1::kNone && told.lines.empty());
  CHECK(hit.x > from_units(185) && hit.x < from_units(195));  // 10 short of its diagonal
  CHECK(shoot({(1 << 16) / 4}).body == g1::kNone);            // over its head
  other.flags = g1::kSolid;
  CHECK(shoot({0}).line == 4);
  // Out of the room's top: into open sky nothing is hit.
  level.sky = "CEIL_A";
  level.map.plan.rooms[1].ceiling_picture = "CEIL_A";
  hit = shoot({1 << 15});
  CHECK(hit.line == g1::kNone && hit.body == g1::kNone);
}
