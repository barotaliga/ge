// Tests: what a Return to Castle Wolfenstein client is sent (games/rtcw/server/rtcw_pick.hpp).
// The eye and its lean, the flags read off the server's entities, stand-ins named by the
// other-entity number, camera mode from the player's entity, and entities sent unseen only to the
// campaign's client on this machine, over a small written map.
//
// ge:summary Test: a Return to Castle Wolfenstein client's pick: eye, lean, flags, stand-ins,
// ge:summary camera mode and unseen sends
// ge:keywords test rtcw rtcw-pick snapshot-entities lean stand-in camera sent-unseen
// ge:skill net testing
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "gen3/pick.hpp"
#include "gen3/sight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_pick.hpp"

namespace {

namespace br = ge::bsp;
namespace g3 = ge::gen3;
namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;
using Numbers = std::vector<int32_t>;

// One closed room 512 square; entities placed in it are seen, an entity given no place is not.
struct Room {
  br::Map map;
  g3::Sight sight;
  std::vector<sv::RtcwEnt> ents;
  std::vector<g3::SightReach> reach;
  gc::RtcwPlayerState ps;

  Room() : ents(64), reach(64) {
    br::BrushWorld world;
    world.models.resize(1);
    const float floor_lo[3] = {-256, -256, -16}, floor_hi[3] = {256, 256, 0};
    const float roof_lo[3] = {-256, -256, 256}, roof_hi[3] = {256, 256, 272};
    world.models[0].push_back(br::box_brush(floor_lo, floor_hi));
    world.models[0].push_back(br::box_brush(roof_lo, roof_hi));
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
    g3::sight_start(sight, &map);
    for (size_t i = 0; i < ents.size(); ++i) ents[i].s.number = int32_t(i);
    ps.origin[2] = 24;
    ps.view_height = 40;
  }

  // An entity linked in the room at `at`.
  sv::RtcwEnt& put(int32_t n, sh::Vec3f at) {
    sv::RtcwEnt& e = ents[size_t(n)];
    e.r.linked = true;
    e.r.origin = at;
    e.r.absmin = {at.x - 8, at.y - 8, at.z - 8};
    e.r.absmax = {at.x + 8, at.y + 8, at.z + 8};
    reach[size_t(n)] = g3::sight_reach(sight, e.r.absmin, e.r.absmax);
    return e;
  }
  // An entity linked but where no eye in the room sees it.
  sv::RtcwEnt& hidden(int32_t n) {
    sv::RtcwEnt& e = ents[size_t(n)];
    e.r.linked = true;
    reach[size_t(n)] = g3::SightReach{};
    return e;
  }

