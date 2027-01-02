// Changes of a form in play (kits/sectors/change.hpp): each is set once and told once, every
// reader gets them at its own pace, and one left behind is told to read everything.
//
// ge:summary Tests changes in play: setters, news by cursor, forgetting, a reader left behind
// ge:keywords test sectors change news cursor forget whole height light picture shift
// ge:skill sectors testing
#include "sectors/change.hpp"

#include "check.hpp"
#include "sectors/sample.hpp"

namespace sc = ge::sectors;
using sc::What;

namespace {

ge::core::Fixed units(int n) { return ge::core::fixed_of(n, ge::core::Over::wrap); }

}  // namespace

TEST(a_change_is_set_and_told_once) {
  sc::Form form = sc::sample_form();
  sc::Changes changes;
  CHECK(sc::set_height(form, changes, sc::kDoor, sc::Plane::ceiling, units(2)));
  CHECK(!sc::set_height(form, changes, sc::kDoor, sc::Plane::ceiling, units(2)));
  CHECK(sc::set_height(form, changes, sc::kLift, sc::Plane::floor, units(60)));
  CHECK(sc::set_light(form, changes, sc::kHall, 80) &&
        !sc::set_light(form, changes, sc::kHall, 80));
  CHECK(sc::set_surface_picture(form, changes, sc::kHall, sc::Plane::floor, 4));
  CHECK(sc::set_surface_picture(form, changes, sc::kHall, sc::Plane::ceiling, 4));
  CHECK(sc::set_side_picture(form, changes, 1, sc::Part::middle, 2));
  CHECK(sc::set_side_shift(form, changes, 1, units(1), {}));
  CHECK(!sc::set_side_shift(form, changes, 1, units(1), {}));
  const std::vector<sc::Change> want = {{What::ceiling_height, sc::kDoor},
                                        {What::floor_height, sc::kLift},
                                        {What::light, sc::kHall},
                                        {What::floor_picture, sc::kHall},
                                        {What::ceiling_picture, sc::kHall},
                                        {What::side_picture, 1},
                                        {What::side_shift, 1}};
  CHECK(changes.list == want);
  CHECK(form.rooms[sc::kDoor].ceiling.height == units(2) && form.sides[1].middle == 2);
}

TEST(each_reader_at_its_own_pace) {
  sc::Form form = sc::sample_form();
  sc::Changes changes;
  uint64_t picture = 0, sound = 0;
  sc::set_light(form, changes, 0, 1);
  CHECK(sc::news_since(changes, &picture).list.size() == 1);
  sc::set_light(form, changes, 1, 2);
  sc::News news = sc::news_since(changes, &picture);
  CHECK(!news.whole && news.list.size() == 1 && news.list[0].of == 1);
  CHECK(sc::news_since(changes, &picture).list.empty());
  CHECK(sc::news_since(changes, &sound).list.size() == 2);
  sc::forget(&changes, picture);
  CHECK(changes.list.empty() && changes.dropped == 2);
  sc::set_light(form, changes, 2, 3);
  news = sc::news_since(changes, &sound);
  CHECK(!news.whole && news.list.size() == 1 && news.list[0].of == 2);
}

TEST(a_reader_left_behind_reads_the_whole_form) {
  sc::Form form = sc::sample_form();
  sc::Changes changes;
  uint64_t slow = 0;
  for (int light = 1; light <= 3; light++) sc::set_light(form, changes, 0, light);
  sc::forget(&changes, 2);
  sc::News news = sc::news_since(changes, &slow);
  CHECK(news.whole && news.list.empty());
  CHECK(slow == 3 && !sc::news_since(changes, &slow).whole);
  sc::forget(&changes, 1);  // already gone
  sc::forget(&changes, 99);
  CHECK(changes.list.empty() && changes.dropped == 3);
}
