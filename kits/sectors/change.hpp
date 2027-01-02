// WHAT CHANGES WHILE A LEVEL IS PLAYED: a height, a picture, a shift or a light set in the form,
// and written down for whoever draws, collides or listens. They read the news when they are ready,
// each at its own pace, so nobody is called from inside a game's tick and the order is always the
// same.
//
//   Changes changes;                                   one a level, beside its Form
//   set_height(form, changes, 7, Plane::floor, h);     the one way to change a form in play
//   const News news = news_since(changes, &cursor);    a reader keeps its own cursor, first 0
//
// A value set to what it already is, is no news. `forget` drops what every reader has read; a
// reader left behind is told to read the whole form (`News::whole`), so news may be dropped at any
// time.
//
// ge:summary Heights, pictures, shifts and lights changed in play, and the news of it for readers
// ge:keywords change news cursor listener mover height light picture shift in-play forget
// ge:keywords set_height set_surface_picture set_light set_side_picture set_side_shift news_since
// ge:skill sectors
// ge:test tests/sectors_change_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "sectors/form.hpp"

namespace ge::sectors {

enum class Plane : uint8_t { floor, ceiling };
enum class Part : uint8_t { upper, lower, middle };

enum class What : uint8_t {
  floor_height,
  ceiling_height,
  floor_picture,
  ceiling_picture,
  light,
  side_picture,
  side_shift,
};

// What changed, and the room or (the last two) the side it is of. The new value is in the form.
struct Change {
  What what = What::floor_height;
  int of = 0;
  friend bool operator==(const Change&, const Change&) = default;
};

struct Changes {
  std::vector<Change> list;
  uint64_t dropped = 0;  // how many were forgotten before list[0]
};

// Each says whether it changed anything.
bool set_height(Form& form, Changes& changes, int room, Plane plane, Fixed height);
bool set_surface_picture(Form& form, Changes& changes, int room, Plane plane, int picture);
bool set_light(Form& form, Changes& changes, int room, int light);
bool set_side_picture(Form& form, Changes& changes, int side, Part part, int picture);
bool set_side_shift(Form& form, Changes& changes, int side, Fixed x, Fixed y);

struct News {
  std::span<const Change> list;  // good until the next change or `forget`
  bool whole = false;            // some were dropped unread: read the whole form
};

// What came after `*cursor`, which moves to the end.
News news_since(const Changes& changes, uint64_t* cursor);
// Drops what came before a cursor.
void forget(Changes* changes, uint64_t before);

}  // namespace ge::sectors
