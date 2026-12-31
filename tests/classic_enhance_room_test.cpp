// The room for enhanced pictures (games/shooters_edge/classic/enhance/room.hpp): with none set all
// is let in; with some, a world's walls take it before its skins, whatever came first, the flat
// pictures have their own, and a new world starts with all of it.
//
// ge:summary Tests the memory budget of enhanced pictures: walls first, then skins, flat apart
// ge:keywords test enhance picture-room budget walls skins flat fresh_world_room
// ge:skill classic testing
#include "check.hpp"
#include "shooters_edge/classic/enhance/room.hpp"

namespace gc = ge::classic;
using Kind = gc::PictureKind;

namespace {
constexpr uint64_t kOne = uint64_t{64} * 64 * 4;  // what a 64 x 64 picture takes
struct NoRoomAfter {
  ~NoRoomAfter() { gc::set_picture_room({}); }
};
}  // namespace

TEST(with_no_room_set_every_picture_is_let_in) {
  gc::set_picture_room({});
  CHECK(gc::picture_fits(Kind::wall, "a", 16384, 16384));
  CHECK(gc::picture_fits(Kind::flat, "b", 16384, 16384));
  CHECK(gc::picture_room_use().left == 0);
}

TEST(walls_find_room_before_the_skins_whatever_came_first) {
  const NoRoomAfter after;
  gc::set_picture_room({kOne * 4, kOne, 64});
  CHECK(gc::picture_fits(Kind::thing, "skin", 64, 64));
  CHECK(gc::picture_fits(Kind::wall, "wall", 64, 64, 2));       // with its relief
  CHECK(gc::picture_fits(Kind::wall, "large", 256, 256));       // drawn at 64
  CHECK(!gc::picture_fits(Kind::thing, "other skin", 64, 64));  // full
  CHECK(gc::picture_fits(Kind::thing, "skin", 64, 64));         // once in, in
  CHECK(gc::picture_fits(Kind::wall, "last", 64, 64));  // what the walls have left is a wall's
  CHECK(!gc::picture_fits(Kind::wall, "past", 64, 64));
  const gc::RoomUse use = gc::picture_room_use();
  CHECK(use.walls == kOne * 4 && use.things == kOne && use.left == 2);
}

TEST(a_new_world_has_all_of_its_room_and_the_flat_pictures_keep_theirs) {
  const NoRoomAfter after;
  gc::set_picture_room({kOne, kOne, 64});
  CHECK(gc::picture_fits(Kind::flat, "bar", 64, 64));
  CHECK(gc::picture_fits(Kind::wall, "wall", 64, 64));
  CHECK(!gc::picture_fits(Kind::flat, "menu", 1, 1));
  gc::fresh_world_room();
  CHECK(gc::picture_room_use().left == 0);
  CHECK(gc::picture_fits(Kind::wall, "other", 64, 64));
  CHECK(!gc::picture_fits(Kind::flat, "menu", 1, 1));
}
