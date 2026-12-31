// The numbers Return to Castle Wolfenstein's multiplayer gives the campaign's events, entity types
// and texts (rtcw_numbers.hpp), against numbers each game is known by.
//
// ge:summary Test: Return to Castle Wolfenstein's campaign numbers as multiplayer gives them
// ge:keywords test rtcw event-numbers entity-type config-string renumber
// ge:skill shooter testing
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"

#include "check.hpp"

namespace gc = ge::classic;

TEST(rtcw_events_keep_their_meaning_under_multiplayers_numbers) {
  CHECK(gc::rtcw_mp_event(0) == 0);
  CHECK(gc::rtcw_mp_event(30) == 30);  // a thing picked up
  CHECK(gc::rtcw_mp_event(68) == 67);  // a sound
  CHECK(gc::rtcw_mp_event(70) == 70);  // a round in flesh
  CHECK(gc::rtcw_mp_event(86) == 85);  // who fell to whom
  CHECK(gc::rtcw_mp_event(45) == 0);   // only the campaign's characters
  CHECK(gc::rtcw_mp_event(200) == 0);
}

TEST(rtcw_types_and_texts_keep_their_meaning_under_multiplayers_numbers) {
  CHECK(gc::rtcw_mp_type(2) == 2);    // an item
  CHECK(gc::rtcw_mp_type(12) == 15);  // a breakable
  CHECK(gc::rtcw_mp_type(21) == 0);
  CHECK(gc::rtcw_mp_type(40) == 40);     // told at a place
  CHECK(gc::rtcw_mp_text(27) == 31);     // the items known
  CHECK(gc::rtcw_mp_text(23) == 0);      // the mission's figures
  CHECK(gc::rtcw_mp_text(288) == 320);   // the sounds
  CHECK(gc::rtcw_mp_text(1008) == 992);  // the clipboards' pages
}
