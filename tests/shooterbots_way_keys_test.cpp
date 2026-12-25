// The way's keys and locks (bot/brain/way_keys.hpp): the card reader that wants its own card and no
// other, and the key a death brings (jail4: the pass drops as the prisoner hung up over it dies,
// and nothing else opens the way to the prison's last map).
//
// ge:summary Tests for locks that want one key of the map and for the key a death brings
// ge:keywords test way_keys way_lock_item way_key_waits way_key_bearers way_keys_follow trigger_key
// ge:keywords target_spawner prisoner misc_insane card-reader jail4 key_pass
// ge:skill shooterbots testing
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/entities.hpp"
#include "bot/brain/way_keys.hpp"
#include "check.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

namespace {

// The least a BotView reads: the server's entities and the names.
struct Rules {
  sh::Server sv;
  sh::RulesWorld world;
  std::vector<std::string> models{"", "models/objects/gibs/bone/tris.md2",
                                  "models/items/keys/pass/tris.md2"};
  std::vector<std::string> sounds{""};
  std::string map_name = "test";
};

constexpr int kPrisoner = 5, kPass = 12;

// One client, the prisoner hung up in his place, everything else free.
std::unique_ptr<Rules> with_prisoner() {
  auto r = std::make_unique<Rules>();
  r->sv.set.maxclients = 1;
  r->sv.edicts.assign(8, sh::Edict{});
  r->sv.num_edicts = 8;
  for (sh::Edict& e : r->sv.edicts) e.free = true;
  sh::Edict& p = r->sv.edicts[kPrisoner];
  p.free = false;
  p.solid = sh::kSolidSlidebox;
  p.health = 100;
  p.origin = {-768, 944, -544};
  return r;
}

std::vector<sb::EntityBlock> jail() {
  std::vector<sb::EntityBlock> blocks;
  std::string error;
  CHECK_MSG(sb::parse_entity_text(R"({
"classname" "trigger_key"
"targetname" "block2"
"item" "key_data_cd"
"target" "doorb"
}
{
"classname" "misc_insane"
"origin" "-768 944 -544"
"spawnflags" "8"
"target" "t130"
}
{
"classname" "misc_insane"
"origin" "-736 272 -872"
"target" "t143"
}
{
"classname" "target_spawner"
"targetname" "t130"
"target" "key_pass"
"origin" "-848 936 -560"
})",
                                  blocks, error),
            error);
  return blocks;
}

sb::WayStep key_step(const char* name, bool done) {
  sb::WayStep st;
  st.kind = sb::WayKind::key;
  st.name = name;
  st.done = done;
  return st;
}

}  // namespace

TEST(a_lock_names_the_key_it_wants) {
  const std::vector<sb::EntityBlock> blocks = jail();
  CHECK(sb::way_lock_item(blocks, "block2") == "key_data_cd");
  CHECK(sb::way_lock_item(blocks, "t130").empty());
  CHECK(sb::way_lock_item(blocks, nullptr).empty());
}

TEST(a_lock_waits_for_its_own_key_whatever_others_he_holds) {
  sb::WayThrough w;
  w.keys_carried = true;  // the red and the blue one, off the maps before
  w.steps = {key_step("key_data_cd", false), key_step("key_blue_key", true)};
  CHECK(sb::way_key_waits(w, "key_data_cd"));
  w.steps[0].done = true;
  CHECK(!sb::way_key_waits(w, "key_data_cd"));
  CHECK(!sb::way_key_waits(w, "key_pass"));  // not on this map: what he came in with may do
}

TEST(only_a_key_he_has_taken_is_in_his_hand) {
  sb::WayThrough w;
  w.steps = {key_step("key_airstrike_target", false), key_step("key_red_key", true)};
  CHECK(!sb::way_key_in_hand(w, "key_airstrike_target"));
  w.steps[0].done = true;
  CHECK(sb::way_key_in_hand(w, "key_airstrike_target"));
  CHECK(!sb::way_key_in_hand(w, "key_pass"));
}

// ware2: three cubes lie about, and its first lock takes the one ware1 gave him.
TEST(a_cube_carried_in_opens_a_lock_with_more_cubes_on_the_map) {
  sb::WayThrough w;
  w.steps = {key_step("key_power_cube", false), key_step("key_power_cube", false)};
  CHECK(sb::way_key_waits(w, "key_power_cube"));
  w.keys_carried = true;
  CHECK(!sb::way_key_waits(w, "key_power_cube"));
}

TEST(the_prisoner_whose_death_brings_the_pass_is_gone_after_and_then_the_pass) {
  const auto r = with_prisoner();
  const sb::BotView s(*r);
  sb::WayThrough w;
  sb::way_key_bearers(w, s, jail());
  CHECK(w.key_monsters == std::vector<int>{kPrisoner});  // not the one with a path to walk
  CHECK(w.steps.size() == 1);
  CHECK(w.steps[0].comes && w.steps[0].name == "key_pass" && w.steps[0].node < 0);

  sb::NavGraph g;
  sb::way_keys_follow(w, g, s);
  CHECK(w.steps[0].ent < 0);            // nothing lies there yet
  r->world.entities.resize(kPass + 1);  // past the server's own, as what is dropped lies
  for (sh::WorldEntity& e : r->world.entities) e.free = true;
  sh::WorldEntity& pass = r->world.entities[kPass];
  pass.free = false;
  pass.modelindex = 1;              // a bone of his first
  pass.origin = {-860, 936, -616};  // thrown out
  sb::way_keys_follow(w, g, s);
  CHECK(w.steps[0].ent < 0);
  pass.modelindex = 2;
  sb::way_keys_follow(w, g, s);
  CHECK(w.steps[0].ent == kPass);
  CHECK(w.steps[0].lo.x < -860 && w.steps[0].hi.x > -860);
  pass.origin.z = -640;  // seen on its way down: where it comes to rest counts
  sb::way_keys_follow(w, g, s);
  CHECK(w.steps[0].lo.z < -640);
}

// city2's data spinner lies on a stand 100 units down a pit; the console's button brings it up.
TEST(a_key_that_rides_a_stand_up_is_gone_for_where_it_stands_now) {
  const auto r = with_prisoner();
  const sb::BotView s(*r);
  sb::NavGraph g;
  g.nodes.resize(2);
  g.nodes[0].origin = {-64, -224, -872};  // down on the stand
  g.nodes[1].origin = {-64, -224, -760};  // and level with the floor
  sh::Edict& spinner = r->sv.edicts[kPrisoner];
  spinner.free = false;
  spinner.modelindex = 1;
  spinner.origin = {-64, -224, -883};
  sb::WayThrough w;
  w.steps = {key_step("key_data_spinner", false)};
  sb::WayStep& st = w.steps[0];
  st.ent = kPrisoner;
  st.lo = spinner.origin - sh::Vec3f{16, 16, 16};
  st.hi = spinner.origin + sh::Vec3f{16, 16, 32};
  st.node = 0;
  sb::way_keys_follow(w, g, s);
  CHECK(st.node == 0);
  spinner.origin.z = -771;
  sb::way_keys_follow(w, g, s);
  CHECK(st.node == 1);
}

TEST(a_prisoner_dead_since_an_earlier_visit_brings_no_key_step) {
  const auto r = with_prisoner();
  r->sv.edicts[kPrisoner].health = 0;
  const sb::BotView s(*r);
  sb::WayThrough w;
  sb::way_key_bearers(w, s, jail());
  CHECK(w.key_monsters.empty() && w.steps.empty());
}
