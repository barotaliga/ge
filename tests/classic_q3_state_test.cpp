// Tests: Quake III Arena's shared records (games/shooters_edge/games/q3/defs/q3_state.hpp) keep the
// layout a compiled game module's memory and the wire's field tables address them by: each record's
// size, the offset of the first field of every group, the four counted arrays 64 bytes apart, the
// command's four trailing bytes, and a record copied byte for byte reading back the same fields.
//
// ge:summary Test: Quake III Arena's command, trajectory, entity and player records' layout
// ge:keywords test q3 q3-state layout offsets player-state entity-state command trajectory
// ge:skill classic testing
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "check.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"

namespace {

namespace gc = ge::classic;

TEST(the_command_is_six_ints_of_bytes) {
  CHECK(sizeof(gc::Q3Command) == 24);
  CHECK(offsetof(gc::Q3Command, server_time) == 0);
  CHECK(offsetof(gc::Q3Command, angles) == 4);
  CHECK(offsetof(gc::Q3Command, buttons) == 16);
  CHECK(offsetof(gc::Q3Command, weapon) == 20);
  CHECK(offsetof(gc::Q3Command, forward_move) == 21);
  CHECK(offsetof(gc::Q3Command, right_move) == 22);
  CHECK(offsetof(gc::Q3Command, up_move) == 23);
}

TEST(a_trajectory_is_three_ints_and_two_vectors) {
  CHECK(sizeof(gc::Q3Trajectory) == 36);
  CHECK(offsetof(gc::Q3Trajectory, kind) == 0);
  CHECK(offsetof(gc::Q3Trajectory, time) == 4);
  CHECK(offsetof(gc::Q3Trajectory, duration) == 8);
  CHECK(offsetof(gc::Q3Trajectory, base) == 12);
  CHECK(offsetof(gc::Q3Trajectory, delta) == 24);
}

TEST(the_entity_state_has_every_group_at_its_offset) {
  CHECK(sizeof(gc::Q3EntityState) == 208);
  CHECK(offsetof(gc::Q3EntityState, number) == 0);
  CHECK(offsetof(gc::Q3EntityState, pos) == 12);
  CHECK(offsetof(gc::Q3EntityState, apos) == 48);
  CHECK(offsetof(gc::Q3EntityState, time) == 84);
  CHECK(offsetof(gc::Q3EntityState, origin) == 92);
  CHECK(offsetof(gc::Q3EntityState, origin2) == 104);
  CHECK(offsetof(gc::Q3EntityState, angles) == 116);
  CHECK(offsetof(gc::Q3EntityState, angles2) == 128);
  CHECK(offsetof(gc::Q3EntityState, other_entity) == 140);
  CHECK(offsetof(gc::Q3EntityState, ground_entity) == 148);
  CHECK(offsetof(gc::Q3EntityState, constant_light) == 152);
  CHECK(offsetof(gc::Q3EntityState, model) == 160);
  CHECK(offsetof(gc::Q3EntityState, client) == 168);
  CHECK(offsetof(gc::Q3EntityState, solid) == 176);
  CHECK(offsetof(gc::Q3EntityState, event) == 180);
  CHECK(offsetof(gc::Q3EntityState, powerups) == 188);
  CHECK(offsetof(gc::Q3EntityState, weapon) == 192);
  CHECK(offsetof(gc::Q3EntityState, legs_anim) == 196);
  CHECK(offsetof(gc::Q3EntityState, torso_anim) == 200);
  CHECK(offsetof(gc::Q3EntityState, generic1) == 204);
}

TEST(the_player_state_has_every_group_at_its_offset) {
  CHECK(sizeof(gc::Q3PlayerState) == 468);
  CHECK(offsetof(gc::Q3PlayerState, command_time) == 0);
  CHECK(offsetof(gc::Q3PlayerState, move_time) == 16);
  CHECK(offsetof(gc::Q3PlayerState, origin) == 20);
  CHECK(offsetof(gc::Q3PlayerState, velocity) == 32);
  CHECK(offsetof(gc::Q3PlayerState, weapon_time) == 44);
  CHECK(offsetof(gc::Q3PlayerState, gravity) == 48);
  CHECK(offsetof(gc::Q3PlayerState, speed) == 52);
  CHECK(offsetof(gc::Q3PlayerState, delta_angles) == 56);
  CHECK(offsetof(gc::Q3PlayerState, ground_entity) == 68);
  CHECK(offsetof(gc::Q3PlayerState, legs_timer) == 72);
  CHECK(offsetof(gc::Q3PlayerState, movement_dir) == 88);
  CHECK(offsetof(gc::Q3PlayerState, grapple_point) == 92);
  CHECK(offsetof(gc::Q3PlayerState, entity_flags) == 104);
  CHECK(offsetof(gc::Q3PlayerState, event_sequence) == 108);
  CHECK(offsetof(gc::Q3PlayerState, events) == 112);
  CHECK(offsetof(gc::Q3PlayerState, event_parms) == 120);
  CHECK(offsetof(gc::Q3PlayerState, external_event) == 128);
  CHECK(offsetof(gc::Q3PlayerState, client) == 140);
  CHECK(offsetof(gc::Q3PlayerState, weapon) == 144);
  CHECK(offsetof(gc::Q3PlayerState, weapon_state) == 148);
  CHECK(offsetof(gc::Q3PlayerState, view_angles) == 152);
  CHECK(offsetof(gc::Q3PlayerState, view_height) == 164);
  CHECK(offsetof(gc::Q3PlayerState, damage_event) == 168);
  CHECK(offsetof(gc::Q3PlayerState, stats) == 184);
  CHECK(offsetof(gc::Q3PlayerState, persistant) == 248);
  CHECK(offsetof(gc::Q3PlayerState, powerups) == 312);
  CHECK(offsetof(gc::Q3PlayerState, ammo) == 376);
  CHECK(offsetof(gc::Q3PlayerState, generic1) == 440);
  CHECK(offsetof(gc::Q3PlayerState, jumppad_entity) == 448);
  // The four the wire never carries close the record.
  CHECK(offsetof(gc::Q3PlayerState, ping) == 452);
  CHECK(offsetof(gc::Q3PlayerState, move_frame_count) == 456);
  CHECK(offsetof(gc::Q3PlayerState, jumppad_frame) == 460);
  CHECK(offsetof(gc::Q3PlayerState, entity_event_sequence) == 464);
}

TEST(a_record_copied_as_bytes_reads_back) {
  gc::Q3PlayerState a{};
  a.origin[2] = 24.125f;
  a.ammo[gc::kQ3MaxWeapons - 1] = 200;
  a.entity_event_sequence = 7;
  uint8_t bytes[sizeof(gc::Q3PlayerState)];
  std::memcpy(bytes, &a, sizeof a);
  gc::Q3PlayerState b;
  std::memcpy(&b, bytes, sizeof b);
  CHECK(b.origin[2] == 24.125f && b.ammo[15] == 200 && b.entity_event_sequence == 7);
  int32_t word = 0;  // the word at an offset is the field: a wire table reads it so
  std::memcpy(&word, bytes + offsetof(gc::Q3PlayerState, ammo) + 15 * sizeof(int32_t), 4);
  CHECK(word == 200);
}

TEST(the_entity_numbers_fit_ten_bits) {
  CHECK(gc::kQ3MaxEntities == 1024);
  CHECK(gc::kQ3EntityNone == 1023 && gc::kQ3EntityWorld == 1022);
}

}  // namespace
