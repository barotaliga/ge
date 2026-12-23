// The links across a map's own traps (bot/brain/nav_snare.cpp `nav_snares`): the line a trap in
// the wall fires down and the plate a crusher comes to are marked, and cost a campaign bot more.
//
// ge:summary Tests for the traps a campaign bot walks round: a spike trap's line, a crusher's plate
// ge:keywords test nav_snares snare trap_spikeshooter crusher plate snare_s cost_s e1m5
// ge:skill shooterbots testing
#include <string>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/map_nav.hpp"
#include "check.hpp"
#include "shooter/map_spec.hpp"
#include "shooterbots/nav.hpp"

namespace {

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

// Three places in a row along y, a link from each to the next: only the middle one is at x 0..64.
sb::NavGraph row() {
  sb::NavGraph g;
  g.nodes.resize(3);
  g.nodes[0].origin = {-200, 0, 24};
  g.nodes[1].origin = {32, 0, 24};
  g.nodes[2].origin = {300, 200, 24};
  g.links.resize(2);
  g.links[0].to = 1;
  g.links[1].to = 2;
  for (sb::NavLink& l : g.links) l.time_s = 0.5f;
  return g;
}

std::vector<sb::EntityBlock> read(const std::string& text) {
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  CHECK(sb::parse_entity_text(text.c_str(), blocks, error));
  return blocks;
}

// A plate over the middle place and a slab that rises beside it (e1m5's by its corridor's side) or,
// `far`, in another room.
sh::MapSpec plate_and_slab(bool far) {
  sh::MapSpec spec;
  spec.models.resize(3);
  spec.models[1].mins = {0, -32, 0};
  spec.models[1].maxs = {64, 32, 16};
  const float x = far ? 900.f : 48.f;
  spec.models[2].mins = {x, -32, -72};
  spec.models[2].maxs = {x + 32, 32, -8};
  return spec;
}

std::string slab(const char* dmg) {
  return std::string(
             "{\n\"classname\" \"trigger_multiple\"\n\"model\" \"*1\"\n\"target\" \"t1\"\n}\n") +
         "{\n\"classname\" \"func_door\"\n\"model\" \"*2\"\n\"targetname\" \"t1\"\n\"angle\" "
         "\"-1\"\n" +
         "\"dmg\" \"" + dmg + "\"\n}\n";
}

}  // namespace

TEST(a_link_into_a_wall_traps_line_is_marked_and_costs_more_only_to_who_minds_it) {
  sb::NavGraph g = row();
  sh::MoveWorld world;
  const sh::MapSpec spec;
  // It fires along +y at x 32, over the middle place's chest.
  const auto trap = read(
      "{\n\"classname\" \"trap_spikeshooter\"\n\"origin\" \"32 -300 40\"\n\"angle\" \"90\"\n}\n");
  CHECK(sb::nav_snares(trap, spec, world, g) == 1);
  CHECK(g.links[0].snare && !g.links[1].snare);
  sb::NavJumper jumper;
  CHECK(jumper.cost_s(g.links[0]) == 0.5f);
  jumper.snare_s = 1.5f;
  CHECK(jumper.cost_s(g.links[0]) == 2.f);
  CHECK(jumper.cost_s(g.links[1]) == 0.5f);
}

TEST(a_plate_is_marked_only_when_its_door_crushes_whoever_stands_on_it) {
  sh::MoveWorld world;
  sb::NavGraph g = row();
  CHECK(sb::nav_snares(read(slab("35")), plate_and_slab(false), world, g) == 1);
  CHECK(g.links[0].snare && !g.links[1].snare);
  g = row();  // a door in another room, and one that only pushes
  CHECK(sb::nav_snares(read(slab("35")), plate_and_slab(true), world, g) == 0);
  CHECK(sb::nav_snares(read(slab("2")), plate_and_slab(false), world, g) == 0);
}

TEST(a_train_or_a_door_is_a_crusher_by_what_it_does_to_who_it_meets) {
  const std::string train =
      "{\n\"classname\" \"func_train\"\n\"model\" \"*3\"\n\"dmg\" \"90\"\n}\n"
      "{\n\"classname\" \"func_train\"\n\"model\" \"*4\"\n}\n";
  const std::vector<sb::EntityBlock> blocks = read(slab("200") + train), soft = read(slab("2"));
  const std::vector<const char*> hard = sb::crusher_models(blocks);
  CHECK(hard.size() == 2);
  CHECK(std::string(hard[0]) == "*2" && std::string(hard[1]) == "*3");
  CHECK(sb::crusher_models(soft).empty());
}

TEST(a_strip_that_fires_down_a_hall_is_walked_along_its_side) {
  sh::MoveWorld world;
  sh::MapSpec spec;
  spec.models.resize(2);
  spec.models[1].mins = {-48, -400, 3};
  spec.models[1].maxs = {48, 400, 7};
  const auto blocks = read(
      "{\n\"classname\" \"trigger_multiple\"\n\"model\" \"*1\"\n\"target\" \"t1\"\n}\n"
      "{\n\"classname\" \"trap_spikeshooter\"\n\"targetname\" \"t1\"\n\"origin\" \"0 420 54\"\n"
      "\"angle\" \"270\"\n}\n");
  sb::NavGraph g = row();
  g.nodes[1].origin = {0, 0, 24};   // down the middle, in the line
  g.nodes[2].origin = {36, 0, 24};  // on the strip still, beside it
  CHECK(sb::nav_snares(blocks, spec, world, g) == 1);
  CHECK(g.links[0].snare && !g.links[1].snare);
}
