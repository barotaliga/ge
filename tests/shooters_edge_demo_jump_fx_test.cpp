// A jump in time and the effects drawn over it (client/demos/demo_video.hpp's `demo_fx_jump`): the
// players standing where the recording is watched from now did not just arrive there, so nobody is
// built up out of dust and the eye's own view opens in no flash; one who does come later still
// does.
//
// ge:summary Tests that a demo's jump in time warps nobody in and flashes no view
// ge:keywords demo-seek jumps warps arrival demo_fx_jump fx_begin_within multiview
// ge:skill testing shooter replay
#include <string>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_video.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;

namespace {

struct Watched {
  cl::Demo demo;
  cl::DemoFx fx;
  cl::FxState state;
  cl::FxFrame out;
  double t = 0;
  bool in_steps = false;  // drawn as a page draws: the scene, then its effects, by itself

  Watched() {
    std::string error;
    CHECK(cl::open_demo(cl::write_multiview_match(cl::highlight_match()), demo, error));
    state.on.warps = true;
  }
  void read(int frames) {
    std::string error;
    for (int i = 0; i < frames; i++) CHECK(cl::next_frame(demo, error) == cl::DemoRead::frame);
  }
  void draw() {
    t += 0.05;
    if (!in_steps) return cl::demo_fx_step(demo.state, fx, nullptr, {}, state, t, 0.05, out);
    cl::FxScene scene;
    cl::demo_fx_frame(demo.state, fx);
    cl::demo_fx_scene(demo.state, fx, nullptr, {}, scene);
    cl::step_fx(scene, state, t, 0.05, out);
  }
};

}  // namespace

TEST(nobody_arrives_by_a_jump_in_time_on_a_page) {
  Watched w;
  w.in_steps = true;
  w.read(240);
  CHECK(cl::demo_fx_jump(1, w.demo.state, w.fx, w.state, w.out));
  w.draw();
  CHECK(w.state.warps.live.empty() && w.state.warps.last.size() >= 3);
  CHECK(w.out.arrival_s < 0);
}

TEST(nobody_arrives_by_a_jump_in_time) {
  Watched w;
  w.read(40);
  w.draw();
  CHECK(!w.state.warps.live.empty());  // the first frame drawn: they come into the world
  for (int i = 0; i < 30; i++) w.read(1), w.draw();
  CHECK(w.state.warps.live.empty());
  w.read(200);
  CHECK(cl::demo_fx_jump(1, w.demo.state, w.fx, w.state, w.out));
  w.draw();
  CHECK(w.state.warps.live.empty() && w.state.warps.last.size() >= 3);
  CHECK(w.out.arrival_s < 0);
  w.state.warps.last.erase(w.state.warps.last.begin());  // one not there a frame ago
  w.read(1);
  w.draw();
  CHECK(w.state.warps.live.size() == 1);
}
