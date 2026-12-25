// The way through's shot breakables and doors (bot/brain/way_bosses.hpp): a power box
// whose relay removes a fast push (hangar1's duct, a 500 units/s current into a turning fan, ends
// only when the box is shot) is found through its relays, and a slow push or one nothing removes is
// not; a door a shot opens is one of the fighter's shot doors, a breakable or a trigger is not.
// A shot line that starts inside a solid sees nothing.
//
// ge:summary Tests for the breakable that calms a current and the door a shot opens
// ge:keywords test way_bosses way_calmed_push way_shot_door trigger_push killtarget hangar1
// ge:keywords shot-door current way_shot_sees startsolid r2m5
// ge:keywords way_blown_names way_blows_a_wall way_stops_push breakable-chain way_drops_field
// ge:keywords force-field
// ge:skill shooterbots testing
#include <string>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/way_bosses.hpp"
#include "check.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/map_spec.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

std::vector<sb::EntityBlock> blocks_of(const std::string& text) {
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  CHECK_MSG(sb::parse_entity_text(text.c_str(), blocks, error), error);
  return blocks;
}

// hangar1's duct, cut down: the box fires t5, whose relay removes the push t6 (speed `speed`).
std::string duct(const char* speed) {
  return std::string(R"({
"classname" "worldspawn"
}
{
"classname" "func_explosive"
"model" "*30"
"health" "20"
"target" "t5"
}
{
"classname" "target_speaker"
"targetname" "t5"
}
{
"classname" "trigger_relay"
"targetname" "t5"
"target" "t6"
"killtarget" "t6"
}
{
"classname" "trigger_push"
"targetname" "t6"
"model" "*29"
"speed" ")") +
         speed + R"("
}
)";
}

}  // namespace

TEST(a_box_whose_relay_removes_a_fast_push_calms_it) {
  const std::vector<sb::EntityBlock> blocks = blocks_of(duct("50"));
  const char* push = sb::way_calmed_push(blocks, "t5");
  CHECK(push != nullptr);
  CHECK(push != nullptr && std::string(push) == "*29");
}

TEST(a_slow_push_or_a_target_that_removes_none_is_no_current) {
  CHECK(sb::way_calmed_push(blocks_of(duct("20")), "t5") == nullptr);  // 200 units/s: walked
  CHECK(sb::way_calmed_push(blocks_of(duct("50")), "t6") == nullptr);  // the push's own name
  CHECK(sb::way_calmed_push(blocks_of(duct("50")), nullptr) == nullptr);
}

TEST(a_door_a_shot_opens_is_a_shot_door_and_a_breakable_or_trigger_is_not) {
  sb::Fighter f;
  sb::ButtonSpot door;  // way_complete_init's shot door: its own one door
  door.ent = 7;
  door.shoot = true;
  door.doors = {7};
  f.button_spots.push_back(door);
  sb::ButtonSpot box = door;  // a breakable that calms a current
  box.ent = 8;
  box.doors = {8};
  box.model = "*30";
  box.calm_lo = {-362, -1024, 882};
  box.calm_hi = {-242, -960, 928};
  f.button_spots.push_back(box);
  sb::ButtonSpot trigger = door;  // a shot trigger, kept by its model
  trigger.ent = 9;
  trigger.doors = {9};
  trigger.model = "*12";
  f.button_spots.push_back(trigger);
  sb::ButtonSpot button = door;  // a pressed button that opens door 7
  button.ent = 10;
  button.shoot = false;
  button.doors = {7};
  f.button_spots.push_back(button);
  CHECK(sb::way_shot_door(f, 7));
  CHECK(!sb::way_shot_door(f, 8));
  CHECK(!sb::way_shot_door(f, 9));
  CHECK(!sb::way_shot_door(f, 10));
  CHECK(!sb::way_shot_door(f, -1));
}

TEST(a_shot_line_that_starts_inside_a_solid_does_not_see_its_target) {
  ge::shooter::HullTrace tr;  // clear all the way
  tr.allsolid = false;
  CHECK(sb::way_shot_sees(tr, 52));
  tr.fraction = 0.5f;  // stopped on the target itself
  tr.ent = 52;
  CHECK(sb::way_shot_sees(tr, 52));
  tr.ent = 7;  // stopped on something else
  CHECK(!sb::way_shot_sees(tr, 52));
  // r2m5: a node in a shut door's doorway; the line starts in the door and runs on as if clear.
  tr.fraction = 1;
  tr.ent = 52;
  tr.startsolid = true;
  CHECK(!sb::way_shot_sees(tr, 371));
  CHECK(!sb::way_shot_sees(tr, 52));
}

