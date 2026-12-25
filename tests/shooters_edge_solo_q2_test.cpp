// The solo player on Quake II's campaign rules (games/shooters_edge/labs/solo_q2.hpp): a unit of
// two levels, the first shut by a door that wants the key behind him, the second by one a button
// opens; a way out he does not mean is kept out of; a lift with a cage round it is ridden.
//
// ge:summary Tests: the solo player on Quake II's rules: key, lock, button, unit, exits, caged lift
// ge:keywords test q2 solo campaign-play unit key trigger_key button exit changelevel plat cage
// ge:skill shooterbots bots
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "brush/write.hpp"
#include "check.hpp"
#include "shooterbots/solo_plan.hpp"
#include "shooterbots/solo_run.hpp"
#include "shooters_edge/labs/solo_q2.hpp"
#include "vfs/pak.hpp"

namespace {

namespace br = ge::brush;
namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
namespace sl = shooters_edge::labs;

using Pairs = std::vector<std::pair<std::string, std::string>>;

// A room x -512..512, y -256..256 with him at its west end, in the family's own bytes.
struct Room {
  br::BrushWorld world;

  explicit Room(float high = 256) {
    world.models.resize(1);
    solid(0, {-512, -256, -16}, {512, 256, 0});
    solid(0, {-528, -256, -16}, {-512, 256, high});
    solid(0, {512, -256, -16}, {528, 256, high});
    solid(0, {-528, 256, -16}, {528, 272, high});
    solid(0, {-528, -272, -16}, {528, -256, high});
    put({{"classname", "info_player_start"}, {"origin", "-400 0 24"}, {"angle", "0"}});
  }
  void solid(size_t model, sh::Vec3f lo, sh::Vec3f hi) {
    const float a[3] = {lo.x, lo.y, lo.z}, b[3] = {hi.x, hi.y, hi.z};
    world.models[model].push_back(br::box_brush(a, b, sh::kSqSolid, "world/wall"));
  }
  size_t mover(sh::Vec3f lo, sh::Vec3f hi, Pairs pairs) {
    const size_t model = world.models.size();
    world.models.emplace_back();
    solid(model, lo, hi);
    pairs.emplace_back("model", "*" + std::to_string(model));
    put(std::move(pairs));
    return model;
  }
  void put(Pairs pairs) {
    br::Entity e;
    e.pairs = std::move(pairs);
    world.entities.push_back(std::move(e));
  }
  // A wall across the room with a doorway that `gate` shuts.
  void gate() {
    solid(0, {-8, -256, 0}, {8, -48, 256});
    solid(0, {-8, 48, 0}, {8, 256, 256});
    solid(0, {-8, -48, 112}, {8, 48, 256});
    mover({-8, -48, 0}, {8, 48, 112},
          {{"classname", "func_door"}, {"targetname", "gate"}, {"angle", "-1"}, {"wait", "-1"}});
  }
  void exit(sh::Vec3f lo, sh::Vec3f hi, const std::string& name, const std::string& map) {
    mover(lo, hi, {{"classname", "trigger_multiple"}, {"target", name}});
    put({{"classname", "target_changelevel"}, {"targetname", name}, {"map", map}});
  }
  [[nodiscard]] std::vector<uint8_t> bytes() const {
    std::vector<uint8_t> out;
    std::string error;
    CHECK_MSG(br::write_brush_world(world, &out, &error), error);
    return out;
  }
};

std::unique_ptr<sl::SoloQ2> begin(std::vector<std::pair<std::string, std::vector<uint8_t>>> maps) {
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
  files.reserve(maps.size());
  for (auto& [name, bytes] : maps) files.emplace_back("maps/" + name + ".bsp", std::move(bytes));
  std::vector<uint8_t> pack;
  std::string error;
  CHECK_MSG(ge::vfs::write_pak(files, &pack, &error), error);
  auto game = std::make_unique<sl::SoloQ2>();
  CHECK_MSG(game->begin(std::move(pack), maps[0].first, 1), game->error);
  return game;
}

sb::SoloReport play(sl::SoloQ2& game, const char* steps) {
  sb::SoloPlan plan;
  std::string error;
  CHECK_MSG(sb::solo_plan(steps, &plan, &error), error);
  sb::SoloRules rules;
  rules.trail = true;
  rules.trail_every = 0;  // every turn, so the last is where he left
  rules.played_s = 90;
  return sb::solo_run(game.host(), plan, rules);
}

}  // namespace

TEST(a_unit_is_played_through_the_key_before_its_lock_and_the_button_before_its_door) {
  Room first;
  first.gate();
  first.put({{"classname", "key_blue_key"}, {"origin", "-300 -200 24"}});
  first.mover({-60, -48, 0}, {-20, 48, 96},
              {{"classname", "trigger_multiple"}, {"target", "lock"}});
  first.put({{"classname", "trigger_key"},
             {"targetname", "lock"},
             {"item", "key_blue_key"},
             {"target", "gate"}});
  first.exit({440, -60, 0}, {500, 60, 96}, "out", "second");
  Room second;
  second.gate();
  second.mover({-300, 240, 32}, {-240, 256, 96},
               {{"classname", "func_button"}, {"target", "gate"}, {"angle", "90"}, {"wait", "-1"}});
  second.exit({440, -60, 0}, {500, 60, 96}, "out", "*after");
  const auto game = begin({{"first", first.bytes()}, {"second", second.bytes()}});
  const sb::SoloReport a = play(*game, "leave");
  CHECK_MSG(a.out, a.why_not);
  CHECK_MSG(game->next_level(), game->error);
  CHECK(game->map() == "second");
  const sb::SoloReport b = play(*game, "leave");
  CHECK_MSG(b.out, b.why_not);
}

TEST(he_leaves_by_the_way_out_he_means_and_walks_round_the_other) {
  Room room;
  room.exit({-100, -160, 0}, {100, 160, 96}, "near", "wrong");
  room.exit({440, -60, 0}, {500, 60, 96}, "far", "right");
  const auto game = begin({{"room", room.bytes()}});
  const sb::SoloReport r = play(*game, "leave far");
  CHECK_MSG(r.out, r.why_not);
  CHECK(!r.trail.empty() && r.trail.back().x > 400);
}

TEST(a_lift_with_a_cage_round_it_takes_him_to_the_floor_above) {
  Room room(512);
  room.solid(0, {128, -256, 0}, {512, 256, 192});
  // Its floor, two sides and a roof; `lip` brings the place that sets it going down to its floor.
  const size_t lift = room.mover({0, -64, 176}, {128, 64, 192},
                                 {{"classname", "func_plat"}, {"height", "184"}, {"lip", "144"}});
  room.solid(lift, {0, -64, 192}, {128, -56, 320});
  room.solid(lift, {0, 56, 192}, {128, 64, 320});
  room.solid(lift, {0, -64, 320}, {128, 64, 328});
  room.exit({440, -60, 192}, {500, 60, 290}, "out", "after");
  const auto game = begin({{"room", room.bytes()}});
  const sb::SoloReport r = play(*game, "leave");
  CHECK_MSG(r.out, r.why_not);
}
