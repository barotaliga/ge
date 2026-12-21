// Five rooms in a row along x with a wall between rooms 2 and 3 no shot or look passes, their bot
// map and what its rooms see of each other: a sentry in room 3, the player in room 5.
//
// ge:summary Test fixture: a Return to Castle Wolfenstein campaign character in five walled rooms
// ge:keywords rtcw campaign fixture rooms bot-map route-cache hiding-place
// ge:skill shooter testing
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "rtcw_campaign_crowd.hpp"

namespace rtcw_rooms {

namespace gc = ge::classic;
namespace gn = ge::gen3;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using rtcw_crowd::Crowd;
using A = gc::RtcwCastAttribute;
using F = sv::RtcwCastFunc;

constexpr int32_t kRooms = 5;
constexpr float kHalf = 128, kWall = 2 * kHalf;
constexpr float middle(int32_t area) { return 2 * kHalf * static_cast<float>(area - 1); }
constexpr uint64_t bit(int32_t area) { return uint64_t{1} << area; }

// Lines and thin boxes stop at the wall x = kWall + kHalf, between rooms 2 and 3; bodies pass.
struct Walled {
  static constexpr float kAt = kWall + kHalf;
  static sv::RtcwTrace clear(void*, sh::Vec3f from, sh::Vec3f to, sh::Vec3f, sh::Vec3f maxs,
                             int32_t, sh::Vec3f, sh::Vec3f, int32_t) {
    constexpr float kBody = 10;
    sv::RtcwTrace t{.end = to, .normal = {}};
    if (maxs.x >= kBody || (from.x < kAt) == (to.x < kAt)) return t;
    t.fraction = (kAt - from.x) / (to.x - from.x);
    t.end = from + (to - from) * t.fraction;
    t.entity = gc::kRtcwEntityWorld;
    return t;
  }
};

inline sv::RtcwCollide walled_level() {
  sv::RtcwCollide c = rtcw_crowd::open_level();
  c.sweep = &Walled::clear;
  return c;
}

// The openings between the rooms, both ways, by the room they are walked from.
struct Opening {
  int32_t from, to;
};
constexpr Opening kOpenings[]{{1, 2}, {2, 1}, {2, 3}, {3, 2}, {3, 4}, {4, 3}, {4, 5}, {5, 4}};
constexpr uint16_t kStepThrough = 40;  // hundredths of a second

inline void add_room(gn::Aas& map, int32_t room) {
  const sh::Vec3f centre{middle(room), 0, 0}, half{kHalf, kHalf, kHalf};
  map.areas.push_back({room, 0, 0, centre - half, centre + half, centre});
  gn::AasAreaSettings floor{};
  floor.flags = gn::kAasGrounded;
  floor.presence = gn::kAasPresenceStand;
  floor.cluster = 1;
  floor.cluster_area = room - 1;
  map.settings.push_back(floor);
  // A point past the room's east side is asked of the next one.
  map.planes.push_back({{1, 0, 0}, centre.x + kHalf, 0});
  map.nodes.push_back({room - 1, {room < kRooms ? room + 1 : 0, -room}});
}

inline gn::Aas rooms() {
  gn::Aas map;
  map.version = 8;
  map.areas.emplace_back();
  map.settings.emplace_back();
  map.nodes.emplace_back();
  map.ways.emplace_back();
  for (int32_t room = 1; room <= kRooms; ++room) add_room(map, room);
  for (const Opening& o : kOpenings) {
    gn::AasAreaSettings& s = map.settings[static_cast<size_t>(o.from)];
    if (s.way_count++ == 0) s.first_way = static_cast<int32_t>(map.ways.size());
    const float side = (middle(o.from) + middle(o.to)) / 2, step = o.to > o.from ? 1.0f : -1.0f;
    gn::AasWay way{};
    way.area = o.to;
    way.start = {side - step, 0, 0};
    way.end = {side + step, 0, 0};
    way.kind = static_cast<int32_t>(gn::Travel::walk);
    way.time = kStepThrough;
    map.ways.push_back(way);
  }
  map.clusters = {{}, {kRooms, kRooms, 0, 0}};
  return map;
}

// Rooms on one side of the wall see each other.
inline gn::AasCache sights() {
  gn::AasCache c;
  c.area_count = kRooms + 1;
  c.cluster_count = 2;
  c.sight.resize(kRooms + 1);
  c.floor.resize(kRooms + 1);
  for (int32_t i = 1; i <= kRooms; ++i) {
    c.sight[static_cast<size_t>(i)] = {i <= 2 ? bit(1) | bit(2) : bit(3) | bit(4) | bit(5)};
    c.floor[static_cast<size_t>(i)] = {middle(i), 0, 0};
  }
  return c;
}

inline const std::vector<sv::RtcwSpawnPairs> kSentry{
    {{"classname", "worldspawn"}},
    {{"classname", "ai_soldier"}, {"origin", "512 0 0"}, {"ainame", "guard"}},
    {{"classname", "info_player_start"}, {"origin", "1024 0 0"}},
};

// The sentry in room 3, the player in room 5, and the rooms' bot map.
struct Rooms : Crowd {
  explicit Rooms(const char* script = "")
      : Crowd(kSentry, script, {middle(5), 0, 0}, walled_level()) {
    sv::RtcwBotWorld& w = c.worlds[0];
    w.aas = std::make_unique<gn::Aas>(rooms());
    w.lib = std::make_unique<gn::BotLib>(gn::bot_lib(*w.aas, gn::bot_settings()));
    w.routes = std::make_unique<gn::AasCache>(sights());
  }
  float& attribute(A a) { return c.casts[0].setup.attributes[static_cast<size_t>(a)]; }
  F func() const { return c.thinks[1].func; }
  // Runs up to `ms` until it does `f`.
  bool until(F f, int32_t ms) {
    for (const int32_t end = game.level_time + ms; game.level_time < end && func() != f;) run(50);
    return func() == f;
  }
  std::string now() const { return std::to_string(static_cast<int>(func())); }
};

}  // namespace rtcw_rooms
