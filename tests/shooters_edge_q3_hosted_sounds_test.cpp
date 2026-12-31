// Tests: the sounds a hosted client game starts (games/q3/client/q3_hosted_sounds.hpp): handed over
// by stream once, a stream hosted for a second after it was last drawn, ended by our own HUD, and
// one stream's sounds never reaching another's reader.
//
// ge:summary Tests: a hosted Quake III Arena client game's sounds handed to the stream's reader
// ge:keywords test q3 hosted-sounds mod-sounds cgame-sounds
// ge:skill audio testing
#include <chrono>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/client/q3_hosted_sounds.hpp"

namespace client = shooters_edge::client;

namespace {

// Stand-ins for two streams: only their addresses are compared.
const auto* const kOne = reinterpret_cast<const shooters_edge::net::Q3ServerStream*>(0x1000);
const auto* const kTwo = reinterpret_cast<const shooters_edge::net::Q3ServerStream*>(0x2000);

}  // namespace

TEST(a_hosted_streams_sounds_are_handed_over_once_and_only_to_it) {
  const auto t0 = client::Q3HostedClock::now();
  CHECK(!client::q3_hosted_sounds_on(kOne, t0));
  std::vector<client::Q3HostedSound> heard(2);
  heard[0].name = "sound/weapons/rocket/rocklf1a.wav";
  heard[0].entity = 3;
  heard[1].name = "sound/feedback/impressive.wav";
  heard[1].local = true;
  client::q3_hosted_sounds_give(kOne, heard, t0);
  CHECK(client::q3_hosted_sounds_on(kOne, t0) && !client::q3_hosted_sounds_on(kTwo, t0));
  CHECK(client::q3_hosted_sounds_take(kTwo).empty());
  const std::vector<client::Q3HostedSound> taken = client::q3_hosted_sounds_take(kOne);
  CHECK(taken.size() == 2 && taken[0].entity == 3 && taken[1].local);
  CHECK(client::q3_hosted_sounds_take(kOne).empty());  // once
  // Still hosted for a second after the last draw; then ours again.
  CHECK(client::q3_hosted_sounds_on(kOne, t0 + std::chrono::milliseconds(900)));
  CHECK(!client::q3_hosted_sounds_on(kOne, t0 + std::chrono::milliseconds(1100)));
  // Our own HUD drawn: ended at once, and what waited is dropped.
  client::q3_hosted_sounds_give(kOne, heard, t0);
  client::q3_hosted_sounds_end(kOne);
  CHECK(!client::q3_hosted_sounds_on(kOne, t0) && client::q3_hosted_sounds_take(kOne).empty());
}

TEST(a_reader_that_stops_reading_leaves_no_pile) {
  const auto t0 = client::Q3HostedClock::now();
  std::vector<client::Q3HostedSound> heard(100);
  for (client::Q3HostedSound& h : heard) h.name = "sound/player/footsteps/step1.wav";
  for (int i = 0; i < 10; ++i) client::q3_hosted_sounds_give(kTwo, heard, t0);
  CHECK(client::q3_hosted_sounds_take(kTwo).size() == 256);
  client::q3_hosted_sounds_end(kTwo);
}