  g3::Picked pick(int32_t self, bool unseen = false, int32_t time = 1000) {
    g3::Picked out;
    uint8_t areas[32] = {};
    sv::RtcwPickView view;
    view.ps = &ps;
    view.self = self;
    view.unseen = unseen;
    view.server_time = time;
    sv::rtcw_pick(sight, ents, reach, view, areas, out);
    return out;
  }
};

TEST(the_eye_is_raised_by_the_view_height_and_shifted_by_the_lean) {
  gc::RtcwPlayerState ps;
  ps.origin[0] = 100, ps.origin[1] = 50, ps.origin[2] = 24;
  ps.view_height = 40;
  const sh::Vec3f straight = sv::rtcw_eye(ps);
  CHECK(straight.x == 100 && straight.y == 50 && straight.z == 64);
  // Leaning 10 to the right while facing +x: the eye moves toward -y and dips a little, since the
  // view is rolled by half the lean.
  ps.lean = 10;
  const sh::Vec3f leaned = sv::rtcw_eye(ps);
  CHECK(leaned.x > 99.99f && leaned.x < 100.01f);
  CHECK(leaned.y > 40.03f && leaned.y < 40.05f);  // 50 - 10 cos 5°
  CHECK(leaned.z > 63.12f && leaned.z < 63.14f);  // 64 - 10 sin 5°
}

TEST(seen_entities_are_sent_but_not_to_whom_their_flags_bar) {
  Room room;
  room.put(1, {0, 0, 24});  // the client's own player
  room.put(2, {64, 0, 24});
  room.put(3, {96, 0, 24}).r.sv_flags = sv::kRtcwSvNoClient;
  sv::RtcwEnt& mine = room.put(4, {128, 0, 24});
  mine.r.sv_flags = sv::kRtcwSvSingleClient;
  mine.r.single_client = 1;
  sv::RtcwEnt& theirs = room.put(5, {160, 0, 24});
  theirs.r.sv_flags = sv::kRtcwSvSingleClient;
  theirs.r.single_client = 7;
  sv::RtcwEnt& not_mine = room.put(6, {192, 0, 24});
  not_mine.r.sv_flags = sv::kRtcwSvNotSingleClient;
  not_mine.r.single_client = 1;
  room.hidden(7).r.sv_flags = sv::kRtcwSvBroadcast;
  room.hidden(8);
  const g3::Picked out = room.pick(1);
  CHECK(out.numbers == (Numbers{2, 4, 7}));
  CHECK(out.unseen.empty());
  CHECK(out.eyes == 1);
}

TEST(a_stand_in_sends_the_entity_its_other_number_names) {
  Room room;
  room.put(1, {0, 0, 24});
  // A stand-in in the room for a master that is linked but seen by no eye.
  room.put(10, {64, 0, 24});
  room.ents[10].r.sv_flags = sv::kRtcwSvVisDummy;
  room.ents[10].s.other_entity = 20;
  room.hidden(20);
  // A stand-in of the many kind: every entity naming it comes, but not one sent to nobody.
  room.put(11, {-64, 0, 24}).r.sv_flags = sv::kRtcwSvVisDummyMultiple;
  room.hidden(21).s.other_entity = 11;
  room.hidden(22).s.other_entity = 11;
  sv::RtcwEnt& barred = room.hidden(23);
  barred.s.other_entity = 11;
  barred.r.sv_flags = sv::kRtcwSvNoClient;
  CHECK(room.pick(1).numbers == (Numbers{20, 21, 22}));
}

TEST(a_player_watching_a_camera_is_sent_only_what_its_portals_show) {
  Room room;
  room.put(1, {0, 0, 24}).s.flags = gc::kRtcwFlagViewingCamera;
  room.put(2, {64, 0, 24});
  CHECK(room.pick(1).numbers.empty());
  // A portal: listed, and everything seen from its far point comes.
  sv::RtcwEnt& portal = room.put(3, {96, 0, 24});
  portal.r.sv_flags = sv::kRtcwSvPortal;
  portal.s.origin2[0] = 128, portal.s.origin2[2] = 64;
  const g3::Picked out = room.pick(1);
  CHECK(out.numbers == (Numbers{2, 3}));
  CHECK(out.eyes == 2);
}

TEST(the_campaigns_own_client_is_sent_unseen_events_and_living_players) {
  Room room;
  room.put(1, {0, 0, 24});
  room.hidden(30).r.event_time = 1000;  // an event this frame
  room.hidden(31).r.event_time = 950;   // an older one
  room.hidden(32).s.type = gc::kRtcwTypePlayer;
  sv::RtcwEnt& dead = room.hidden(33);
  dead.s.type = gc::kRtcwTypePlayer;
  dead.s.flags = gc::kRtcwFlagDead;
  const g3::Picked campaign = room.pick(1, true, 1000);
  CHECK(campaign.numbers == (Numbers{30, 32}));
  CHECK(campaign.unseen == (Numbers{30, 32}));
  const g3::Picked other = room.pick(1, false, 1000);
  CHECK(other.numbers.empty());
}

TEST(the_rules_carry_the_games_flags_and_cap) {
  const g3::PickRules rules = sv::rtcw_pick_rules(false);
  CHECK(rules.flags.to_nobody == 0x1 && rules.flags.stand_in == 0x4);
  CHECK(rules.flags.to_everyone == 0x20 && rules.flags.portal == 0x40);
  CHECK(rules.flags.stand_in_many == 0x400 && rules.flags.to_one == 0x800);
  CHECK(rules.flags.to_all_but_one == 0x2000 && rules.flags.client_mask == 0);
  CHECK(!rules.portal_range && !rules.unseen && rules.cap == 2048);
  CHECK(sv::rtcw_pick_rules(true).unseen);
}

}  // namespace
