// The machine that moves rooms (kits/sectors/movers.hpp) and what it asks of the rooms beside one
// (neighbours.hpp): steps, arrivals, waits, a body in the way, stopping and waking, and a copy
// that goes the same way again.
//
// ge:summary Tests movers: arrival a step late, jumps, waits, held, slowed, stopped, copied;
// ge:summary neighbours
// ge:keywords test sectors movers door lift crusher wait held stop wake neighbours lowest highest
// ge:skill sectors testing
#include "sectors/movers.hpp"

#include <array>
#include <vector>

#include "check.hpp"
#include "sectors/neighbours.hpp"
#include "sectors/sample.hpp"

namespace sc = ge::sectors;
namespace core = ge::core;
using sc::AtEnd;
using sc::Mover;
using sc::MoverEvent;
using sc::Plane;
using sc::Way;
using sc::WhenHeld;

namespace {

core::Fixed units(int n) { return core::fixed_of(n, core::Over::wrap); }

struct Rig {
  sc::Form form = sc::sample_form();
  sc::Changes changes;
  sc::Movers all = sc::make_movers(form);
  std::vector<MoverEvent> heard;
  int pressed = 0;
  core::Fixed body = units(0);  // the height that must stay free

  sc::MoverHooks hooks() {
    sc::MoverHooks h;
    h.game = this;
    h.fits = [](void* game, int room, bool harms) {
      Rig& rig = *static_cast<Rig*>(game);
      const sc::Room& r = rig.form.rooms[size_t(room)];
      const bool fits = r.ceiling.height - r.floor.height >= rig.body;
      if (!fits && harms) rig.pressed++;
      return fits;
    };
    h.told = [](void* game, Mover&, MoverEvent event) {
      if (event != MoverEvent::stepped) static_cast<Rig*>(game)->heard.push_back(event);
    };
    return h;
  }
  bool step(int mover) { return sc::step_mover(all, mover, form, changes, hooks()); }
  core::Fixed ceiling() const { return form.rooms[sc::kDoor].ceiling.height; }
  void shape(int floor, int ceiling) {
    form.rooms[sc::kDoor].floor.height = units(floor);
    form.rooms[sc::kDoor].ceiling.height = units(ceiling);
  }
};

Mover door(Way way, int low, int high, int speed) {
  Mover m;
  m.room = sc::kDoor;
  m.plane = Plane::ceiling;
  m.way = way;
  m.low = units(low);
  m.high = units(high);
  m.speed = m.full = units(speed);
  return m;
}

}  // namespace

TEST(a_way_the_speed_divides_takes_a_tic_more) {
  Rig rig;
  rig.shape(0, 0);
  const int m = sc::add_mover(rig.all, door(Way::up, 0, 8, 2));
  for (int i = 1; i <= 4; i++) CHECK(rig.step(m) && rig.ceiling() == units(2 * i));
  CHECK(sc::is_moving(rig.all, sc::kDoor) && rig.heard.empty());
  CHECK(!rig.step(m) && rig.ceiling() == units(8));
  CHECK(!sc::is_moving(rig.all, sc::kDoor));
  CHECK(rig.heard == std::vector<MoverEvent>{MoverEvent::high});
  CHECK(sc::add_mover(rig.all, door(Way::down, 0, 8, 2)) == m);  // its place is used again
}

TEST(a_goal_on_the_wrong_side_is_reached_in_one_jump) {
  Rig rig;
  rig.shape(0, 100);
  const int m = sc::add_mover(rig.all, door(Way::up, 0, 40, 2));
  CHECK(!rig.step(m) && rig.ceiling() == units(40));
}

TEST(it_waits_and_goes_back) {
  Rig rig;
  rig.shape(0, 0);
  Mover d = door(Way::up, 0, 4, 4);
  d.at_high = AtEnd::wait;
  d.wait_high = 3;
  const int m = sc::add_mover(rig.all, d);
  const std::array<int, 7> heights = {4, 4, 4, 4, 4, 0, 0};
  for (size_t i = 0; i < heights.size(); i++) {
    CHECK(rig.step(m) == (i + 1 < heights.size()));
    CHECK(rig.ceiling() == units(heights[i]));
  }
  CHECK(
      (rig.heard == std::vector<MoverEvent>{MoverEvent::high, MoverEvent::left, MoverEvent::low}));
}

