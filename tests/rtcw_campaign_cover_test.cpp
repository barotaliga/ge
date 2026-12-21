// A character out of its enemy's sight (rtcw_campaign_cover.hpp), in five rooms in a row with a
// wall no shot or look passes: hurt, it hides in the room behind the wall and comes out again; an
// enemy lost behind it is hunted, then waited for in ambush, and fought when it is back.
//
// ge:summary Test: a campaign character takes cover, hunts a lost enemy and lies in ambush
// ge:keywords test rtcw cast take-cover hide hunt ambush attack-spot campaign-frame
// ge:skill shooter testing
#include <string>

#include "check.hpp"
#include "rtcw_campaign_crowd.hpp"

namespace gc = ge::classic;
namespace gn = ge::gen3;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using rtcw_crowd::Crowd;
using A = gc::RtcwCastAttribute;
using F = sv::RtcwCastFunc;

namespace {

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

sv::RtcwCollide walled_level() {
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

void add_room(gn::Aas& map, int32_t room) {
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

gn::Aas rooms() {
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
gn::AasCache sights() {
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

const std::vector<sv::RtcwSpawnPairs> kSentry{
    {{"classname", "worldspawn"}},
    {{"classname", "ai_soldier"}, {"origin", "512 0 0"}, {"ainame", "guard"}},
    {{"classname", "info_player_start"}, {"origin", "1024 0 0"}},
};

// The sentry in room 3, the player in room 5, and the rooms' bot map.
struct Rooms : Crowd {
  Rooms() : Crowd(kSentry, "", {middle(5), 0, 0}, walled_level()) {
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

}  // namespace

TEST(hurt_it_hides_and_comes_out_again) {
  Rooms w;
  w.attribute(A::kAggression) = 0.3F;
  w.attribute(A::kTactical) = 0.9F;
  CHECK_MSG(w.until(F::kBattle, 2000), w.now());
  w.game.clients[1].stats[gc::kRtcwStatHealth] = 10;
  CHECK_MSG(w.until(F::kTakeCover, 6000), w.now());
  CHECK(w.c.covers[1].has_place && w.c.covers[1].place.x == middle(2));
  w.run(50);
  const gc::RtcwCommand& cmd = w.c.cast_commands[1];
  CHECK(cmd.forward_move != 0 || cmd.right_move != 0);
  CHECK(w.c.moods[1].enemy == 0);
  // there it stays, out of sight, a few seconds
  w.place(1, {middle(2), 0, 0});
  w.run(1000);
  CHECK_MSG(w.func() == F::kTakeCover, w.now());
  CHECK(w.c.cast_commands[1].forward_move == 0 && w.c.cast_commands[1].right_move == 0);
  w.game.clients[1].stats[gc::kRtcwStatHealth] = 100;
  bool out = false;
  for (int i = 0; i < 100 && !out; ++i) {
    w.run(50);
    out = w.func() != F::kTakeCover;
  }
  CHECK_MSG(out, w.now());
}

TEST(a_lost_enemy_is_hunted_then_waited_for) {
  Rooms w;
  w.attribute(A::kAggression) = 1;
  w.attribute(A::kTactical) = 0;
  w.run(6000);  // one hunted at all in the level's first 5 seconds counts as just hunted
  CHECK_MSG(w.func() == F::kBattle, w.now());
  w.place(0, {middle(1), 0, 0});  // behind the wall
  CHECK_MSG(w.until(F::kBattleChase, 1000), w.now());
  w.place(1, w.c.minds[1].seen[0].seen_pos);  // where it was last seen
  CHECK_MSG(w.until(F::kHunt, 7000), w.now());
  CHECK(w.c.covers[0].hunted_at > 0);
  w.run(2500);
  CHECK(w.func() == F::kHunt && w.c.minds[1].seen[0].trail_count > 0);
  // at the trail's end, the player slipped past it, it looks round, then waits
  w.run(3000);
  const sv::RtcwSeen& seen = w.c.minds[1].seen[0];
  w.c.covers[1].mark = seen.trail_count - 1;
  w.place(1, seen.trail[static_cast<size_t>(seen.trail_count - 1)] + sh::Vec3f{0, 20, 0});
  w.place(0, {middle(5), 0, 0});
  CHECK_MSG(w.until(F::kAmbush, 6000), w.now());
  // hidden from there is the far side of the wall, and in it the player: it fights again
  CHECK(w.c.covers[1].place.x == middle(3));
  w.run(200);
  CHECK_MSG(w.func() == F::kAmbush, w.now());
  w.place(1, w.c.covers[1].place);
  w.c.drives[1].view = w.c.drives[1].ideal = {};
  CHECK_MSG(w.until(F::kBattle, 3000), w.now());
}

TEST(held_in_its_place_it_has_nowhere_to_hide) {
  Rooms w;
  w.attribute(A::kAggression) = 0.3F;
  w.attribute(A::kTactical) = 0.9F;
  CHECK(w.until(F::kBattle, 2000));
  w.c.holds[1].still_until = w.game.level_time + 60000;
  w.game.clients[1].stats[gc::kRtcwStatHealth] = 10;
  CHECK(!w.until(F::kTakeCover, 4000));
}