// command's computer, cut down: the glass blows up the computer behind it, and that takes away
// the wall `sf` marks, through a counter.
std::string glass(const char* sf) {
  return std::string(R"({
"classname" "worldspawn"
}
{
"classname" "func_explosive"
"model" "*1"
"target" "t1"
}
{
"classname" "func_explosive"
"model" "*2"
"targetname" "t1"
"target" "t2"
}
{
"classname" "trigger_counter"
"targetname" "t2"
"target" "t3"
}
{
"classname" "func_wall"
"model" "*3"
"targetname" "t3"
"spawnflags" ")") +
         sf + R"("
}
)";
}

TEST(a_pane_that_sets_off_the_thing_behind_it_and_a_wall_with_it_is_a_shot_button) {
  const std::vector<sb::EntityBlock> stands = blocks_of(glass("0"));
  CHECK(sb::way_blown_names(stands, "t1") == std::vector<std::string>{"t2"});
  CHECK(sb::way_blown_names(stands, "t2").empty());  // a counter blows nothing up
  CHECK(sb::way_blown_names(stands, nullptr).empty());
  CHECK(sb::way_blows_a_wall(stands, "t1"));
  CHECK(!sb::way_blows_a_wall(stands, "t2"));                 // no breakable of that name
  CHECK(!sb::way_blows_a_wall(blocks_of(glass("1")), "t1"));  // a wall that comes when fired
  CHECK(sb::way_blows_a_wall(blocks_of(glass("7")), "t1"));   // toggled, and there at first
}

TEST(a_button_that_takes_a_push_away_opens_the_way_through_it) {
  const std::vector<sb::EntityBlock> blocks = blocks_of(duct("500"));
  CHECK(sb::way_stops_push(blocks, "t6"));
  CHECK(!sb::way_stops_push(blocks, "t5"));  // a speaker and a relay
  CHECK(!sb::way_stops_push(blocks, nullptr));
}

TEST(a_core_whose_end_takes_a_force_field_away_opens_the_way_past_it) {
  // security's core: its target takes a wall that stands from the start. One the size of a field
  // across a passage is in his way; a pane or a sign that goes with it is not.
  const auto field = [](sh::Vec3f size, const char* flags) {
    sh::Brush b;
    b.contents = sh::kContentsSolid;
    b.planes = {{{1, 0, 0}, size.x}, {{-1, 0, 0}, 0},     {{0, 1, 0}, size.y},
                {{0, -1, 0}, 0},     {{0, 0, 1}, size.z}, {{0, 0, -1}, 0}};
    const sh::ModelData wall = sh::build_brush_model({b});
    sh::MapSpec spec;
    spec.models = {wall.model(), wall.model()};
    return sb::way_drops_field(
        spec,
        blocks_of(std::string("{\n\"classname\" \"worldspawn\"\n}\n{\n\"classname\" "
                              "\"trigger_relay\"\n\"targetname\" \"core\"\n\"target\" "
                              "\"f\"\n}\n{\n\"classname\" \"func_wall\"\n\"model\" "
                              "\"*1\"\n\"targetname\" \"f\"\n\"spawnflags\" \"") +
                  flags + "\"\n}\n"),
        "core");
  };
  CHECK(field({128, 8, 112}, "6"));
  CHECK(!field({24, 8, 24}, "6"));
  CHECK(!field({128, 8, 112}, "1"));  // one that comes when it is fired
}

TEST(a_trigger_whose_target_names_nobody_is_nothing_to_go_for) {
  std::vector<sb::EntityBlock> blocks(2);
  blocks[0].pairs = {{"classname", "trigger_once"}, {"target", "t160"}};
  blocks[1].pairs = {{"classname", "func_door"}, {"targetname", "t161"}};
  CHECK(sb::way_fires_nobody(blocks, blocks[0]));
  blocks[1].pairs[1].second = "t160";
  CHECK(!sb::way_fires_nobody(blocks, blocks[0]));
  blocks[1].pairs[1].second = "t161";
  blocks[0].pairs.push_back({"message", "A secret!"});
  CHECK(!sb::way_fires_nobody(blocks, blocks[0]));  // it says something
}
