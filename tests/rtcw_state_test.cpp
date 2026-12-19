// Tests: Return to Castle Wolfenstein's records (games/shooters_edge/rtcw/defs/rtcw_state.hpp).
// Every field is a whole 32-bit word, so a field table can name it; the entity number's width
// gives the numbers that end a list and name the world; a fresh record is all zeros.
//
// ge:summary Tests of Return to Castle Wolfenstein's records: words, entity numbers, zeros
// ge:keywords rtcw rtcw-state entity-state player-state command words entity-numbers
// ge:skill classic testing
// test-links: ge_classic
#include <cstddef>
#include <cstring>

#include "check.hpp"
#include "shooters_edge/rtcw/defs/rtcw_state.hpp"

using namespace ge::classic;

TEST(rtcw_records_are_whole_words) {
  CHECK(sizeof(RtcwTrajectory) == 9 * 4);
  CHECK(sizeof(RtcwEntityState) == 72 * 4);
  CHECK(offsetof(RtcwEntityState, number) == 0);
  CHECK(offsetof(RtcwEntityState, pos) % 4 == 0 && offsetof(RtcwEntityState, anim_move) == 71 * 4);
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
  const unsigned char zeros[sizeof(RtcwPlayerState)] = {};
  CHECK(std::memcmp(&p, zeros, sizeof(p)) == 0);
  CHECK(std::memcmp(&e, zeros, sizeof(e)) == 0);
  const RtcwCommand c;
  CHECK(c.server_time == 0 && c.client_damage == 0 && c.identify_client == 0);
}
