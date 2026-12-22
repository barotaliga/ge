// The lightning boss's buttons (bot/brain/way_bosses.hpp): each electrode's plate in turn, the
// nearest first, the bolt's once both are down, and the next round begun as soon as the electrodes
// start back up, not once they are home.
//
// ge:summary Which button the lightning boss asks for as its electrodes move
// ge:keywords way_bolt_pick lightning-boss chthon electrode plate test
// ge:skill shooterbots bots testing
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/way_bosses.hpp"
#include "check.hpp"
#include "shooter_loop_bench.hpp"

namespace sb = ge::shooterbots;
namespace sh = ge::shooter;
namespace lb = ge::test::loop;

namespace {

struct View {
  explicit View(const sh::Server& server) : sv(server) {}
  const sh::Server& sv;
  sh::RulesWorld world;
  std::vector<std::string> models{""}, sounds{""};
  std::string map_name = "test";
};

// Two electrodes at rest, a plate for each (steps 0 and 1, the first nearer), the bolt's (step 2).
struct Pit {
  lb::Bench bench;
  std::unique_ptr<View> view;
  sb::WayThrough w;
  int a = 0, b = 0;
  Pit() {
    bench.start({lb::box({-1024, -1024, -64}, {1024, 1024, 0})});
    a = sh::spawn_edict(bench.sv);
    b = sh::spawn_edict(bench.sv);
    view = std::make_unique<View>(bench.sv);
    w.steps.resize(3);
    w.search.reset(3);
    for (int32_t k = 0; k < 3; k++) {
      w.steps[static_cast<size_t>(k)].kind = sb::WayKind::button;
      w.steps[static_cast<size_t>(k)].node = k;
      w.search.seed(k, 1 + k);
    }
    w.bolt.electrodes = {a, b};
    w.bolt.electrodes_at = {{0, 0, 0}, {0, 0, 0}};
    w.bolt.plates = {{0}, {1}};
    w.bolt.fire = 2;
    at(0, 0);
  }
  void at(float za, float zb) {
    bench.sv.edicts[static_cast<size_t>(a)].origin = {0, 0, za};
    bench.sv.edicts[static_cast<size_t>(b)].origin = {0, 0, zb};
  }
  int pick() { return sb::way_bolt_pick(w, sb::BotView(*view)); }
};

}  // namespace

TEST(each_electrode_is_let_down_before_the_bolt_is_fired) {
  Pit x;
  CHECK(x.pick() == 0);
  x.at(-20, 0);
  CHECK(x.pick() == 1);
  x.at(-256, -20);
  CHECK(x.pick() == 2);
  x.at(-256, -256);
  CHECK(x.pick() == 2);
  CHECK(x.pick() == 2);  // both down and still
}

TEST(the_next_round_begins_while_the_electrodes_go_back_up) {
  Pit x;
  x.at(-256, -256);
  CHECK(x.pick() == 2);
  x.at(-248, -248);  // the bolt struck: both start back
  CHECK(x.pick() == 0);
  x.at(-200, -240);  // the first plate stepped on: only the other is asked for once it turns
  x.pick();
  x.at(-210, -230);
  CHECK(x.pick() == 1);
}
