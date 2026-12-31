// Tests: Return to Castle Wolfenstein's player written as the entity others see
// (games/shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp): who is shown, the place cut whole,
// the legs' heading as a signed byte, the mounted-gun mark kept on the player too, the dead mark,
// the outside event first, the ring of four, and the two numbers each release holds apart.
//
// ge:summary Tests of Return to Castle Wolfenstein's player state written as an entity
// ge:keywords rtcw rtcw-player-entity entity-state gib-line event-ring mounted-gun
// ge:skill classic testing
// test-links: ge_classic
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "check.hpp"

using namespace ge::classic;

namespace {

RtcwPlayerState alive(int client) {
  RtcwPlayerState ps;
  ps.client = client;
  ps.stats[kRtcwStatHealth] = 100;
  return ps;
}

}  // namespace

TEST(rtcw_player_entity_place_and_view) {
  RtcwPlayerState ps = alive(3);
  ps.origin[0] = 10.75f;
  ps.origin[1] = -4.5f;
  ps.origin[2] = 24.25f;
  ps.view_angles[1] = 91.9f;
  ps.movement_dir = 200;
  ps.weapon = 3;
  ps.ground_entity = kRtcwEntityWorld;
  ps.powerups[0] = 1;
  ps.powerups[5] = 900;
  RtcwMoveKeep keep;
  RtcwEntityState s;
  rtcw_player_to_entity(ps, keep, s, RtcwRelease::kSingle, true);
  CHECK(s.type == kRtcwTypePlayer);
  CHECK(s.number == 3 && s.client == 3);
  CHECK(s.pos.kind == kRtcwTrInterpolate && s.apos.kind == kRtcwTrInterpolate);
  CHECK(s.pos.base[0] == 10 && s.pos.base[1] == -4 && s.pos.base[2] == 24);
  CHECK(s.apos.base[1] == 91);
  CHECK(s.angles2[1] == -56);
  CHECK(s.weapon == 3 && s.ground_entity == kRtcwEntityWorld);
  CHECK(s.powerups == (1 | 1 << 5));
  rtcw_player_to_entity(ps, keep, s, RtcwRelease::kSingle, false);
  CHECK(s.pos.base[0] == 10.75f && s.apos.base[1] == 91.9f);
}

TEST(rtcw_player_entity_shown_or_not) {
  // Each case: the health, the move type, the release, limbo, shown as a player.
  struct Case {
    int32_t health;
    int32_t move_type;
    RtcwRelease release;
    bool limbo;
    bool shown;
  };
  const Case cases[] = {
      {1, kRtcwMoveNormal, RtcwRelease::kSingle, false, true},
      {-39, kRtcwMoveDead, RtcwRelease::kSingle, false, true},
      {-40, kRtcwMoveDead, RtcwRelease::kSingle, false, false},
      {-100, kRtcwMoveDead, RtcwRelease::kMulti, false, true},
      {-175, kRtcwMoveDead, RtcwRelease::kMulti, false, false},
      {100, kRtcwMoveSpectator, RtcwRelease::kMulti, false, false},
      {100, kRtcwMoveIntermission, RtcwRelease::kSingle, false, false},
      {100, kRtcwMoveNormal, RtcwRelease::kMulti, true, false},
  };
  for (const Case& c : cases) {
    RtcwPlayerState ps = alive(1);
    ps.stats[kRtcwStatHealth] = c.health;
    ps.move_type = c.move_type;
    if (c.limbo) ps.move_flags |= kRtcwFlagLimbo;
    RtcwMoveKeep keep;
    RtcwEntityState s;
    rtcw_player_to_entity(ps, keep, s, c.release, true);
    CHECK((s.type == kRtcwTypePlayer) == c.shown);
    CHECK(((s.flags & kRtcwFlagDead) != 0) == (c.health <= 0));
    CHECK((ps.entity_flags & kRtcwFlagDead) == 0);
  }
}

TEST(rtcw_player_entity_mounted_gun) {
  for (RtcwRelease release : {RtcwRelease::kSingle, RtcwRelease::kMulti}) {
    RtcwPlayerState ps = alive(2);
    ps.persistant[rtcw_player_look(release).gun_kept] = 7;
    RtcwMoveKeep keep;
    RtcwEntityState s;
    rtcw_player_to_entity(ps, keep, s, release, true);
    CHECK((ps.entity_flags & kRtcwFlagMountedGun) != 0);
    CHECK((s.flags & kRtcwFlagMountedGun) != 0);
    ps.persistant[rtcw_player_look(release).gun_kept] = 0;
    rtcw_player_to_entity(ps, keep, s, release, true);
    CHECK((ps.entity_flags & kRtcwFlagMountedGun) == 0 && (s.flags & kRtcwFlagMountedGun) == 0);
  }
}

TEST(rtcw_player_entity_events) {
  RtcwPlayerState ps = alive(0);
  RtcwMoveKeep keep;
  RtcwEntityState s;
  // Six events made at once: the slot skips the two that fell out of the ring.
  for (int32_t e = 1; e <= 6; ++e) {
    ps.events[ps.event_sequence & 3] = e;
    ps.event_parms[ps.event_sequence & 3] = e * 10;
    ++ps.event_sequence;
  }
  rtcw_player_to_entity(ps, keep, s, RtcwRelease::kSingle, true);
  CHECK(s.event == (3 | 2 << 8) && s.event_parm == 30);
  CHECK(keep.entity_event_sequence == 3);
  // The ring takes all six in order, so it holds the last four.
  CHECK(s.event_sequence == 6 && keep.old_event_sequence == 6);
  CHECK(s.events[0] == 5 && s.events[1] == 6 && s.events[2] == 3 && s.events[3] == 4);
  CHECK(s.event_parms[1] == 60);
  // The next call shows the next one; the ring has nothing new.
  rtcw_player_to_entity(ps, keep, s, RtcwRelease::kSingle, true);
  CHECK(s.event == (4 | 3 << 8) && s.event_sequence == 6);
  // An outside event wins and holds the player's own back.
  keep.external_event = 77;
  keep.external_event_parm = 5;
  rtcw_player_to_entity(ps, keep, s, RtcwRelease::kSingle, true);
  CHECK(s.event == 77 && s.event_parm == 5 && keep.entity_event_sequence == 4);
}
