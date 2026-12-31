// Tests: Return to Castle Wolfenstein's deltas
// (games/shooters_edge/games/rtcw/server/rtcw_delta.hpp). Each release's tables cover its records;
// an entity, the player's state and a command read back bit for bit in both releases, against an
// old record and against nothing; a single player entity that changes exactly a common vector's
// fields names the vector, any other change sends its whole vector; the player's lists, ammo and
// clips travel; a command sends only its release's values; a damaged count leaves the old record.
//
// ge:summary Tests of Return to Castle Wolfenstein's deltas: entity, player, command, both releases
// ge:keywords rtcw delta entity-state player-state usercmd change-vector common-vectors round-trip
// ge:skill net testing
#include <cstdint>
#include <cstring>

#include "check.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_delta.hpp"

namespace {

namespace cn = shooters_edge::net;
using ge::classic::RtcwRelease;
constexpr RtcwRelease kReleases[] = {RtcwRelease::kSingle, RtcwRelease::kMulti};

// A moving soldier: most of an entity's kinds of field set, floats whole and not.
cn::RtcwEntityState soldier() {
  cn::RtcwEntityState e;
  e.number = 37;
  e.type = 1;
  e.flags = 0x41;
  e.pos.kind = 2;
  e.pos.time = 125050;
  e.pos.base[0] = 1808.0f;
  e.pos.base[1] = 1600.5f;
  e.pos.base[2] = -760.0f;
  e.pos.delta[0] = -120.25f;
  e.apos.base[1] = 250.0f;
  e.origin[2] = -5000.0f;  // past the small floats' reach
  e.ground_entity = ge::classic::kRtcwEntityWorld;
  e.model = 300;
  e.client = 5;
  e.events[2] = 77;
  e.legs_anim = 0x3ff;
  e.torso_anim = 513;
  e.density = 1000;
  e.fire_end = 126000;
  e.ai_character = 3;
  e.team = 2;
  e.effect_times[2] = 99;
  e.ai_state = 3;
  e.anim_move = 9;
  return e;
}

cn::RtcwPlayerState runner() {
  cn::RtcwPlayerState p;
  p.command_time = 40000;
  p.move_time = -300;
  p.origin[0] = 512.0f;
  p.origin[1] = -33.375f;
  p.velocity[2] = 270.0f;
  p.lean = -0.5f;
  p.delta_angles[1] = 12000;
  p.ground_entity = ge::classic::kRtcwEntityNone;
  p.events[3] = 12;
  p.weapons[1] = int32_t(0x80000001u);
  p.weapon = 100;
  p.weapon_anim = 0x2ff;
  p.view_height = -16;
  p.maxs[2] = 48.0f;
  p.run_speed_scale = 0.8f;
  p.footstep_count = 3.25f;
  p.class_weapon_time = 99999;
  p.stats[0] = 100;
  p.stats[15] = -2;
  p.persistant[3] = 7;
  p.holdable[1] = 2;
  p.powerups[4] = 123456789;
  p.ammo[2] = 30;
  p.ammo[63] = 4;
  p.ammo_clip[17] = 32;
  p.ammo_clip[48] = -1;
  return p;
}

// What a release sends of the player's state: the other release's own fields are not on its wire.
cn::RtcwPlayerState as_sent(RtcwRelease release, cn::RtcwPlayerState p) {
  if (release == RtcwRelease::kSingle) {
    p.weapon_anim = 0;
    p.class_weapon_time = 0;
  } else {
    p.footstep_count = 0;
  }
  return p;
}

// What a release sends of an entity: the flags and the move animation in its widths.
cn::RtcwEntityState as_sent(RtcwRelease release, cn::RtcwEntityState e) {
  if (release == RtcwRelease::kMulti) e.anim_move &= 15;
  return e;
}

TEST(the_tables_cover_the_records) {
  for (RtcwRelease release : kReleases) {
    CHECK(cn::rtcw_entity_fields(release).size() == 71);
    // Each word of an entity's record but its number is in the table once.
    bool seen[72] = {};
    for (const ge::gen3::Field& f : cn::rtcw_entity_fields(release)) {
      CHECK(f.word >= 1 && f.word < 72 && !seen[f.word]);
      seen[f.word] = true;
    }
  }
  // The releases differ in a few widths, and multiplayer sends its weapon's animation.
  CHECK(cn::rtcw_player_fields(RtcwRelease::kSingle).size() == 76);
  CHECK(cn::rtcw_player_fields(RtcwRelease::kMulti).size() == 77);
  CHECK(cn::rtcw_entity_fields(RtcwRelease::kSingle)[1].bits == 32);
  CHECK(cn::rtcw_entity_fields(RtcwRelease::kMulti)[1].bits == 24);
  CHECK(cn::rtcw_player_fields(RtcwRelease::kMulti)[41].word ==
        offsetof(cn::RtcwPlayerState, weapon_anim) / 4);
  const ge::gen3::ChangeVectors common = cn::rtcw_common_vectors();
  CHECK(common.rows.size() == 320 && common.index_bits == 5 && common.writer_rows == 31);
}

TEST(entities_read_back_in_both_releases) {
  for (RtcwRelease release : kReleases) {
    const cn::RtcwEntityState from = {};
    const cn::RtcwEntityState to = as_sent(release, soldier());
    uint8_t buf[1024] = {};
    ge::gen3::BitWriter w{buf};
    cn::rtcw_write_entity(release, w, from, &to, false);
    ge::gen3::BitReader r{std::span<const uint8_t>(buf, w.size())};
    CHECK(r.read_bits(10) == 37);
    cn::RtcwEntityState got;
    CHECK(cn::rtcw_read_entity(release, r, from, got, 37));
    CHECK(ge::gen3::same_bits(got, to));
    CHECK(!r.damaged);

    // A second frame against the first: a few fields move, one goes back to zero.
    cn::RtcwEntityState next = to;
    next.pos.base[0] += 3.5f;
    next.frame = 12;
    next.events[2] = 0;
    uint8_t buf2[1024] = {};
    ge::gen3::BitWriter w2{buf2};
    cn::rtcw_write_entity(release, w2, to, &next, false);
    ge::gen3::BitReader r2{std::span<const uint8_t>(buf2, w2.size())};
    CHECK(r2.read_bits(10) == 37);
    CHECK(cn::rtcw_read_entity(release, r2, to, got, 37));
    CHECK(ge::gen3::same_bits(got, next));
  }
}

TEST(an_unchanged_entity_is_written_only_when_forced_and_a_null_one_removes) {
  for (RtcwRelease release : kReleases) {
    const cn::RtcwEntityState e = as_sent(release, soldier());
    uint8_t buf[64] = {};
    ge::gen3::BitWriter w{buf};
    cn::rtcw_write_entity(release, w, e, &e, false);
    CHECK(w.bit == 0);
    cn::rtcw_write_entity(release, w, e, &e, true);
    cn::rtcw_write_entity(release, w, e, nullptr, false);
    ge::gen3::BitReader r{std::span<const uint8_t>(buf, w.size())};
    CHECK(r.read_bits(10) == 37);
    cn::RtcwEntityState got;
    CHECK(cn::rtcw_read_entity(release, r, e, got, 37) && ge::gen3::same_bits(got, e));
    CHECK(r.read_bits(10) == 37);
    CHECK(!cn::rtcw_read_entity(release, r, e, got, 37));
    CHECK(got.number == ge::classic::kRtcwEntityNone && got.model == 0);
  }
}

TEST(a_single_player_entity_names_a_common_vector_when_its_change_is_one) {
  // The first common vector names the place's start time alone: a mover restarting its path.
  cn::RtcwEntityState from = soldier();
  cn::RtcwEntityState to = from;
  to.pos.time += 50;
  uint8_t buf[256] = {};
  ge::gen3::BitWriter w{buf};
  cn::rtcw_write_entity(RtcwRelease::kSingle, w, from, &to, false);
  ge::gen3::BitReader r{std::span<const uint8_t>(buf, w.size())};
  CHECK(r.read_bits(10) == 37);
  CHECK(r.read_bits(1) == 0);  // kept
  CHECK(r.read_bits(1) == 1);  // a delta
  CHECK(r.read_bits(1) == 0);  // a common vector
  CHECK(r.read_bits(5) == 0);  // the first
  CHECK(r.read_bits(1) == 1);  // not zero
  CHECK(r.read_bits(32) == to.pos.time);

  // The place's start time and its start: no common vector, so the whole vector goes.
  to.pos.base[2] += 1.0f;
  uint8_t buf2[256] = {};
  ge::gen3::BitWriter w2{buf2};
  cn::rtcw_write_entity(RtcwRelease::kSingle, w2, from, &to, false);
  ge::gen3::BitReader r2{std::span<const uint8_t>(buf2, w2.size())};
  CHECK(r2.read_bits(10) == 37);
  CHECK(r2.read_bits(2) == 2);
  CHECK(r2.read_bits(1) == 1);     // the whole vector
  CHECK(r2.read_bits(8) == 0x88);  // fields 3 and 7
  cn::RtcwEntityState got;
  ge::gen3::BitReader r3{std::span<const uint8_t>(buf2, w2.size())};
  r3.read_bits(10);
  CHECK(cn::rtcw_read_entity(RtcwRelease::kSingle, r3, from, got, 37));
  CHECK(ge::gen3::same_bits(got, to));
}

TEST(the_players_state_reads_back_with_its_lists_in_both_releases) {
  for (RtcwRelease release : kReleases) {
    const cn::RtcwPlayerState to = as_sent(release, runner());
    uint8_t buf[2048] = {};
    ge::gen3::BitWriter w{buf};
    cn::rtcw_write_player(release, w, nullptr, to);
    ge::gen3::BitReader r{std::span<const uint8_t>(buf, w.size())};
    cn::RtcwPlayerState got;
    cn::rtcw_read_player(release, r, nullptr, got);
    CHECK(ge::gen3::same_bits(got, to));
    CHECK(!r.damaged);

    // Against the last frame: only a clip and a stat change.
    cn::RtcwPlayerState next = to;
    next.ammo_clip[17] = 31;
    next.stats[0] = 90;
    next.command_time += 50;
    uint8_t buf2[2048] = {};
    ge::gen3::BitWriter w2{buf2};
    cn::rtcw_write_player(release, w2, &to, next);
    ge::gen3::BitReader r2{std::span<const uint8_t>(buf2, w2.size())};
    got = to;
    cn::rtcw_read_player(release, r2, &got, got);  // read over the old record in place
    CHECK(ge::gen3::same_bits(got, next));
    CHECK(w2.bit < w.bit);
  }
}

TEST(a_command_sends_its_releases_values_keyed) {
  cn::RtcwCommand from;
  from.server_time = 1000;
  cn::RtcwCommand to;
  to.server_time = 1016;
  to.angles[1] = 0xbeef;
  to.forward_move = -127;
  to.buttons = 0x81;
  to.weapon_buttons = 4;
  to.weapon = 3;
  to.holdable = 2;
  to.kick = -5;
  to.client_damage = 0xffff;
  to.class_setup = 1;
  to.identify_client = 17;
  for (RtcwRelease release : kReleases) {
    for (uint32_t key : {0u, 0x5a5a1234u}) {
      uint8_t buf[256] = {};
      ge::gen3::BitWriter w{buf};
      cn::rtcw_write_command(release, w, key, from, to);
      ge::gen3::BitReader r{std::span<const uint8_t>(buf, w.size())};
      cn::RtcwCommand got;
      cn::rtcw_read_command(release, r, key, from, got);
      CHECK(got.server_time == 1016 && got.angles[1] == 0xbeef && got.forward_move == -127);
      CHECK(got.buttons == 0x81 && got.weapon_buttons == 4 && got.weapon == 3);
      CHECK(got.holdable == 2 && got.kick == -5);
      const bool single = release == RtcwRelease::kSingle;
      CHECK(got.client_damage == (single ? 0xffff : 0));
      CHECK(got.class_setup == (single ? 0 : 1) && got.identify_client == (single ? 0 : 17));
    }
  }
  // Only the other release's values changed: nothing but the time goes.
  cn::RtcwCommand mp_only = from;
  mp_only.server_time = 1300;
  mp_only.identify_client = 9;
  uint8_t buf[64] = {};
  ge::gen3::BitWriter w{buf};
  cn::rtcw_write_command(RtcwRelease::kSingle, w, 0, from, mp_only);
  ge::gen3::BitReader r{std::span<const uint8_t>(buf, w.size())};
  CHECK(r.read_bits(1) == 0 && r.read_bits(32) == 1300 && r.read_bits(1) == 0);
}

// Multiplayer cuts a count past its table to the table's size, as the original reader does, so
// the record reads on (here every field unchanged) and nothing is marked damaged.
TEST(a_count_past_the_table_is_cut_to_it) {
  uint8_t buf[16] = {};
  ge::gen3::BitWriter w{buf};
  w.write_bits(0, 1);
  w.write_bits(1, 1);
  w.write_byte(200);  // more fields than the table has
  ge::gen3::BitReader r{std::span<const uint8_t>(buf, sizeof(buf))};
  const cn::RtcwEntityState from = soldier();
  cn::RtcwEntityState got;
  CHECK(cn::rtcw_read_entity(RtcwRelease::kMulti, r, from, got, from.number));
  CHECK(!r.damaged && ge::gen3::same_bits(got, from));

  uint8_t buf2[16] = {};
  ge::gen3::BitWriter w2{buf2};
  w2.write_byte(79);
  ge::gen3::BitReader r2{std::span<const uint8_t>(buf2, sizeof(buf2))};
  const cn::RtcwPlayerState old = runner();
  cn::RtcwPlayerState p;
  cn::rtcw_read_player(RtcwRelease::kMulti, r2, &old, p);
  CHECK(!r2.damaged && ge::gen3::same_bits(p, old));
}

}  // namespace
