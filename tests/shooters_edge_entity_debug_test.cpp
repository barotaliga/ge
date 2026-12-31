// A recipe's entity tools: the entities in view listed nearest first with their model, and one
// hidden by number or model left out of what the world draws, then drawn again.
//
// ge:summary Test: entlist's lines and order, enthide by number and model, entshow
// ge:keywords test recipe entlist enthide entshow entities-in-view
// ge:skill window-recipes testing
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/view/entity_debug.hpp"

namespace cl = shooters_edge::client;

namespace {

cl::DemoState world() {
  cl::DemoState s;
  s.map = "aerowalk";
  s.models = {"", "maps/aerowalk.bsp", "progs/flame.mdl", "*3"};
  s.eye = {0, 0, 0};
  s.entities.resize(4);
  const auto put = [&s](size_t n, float x, int model, float alpha, bool present) {
    cl::DemoEntity& e = s.entities[n];
    e.origin = {x, 0, 0};
    e.model = model;
    e.alpha = alpha;
    e.present = present;
  };
  put(1, 500, 2, 1, true);
  put(2, 100, 3, 0.4f, true);
  put(3, 50, 2, 1, false);  // not this frame
  return s;
}

// What demo_placed asks of each entity before it draws it.
bool drawn(const cl::DemoState& s, int entity) {
  return !cl::entity_hidden(cl::hidden_entities(), entity,
                            s.models[static_cast<size_t>(s.entities[size_t(entity)].model)]);
}

}  // namespace

TEST(entlist_lists_what_is_present_nearest_first) {
  const std::string list = cl::entity_list(world(), 0);
  CHECK_MSG(list.starts_with("2 entities in view\n2    *3"), list);
  CHECK(list.find("alpha=0.40") != std::string::npos);
  CHECK(list.find("progs/flame.mdl") > list.find("*3"));
  CHECK(cl::entity_list(world(), 200).starts_with("1 entities in view"));
}

TEST(enthide_leaves_an_entity_out_by_number_or_model_and_entshow_brings_it_back) {
  const cl::DemoState s = world();
  cl::HiddenEntities& h = cl::hidden_entities();
  h = {};
  CHECK(drawn(s, 1) && drawn(s, 2));
  h.numbers = {2};
  CHECK(drawn(s, 1) && !drawn(s, 2));
  h = {.numbers = {}, .models = {"progs/flame.mdl"}};
  CHECK(!drawn(s, 1) && drawn(s, 2));
  h = {};
  CHECK(drawn(s, 1) && drawn(s, 2));
}

TEST(a_figure_the_eye_stands_in_is_not_drawn) {
  // A match mod's see-through marker at the spawn the player stands on: the eye (22 up) is in it.
  CHECK(cl::encloses_eye({160, 128, 248}, {160, 128, 270}));
  CHECK(!cl::encloses_eye({160, 128, 248}, {160, 180, 270}));  // a step beside it: drawn
  CHECK(!cl::encloses_eye({160, 128, 200}, {160, 128, 270}));  // an item at the feet: drawn
}

TEST(a_player_who_left_the_match_stands_nowhere_in_a_servers_recording) {
  // Such a recording says of a slot only what changed: one left empty keeps its last figure.
  cl::DemoState s = world();
  s.format = cl::DemoFormat::multiview;
  s.player = -1;
  s.players.resize(2);
  for (const size_t slot : {0u, 1u}) {
    s.players[slot].present = true;
    s.players[slot].model = 3;
    s.players[slot].origin = {900.0f + 100.0f * static_cast<float>(slot), 0, 0};
  }
  const auto placed = [&s](int entity) {
    std::vector<cl::Placed> out;
    cl::demo_placed(s, out, true);
    return std::ranges::any_of(out, [entity](const cl::Placed& p) { return p.entity == entity; });
  };
  s.names[0] = "stays";
  CHECK(placed(1));
  CHECK(!placed(2));
  s.names[1] = "came back";
  CHECK(placed(2));
}
