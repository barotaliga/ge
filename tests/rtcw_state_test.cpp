// Tests: Return to Castle Wolfenstein's records
// (games/shooters_edge/games/rtcw/defs/rtcw_state.hpp). Every field is a whole 32-bit word, so a
// field table can name it; the entity number's width gives the numbers that end a list and name the
// world; a fresh record is all zeros.
//
// ge:summary Tests of Return to Castle Wolfenstein's records: words, entity numbers, zeros
// ge:keywords rtcw rtcw-state entity-state player-state command words entity-numbers
// ge:skill classic testing
// test-links: ge_classic
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

using namespace ge::classic;

TEST(rtcw_records_are_whole_words) {
  CHECK(sizeof(RtcwTrajectory) == size_t(9) * 4);
  CHECK(sizeof(RtcwEntityState) == size_t(72) * 4);
  CHECK(offsetof(RtcwEntityState, number) == 0);
  CHECK(offsetof(RtcwEntityState, pos) % 4 == 0 &&
        offsetof(RtcwEntityState, anim_move) == size_t(71) * 4);
  CHECK(sizeof(RtcwPlayerState) % 4 == 0);
  CHECK(offsetof(RtcwPlayerState, ammo_clip) + sizeof(int32_t) * kRtcwMaxWeapons ==
        sizeof(RtcwPlayerState));
}

TEST(rtcw_entity_numbers_end_a_list_and_name_the_world) {
  CHECK(kRtcwMaxEntities == 1024);
  CHECK(kRtcwEntityNone == 1023 && kRtcwEntityWorld == 1022);
}

TEST(rtcw_fresh_records_are_zeros) {
  const RtcwPlayerState p;
  const RtcwEntityState e;
  // Every field is a word, so a fresh record's words are its fields.
  int32_t pw[sizeof(RtcwPlayerState) / 4];
  int32_t ew[sizeof(RtcwEntityState) / 4];
  std::memcpy(pw, &p, sizeof(p));
  std::memcpy(ew, &e, sizeof(e));
  bool zero = true;
  for (int32_t w : pw) zero = zero && w == 0;
  for (int32_t w : ew) zero = zero && w == 0;
  CHECK(zero);
  const RtcwCommand c;
  CHECK(c.server_time == 0 && c.client_damage == 0 && c.identify_client == 0);
}
