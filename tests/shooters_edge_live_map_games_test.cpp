// EVERY GAME'S PLAYERS SHOW ON THE LIVE MAP: each client module of the build plays the short match
// it wrote of itself (`ClientModule::sample_recording`) and every frame drawn is asked who stands
// on it: the player whose recording it is, and another. A game ported anew is held to it as soon
// as its row is in the build, so a player shown nowhere is a red test, never a bug a watcher finds.
//
// ge:summary Test: every ported game's own sample match shows its players on the live map
// ge:keywords live-map port-contract sample_recording client-module every-game players-shown
// ge:skill port-game map-design testing
#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_players.hpp"
#include "shooters_edge/livemap/live_map.hpp"
#include "ui/draw.hpp"

namespace cl = shooters_edge::client;
namespace lv = shooters_edge::livemap;

namespace {

// Games whose row owes its sample still. Nothing is added here: a new game writes its sample.
constexpr std::array<std::string_view, 1> kOwing = {"rtcw"};

// A bare floor, 4096 units a side, under wherever a sample's players walk.
std::shared_ptr<const lv::Plate> bare_plate() {
  auto p = std::make_shared<lv::Plate>();
  p->map = "bare";
  p->image = ge::ui::make_image(512, 512, {0.3f, 0.3f, 0.3f, 1});
  p->frame.scale = 0.125;
  p->frame.lo[0] = p->frame.lo[1] = p->frame.lo[2] = -2048;
  p->frame.hi[0] = p->frame.hi[1] = p->frame.hi[2] = 2048;
  return p;
}

// "<id>: <text>".
std::string told(std::string id, const std::string& text) { return id.append(": ").append(text); }

}  // namespace

TEST(every_games_players_show_on_the_live_map) {
  CHECK(!cl::client_modules().empty());
  for (const cl::ClientModule* m : cl::client_modules()) {
    const std::string id = m->id;
    const bool owes = std::find(kOwing.begin(), kOwing.end(), id) != kOwing.end();
    CHECK_MSG((m->sample_recording != nullptr) != owes,
              owes ? id + " has its sample_recording now; next: take it off kOwing here"
                   : id + " has no sample_recording; next: write a short match of the game in code "
                          "(two named players in sight) and name it in its client module's row "
                          "(client_module.hpp; q3/client/q3_demo_script.cpp is a pattern)");
    if (m->sample_recording == nullptr) continue;
    cl::Demo d;
    std::string error;
    CHECK_MSG(cl::open_demo(m->sample_recording(), d, error), told(id, error));
    CHECK_MSG(d.state.module == m, id + ": its sample opened as another game's");
    const cl::SearchPath none;
    lv::LiveMap lm;
    lv::live_map_take(lm, none, {}, bare_plate());
    int frames = 0, own = 0, others = 0, followed = 0;
    for (cl::DemoRead r = cl::next_frame(d, error); r != cl::DemoRead::end;
         r = cl::next_frame(d, error)) {
      CHECK_MSG(r == cl::DemoRead::frame, told(id, error));
      if (r != cl::DemoRead::frame) break;
      const cl::DemoState& s = d.state;
      ++frames;
      lv::LiveView v;
      v.area = {0, 0, 512, 512};
      v.follow = s.player;
      v.now_s = s.time;
      ge::ui::DrawList dl;
      dl.begin(512, 512);
      lv::draw_live_map(lm, s, v, dl);
      cl::DemoEntity e;
      const bool he = cl::player_stands(s, s.player, e);
      if (he) {
        ++own;
        // Under his own eye.
        CHECK_MSG(std::abs(e.origin.x - s.eye.x) < 32 && std::abs(e.origin.y - s.eye.y) < 32,
                  id + ": the followed player stands away from his eye");
      }
      others += lm.players_shown > (he ? 1 : 0) ? 1 : 0;
      followed += lv::next_followed(s, s.player, 1) != s.player ? 1 : 0;
    }
    const std::string said = id + ": of " + std::to_string(frames) +
                             " frames, the followed player in " + std::to_string(own) +
                             ", another in " + std::to_string(others) + ", another to follow in " +
                             std::to_string(followed);
    // The first frames may come before everyone is in.
    const int most = frames * 3 / 4;
    CHECK_MSG(frames > 0 && own >= most && others >= most && followed >= most,
              said + "; next: client/demo_players.hpp says what the state must tell");
    CHECK_MSG(lm.figures_drawn > 0, id + ": dots only, no figure");
  }
}
