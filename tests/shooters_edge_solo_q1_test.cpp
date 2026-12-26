// The solo player on Quake's campaign rules (games/shooters_edge/labs/solo_q1.hpp): the hall whose
// door a lever opens played to its exit, the same run twice to the same trail, a run begun again
// from its save, and his trail drawn over a map's floors.
//
// ge:summary Tests: the solo player on Quake's campaign: lever, door, exit, repeats, saves, picture
// ge:keywords test q1 solo campaign-play hall lever door exit save load trail picture
// ge:skill shooterbots bots
#include <memory>
#include <string>
#include <vector>

#include "brush/write.hpp"
#include "check.hpp"
#include "play/level_run.hpp"
#include "shooter/brush_contents.hpp"
#include "shooterbots/solo_plan.hpp"
#include "shooterbots/solo_run.hpp"
#include "shooters_edge/labs/solo_game.hpp"
#include "shooters_edge/labs/solo_picture.hpp"
#include "shooters_edge/labs/solo_plans.hpp"
#include "shooters_edge/labs/solo_q1.hpp"

namespace {

namespace sb = ge::shooterbots;
namespace sl = shooters_edge::labs;

std::unique_ptr<sl::SoloQ1> begin() {
  auto game = std::make_unique<sl::SoloQ1>();
  CHECK_MSG(game->begin("hall", 1, 1, &shooters_edge::bots::coop_hall_exit_map, nullptr, false),
            game->error);
  return game;
}

ge::play::LevelResult play(const sb::SoloHost& host) {
  sb::SoloPlan plan;
  std::string error;
  CHECK_MSG(sb::solo_plan(sl::solo_steps("hall"), &plan, &error), error);
  sl::SoloLevelGame level(host, plan);
  return ge::play::play_level(level, sl::solo_rules(60, 120));
}

}  // namespace

TEST(the_hall_is_left_by_its_exit_and_a_second_run_is_the_same_one) {
  const auto a = begin(), b = begin();
  const ge::play::LevelResult first = play(a->host()), second = play(b->host());
  CHECK_MSG(first.end == ge::play::LevelEnd::left, first.why);
  CHECK(first.returns == 0);
  CHECK(first.trail == second.trail && first.beats == second.beats);
}

TEST(a_level_begun_again_from_its_save_is_the_level_that_was_saved) {
  const auto game = begin();
  const sb::SoloHost host = game->host();
  sb::SoloView v;
  sb::SoloKeys keys;
  keys.ahead = 1;
  for (int i = 0; i < 40; i++) CHECK(host.look(host.ctx, v) && host.play(host.ctx, keys, 14));
  CHECK(host.look(host.ctx, v));
  const sb::Vec3f stood = v.me.at;
  const double then = v.now;
  std::vector<uint8_t> save;
  CHECK_MSG(host.save(host.ctx, save), game->error);
  for (int i = 0; i < 40; i++) CHECK(host.play(host.ctx, keys, 14));
  CHECK(host.look(host.ctx, v));
  CHECK(ge::shooter::length(v.me.at - stood) > 16);
  CHECK_MSG(host.load(host.ctx, save), game->error);
  CHECK(host.look(host.ctx, v));
  CHECK(ge::shooter::length(v.me.at - stood) < 1);
  CHECK(v.now <= then + 0.2);
}

TEST(a_trail_is_drawn_over_the_floors_of_its_map) {
  namespace br = ge::brush;
  br::BrushWorld w;
  w.models.resize(1);
  const float lo[3] = {-256, -128, -16}, hi[3] = {256, 128, 0};
  w.models[0].push_back(br::box_brush(lo, hi, ge::shooter::kSqSolid, "world/floor"));
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  const std::vector<sb::Vec3f> way{
      {-200, 0, 24}, {-100, 0, 24}, {0, 0, 24}, {100, 0, 24}, {200, 0, 24}};
  const std::vector<ge::play::LevelDeath> died{{0, 1, {0, 90, 24}}};
  const sl::SoloDrawn r{way, died, true};
  ge::lab::Picture p;
  CHECK_MSG(sl::solo_picture(bytes, nullptr, r, 512, &p, &error), error);
  CHECK(p.width == 512 && p.height > 200);
  const auto red = [&](int x, int y) { return p.rgba[static_cast<size_t>(y * p.width + x) * 4]; };
  const int middle = p.height / 2;
  CHECK(red(p.width / 2 + 30, middle) > 200);       // the trail
  CHECK(red(p.width / 2 + 30, middle + 40) < 200);  // the floor beside it
  CHECK_MSG(!sl::solo_picture({}, nullptr, r, 512, &p, &error), "a map of no bytes was drawn");
}