TEST(a_body_in_the_way) {
  Rig rig;
  rig.body = units(56);
  rig.shape(0, 58);
  Mover turns = door(Way::down, 0, 58, 2);
  turns.when_held = WhenHeld::turn;
  int m = sc::add_mover(rig.all, turns);
  CHECK(rig.step(m) && rig.ceiling() == units(56));
  CHECK(rig.step(m) && rig.ceiling() == units(56));  // taken back, and turned
  CHECK(rig.heard.back() == MoverEvent::turned && rig.pressed == 0);
  CHECK(rig.step(m) && !rig.step(m));

  // A crusher keeps the step it took, slows, and is fast again once it has been at the end.
  rig.shape(0, 58);
  Mover harms = door(Way::down, 48, 58, 4);
  harms.slow = units(1);
  harms.harms = true;
  harms.when_held = WhenHeld::slow;
  harms.at_low = harms.at_high = AtEnd::turn;
  m = sc::add_mover(rig.all, harms);
  CHECK(rig.step(m) && rig.ceiling() == units(54) && rig.pressed == 1);
  CHECK(rig.step(m) && rig.ceiling() == units(53));
  for (int i = 0; i < 6; i++) rig.step(m);
  CHECK(rig.heard.back() == MoverEvent::low);
  const core::Fixed lowest = rig.ceiling();
  CHECK(rig.step(m) && rig.ceiling() == lowest + units(4));  // up is held by nobody
}

TEST(stopped_and_woken_together) {
  Rig rig;
  rig.shape(0, 0);
  Mover d = door(Way::up, 0, 64, 2);
  d.family = 3;
  d.tag = 9;
  const int m = sc::add_mover(rig.all, d);
  rig.step(m);
  sc::stop_movers(rig.all, 3, 8);
  sc::stop_movers(rig.all, 2, 9);
  CHECK(rig.step(m) && rig.ceiling() == units(4));
  sc::stop_movers(rig.all, 3, 9);
  CHECK(rig.step(m) && rig.ceiling() == units(4) && sc::is_moving(rig.all, sc::kDoor));
  sc::wake_movers(rig.all, 3, 9);
  CHECK(rig.step(m) && rig.ceiling() == units(6));
}

// A bot tries a way and goes back to an earlier moment: the whole state is plain values.
TEST(a_copy_set_back_goes_the_same_way) {
  Rig rig;
  rig.shape(0, 0);
  Mover d = door(Way::up, 0, 7, 3);
  d.at_high = AtEnd::wait;
  d.wait_high = 2;
  const int m = sc::add_mover(rig.all, d);
  rig.step(m);
  const Rig kept = rig;
  std::vector<core::Fixed> first, second;
  for (bool on = true; on; first.push_back(rig.ceiling())) on = rig.step(m);
  rig = kept;
  for (bool on = true; on; second.push_back(rig.ceiling())) on = rig.step(m);
  CHECK(first == second && first.size() == 7);
}

TEST(what_it_takes_over_when_done) {
  Rig rig;
  rig.shape(0, 0);
  Mover d = door(Way::up, 0, 1, 2);
  d.picture = rig.form.rooms[sc::kYard].floor.picture;
  d.kind = 0;
  rig.form.rooms[sc::kDoor].kind = 7;
  CHECK(!rig.step(sc::add_mover(rig.all, d)));
  CHECK(rig.form.rooms[sc::kDoor].kind == 0);
  CHECK(rig.form.rooms[sc::kDoor].floor.picture == d.picture);
}

TEST(the_rooms_beside) {
  sc::Form form = sc::sample_form();
  const auto floor = [&](int room) -> core::Fixed& {
    return form.rooms[size_t(room)].floor.height;
  };
  std::vector<int> beside;
  for (const int line : sc::room_lines(form, sc::kDoor)) {
    const int room = sc::room_beyond(form.lines[size_t(line)], sc::kDoor);
    if (room != sc::kNone) beside.push_back(room);
  }
  CHECK(beside.size() == 2);
  floor(beside[0]) = units(24);
  floor(beside[1]) = units(-8);
  floor(sc::kDoor) = units(0);
  CHECK(sc::lowest_floor(form, sc::kDoor, units(0)) == units(-8));
  CHECK(sc::highest_floor(form, sc::kDoor, units(-500)) == units(24));
  CHECK(sc::next_floor(form, sc::kDoor, 20) == units(24));
  floor(sc::kDoor) = units(30);
  CHECK(sc::next_floor(form, sc::kDoor, 20) == units(30));  // none is higher
  CHECK(sc::highest_floor(form, sc::kDoor, units(100)) == units(100));
  form.rooms[size_t(beside[0])].light = 40;
  form.rooms[size_t(beside[1])].light = 200;
  CHECK(sc::darkest_beside(form, sc::kDoor, 255) == 40);
  CHECK(sc::brightest_beside(form, sc::kDoor, 0) == 200);
}
