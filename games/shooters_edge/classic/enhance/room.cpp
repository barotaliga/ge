// The room for enhanced pictures (room.hpp): what is in it, by path, under one lock.
//
// ge:summary The room for enhanced pictures: what was let in, counted by path
// ge:keywords enhance picture-room budget memory walls skins picture_fits fresh_world_room
// ge:skill classic classicenhance
// ge:test tests/classic_enhance_room_test.cpp
#include "shooters_edge/classic/enhance/room.hpp"

#include <algorithm>
#include <mutex>
#include <set>

namespace ge::classic {

namespace {

struct State {
  std::mutex mutex;
  PictureRoom room;
  RoomUse use;
  std::set<std::string> world, flat, left;
};

State& state() {
  static State s;
  return s;
}

}  // namespace

void set_picture_room(const PictureRoom& room) {
  State& s = state();
  const std::lock_guard lock(s.mutex);
  s.room = room;
  s.use = {};
  s.world.clear();
  s.flat.clear();
  s.left.clear();
}

void fresh_world_room() {
  State& s = state();
  const std::lock_guard lock(s.mutex);
  s.use.walls = s.use.things = 0;
  s.world.clear();
  s.left.clear();
}

bool picture_fits(PictureKind kind, const std::string& path, uint32_t width, uint32_t height,
                  uint32_t times) {
  State& s = state();
  const std::lock_guard lock(s.mutex);
  const bool flat = kind == PictureKind::flat;
  const uint64_t most = flat ? s.room.pictures : s.room.world;
  if (most == 0) return true;
  std::set<std::string>& in = flat ? s.flat : s.world;
  if (in.contains(path)) return true;
  uint64_t w = width, h = height;
  if (!flat && s.room.side > 0)
    for (; std::max(w, h) > s.room.side; w = (w + 1) / 2) h = (h + 1) / 2;
  const uint64_t bytes = w * h * 4 * times;
  // A wall asks only what the other walls have left.
  const uint64_t taken = flat                        ? s.use.flat
                         : kind == PictureKind::wall ? s.use.walls
                                                     : s.use.walls + s.use.things;
  if (taken + bytes > most) {
    s.left.insert(path);
    return false;
  }
  (flat ? s.use.flat : kind == PictureKind::wall ? s.use.walls : s.use.things) += bytes;
  in.insert(path);
  return true;
}

RoomUse picture_room_use() {
  State& s = state();
  const std::lock_guard lock(s.mutex);
  RoomUse use = s.use;
  use.left = s.left.size();
  return use;
}

}  // namespace ge::classic
