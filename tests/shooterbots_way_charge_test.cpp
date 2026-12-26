// A charge set down by a button (bot/brain/way_charge.hpp), as ware2's crane sets its barrel down
// by the shut door: found by what it blows open, counted as what the button opens, and gone to once
// it stands there.
//
// ge:summary The charge a button sets down is found, opens the wall it blows, and is a step
// ge:keywords way_charge charge barrel crane func_explosive appears blows-open test
// ge:skill shooterbots bots testing
#include "bot/brain/way_charge.hpp"

#include <string>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/way_through.hpp"
#include "check.hpp"

namespace sb = ge::shooterbots;

namespace {

std::vector<sb::EntityBlock> read(const std::string& text) {
  std::vector<sb::EntityBlock> out;
  std::string error;
  CHECK(sb::parse_entity_text(text.c_str(), out, error));
  return out;
}

const std::string kButton =
    R"({ "classname" "func_button" "model" "*1" "target" "crane" }
{ "classname" "trigger_relay" "targetname" "crane" "target" "down" "delay" "7.4" }
{ "classname" "trigger_relay" "targetname" "down" "target" "crane" }
)";
const std::string kWall =
    R"({ "classname" "func_explosive" "model" "*3" "targetname" "blown" "spawnflags" "2048" }
)";

std::string barrel(const char* flags, const char* health) {
  return std::string(R"({ "classname" "func_explosive" "model" "*2" "targetname" "down" )") +
         R"("target" "blown" "spawnflags" ")" + flags + R"(" "health" ")" + health + "\" }\n";
}

}  // namespace

TEST(what_a_button_sets_down_opens_the_wall_it_blows) {
  const auto blocks = read(kButton + kWall + barrel("2049", "20"));
  const std::vector<sb::WayCharge> found = sb::way_charges(blocks);
  CHECK(found.size() == 1 && found[0].model == "*2");
  // Through its relay, one of them naming the first again.
  CHECK(sb::way_charge_names(blocks, "crane") == std::vector<std::string>{"blown"});
  CHECK(sb::way_charge_names(blocks, "blown").empty());
  CHECK(sb::way_charge_names(blocks, nullptr).empty());

  sb::WayThrough w;
  sb::way_charge_steps(w, blocks);
  CHECK(w.steps.size() == 1);
  CHECK(w.steps[0].comes && w.steps[0].opens && sb::way_is_charge(w.steps[0]));
}

TEST(a_barrel_that_stands_there_or_takes_no_shot_or_blows_nothing_is_no_charge) {
  CHECK(sb::way_charges(read(kButton + kWall + barrel("2048", "20"))).empty());  // there already
  CHECK(sb::way_charges(read(kButton + kWall + barrel("2049", "0"))).empty());   // no shot ends it
  CHECK(sb::way_charges(read(kButton + barrel("2049", "20"))).empty());          // no wall
}

TEST(a_key_that_comes_is_no_charge) {
  sb::WayStep st;
  st.kind = sb::WayKind::key;
  st.comes = true;
  st.name = "key_pass";
  CHECK(!sb::way_is_charge(st));
}
