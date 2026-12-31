// THE MEMORY A GAME HAS FOR ENHANCED PICTURES, where there is little of it (a browser's page): the
// cache's readers (cached.hpp) ask here before they hand one over, so room goes to what is drawn
// and not to what lies in the cache. With none set, as in the game's own window, all is handed
// over.
//
//   set_picture_room({.world = 288 << 20, .pictures = 96 << 20, .side = 512});
//   fresh_world_room();   // a world is about to be read (create_world_draw): nothing is in it yet
//
// A WORLD'S WALLS COME FIRST: they fill its room whatever else is in it, and the skins and things
// drawn in it take what they left. The 2D pictures (the bar's, the menus', the letters) have a room
// of their own, for the whole visit: they are read once for all maps. What finds no room stays the
// pack's own.
//
// Counted unpacked, four bytes a texel, a world's picture at no more than `side` (what it is drawn
// at); one that was let in is counted once and goes on being let in.
//
// ge:summary The memory enhanced pictures may take where there is little: walls first, then skins
// ge:keywords enhance picture-room budget memory browser page walls skins cached set_picture_room
// ge:skill classic classicenhance
// ge:test tests/classic_enhance_room_test.cpp
#pragma once

#include <cstdint>
#include <string>

namespace ge::classic {

struct PictureRoom {
  uint64_t world = 0;     // bytes for a world's walls, skins and things (0: no end)
  uint64_t pictures = 0;  // and for the 2D pictures (0: no end)
  uint32_t side = 0;      // the widest a world's picture is drawn (0: as it is)
};
void set_picture_room(const PictureRoom& room);
void fresh_world_room();

enum class PictureKind : uint8_t { wall, thing, flat };
// Whether the picture kept at `path`, width x height, is let in; `times` what it takes of that (a
// wall with its relief: 2). Any thread.
bool picture_fits(PictureKind kind, const std::string& path, uint32_t width, uint32_t height,
                  uint32_t times = 1);

struct RoomUse {
  uint64_t walls = 0, things = 0, flat = 0;  // bytes
  uint64_t left = 0;                         // pictures that found no room since the world was read
};
RoomUse picture_room_use();

}  // namespace ge::classic
