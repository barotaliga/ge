// Tests: Return to Castle Wolfenstein's recording read (games/shooters_edge/games/rtcw/client/
// rtcw_demo.hpp). A recording written here in each release (a game state past the kit's default
// config strings, then snapshots each against the one before) reads whole with its facts; a lost
// message leaves the snapshots after it unusable until a whole one comes; a file cut inside a
// block reads up to the cut; and what opens as a recording is told from what does not.
//
// ge:summary Tests of Return to Castle Wolfenstein's recording read in both releases
// ge:keywords rtcw demo dm_49 dm_60 recording facts cut lost-message is_rtcw_demo
// ge:skill replay net testing
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;

std::span<const uint8_t> finish(ge::gen3::BitWriter& w, std::vector<uint8_t>& buffer) {
  w.write_byte(ge::gen3::kSvcEnd);
  return {buffer.data(), w.size()};
}

cn::RtcwEntityState crate(int number, float x) {
  cn::RtcwEntityState e;
  e.number = number;
  e.type = 3;
  e.pos.base[0] = x;
  e.model = number % 400 + 1;
  return e;
}

// A recording of `frames` snapshots 50 ms apart on village1, each against the one before; the
// message numbers in `lost` are left out of the file, as a client misses them on the wire.
template <class R>
std::vector<uint8_t> recording(int frames, const std::vector<int>& lost = {}) {
  std::vector<uint8_t> file;
  cn::RtcwGameState<R> game;
  game.strings[ge::gen3::kCsServerInfo] = "\\mapname\\village1\\protocol\\49";
  game.strings[1900] = "past the kit's default count";
  game.client = 0;
  {
    std::vector<uint8_t> buffer(cn::kRtcwWireLimits.message_bytes);
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    cn::rtcw_write_game_state<R>(w, game);
    cl::rtcw_demo_append(file, 1, finish(w, buffer));
  }
  const uint8_t areas[1] = {0xff};
  std::vector<cn::RtcwPlayerState> players(size_t(frames) + 2);
  std::vector<std::vector<cn::RtcwEntityState>> worlds(size_t(frames) + 2);
  for (int f = 0; f < frames; f++) {
    const int sequence = 2 + f;
    cn::RtcwPlayerState& p = players[size_t(sequence)];
    p.command_time = 10000 + f * 50;
    p.origin[0] = float(f);
    p.ammo[2] = 30 - f % 30;
    std::vector<cn::RtcwEntityState>& world = worlds[size_t(sequence)];
    for (int e = 0; e < 1 + f % 4; e++) world.push_back(crate(64 + e, float(f + e)));
    const cn::RtcwSnapshotOut<R> to = {p.command_time, 0, areas, &p, world};
    const int base = sequence - 1;
    const bool delta = f > 0;
    const cn::RtcwSnapshotOut<R> from = {players[size_t(base)].command_time, 0, areas,
                                         &players[size_t(base)], worlds[size_t(base)]};
    std::vector<uint8_t> buffer(cn::kRtcwWireLimits.message_bytes);
    ge::gen3::BitWriter w{buffer};
    w.write_long(0);
    cn::rtcw_write_snapshot<R>(w, to, delta ? &from : nullptr, delta ? 1 : 0, game.baselines);
    const std::span<const uint8_t> message = finish(w, buffer);
    if (std::find(lost.begin(), lost.end(), sequence) == lost.end())
      cl::rtcw_demo_append(file, sequence, message);
  }
  cl::rtcw_demo_end(file);
  return file;
}

template <class R>
void reads_whole() {
  const std::vector<uint8_t> file = recording<R>(40);
  CHECK(cl::is_rtcw_demo(file));
  cl::RtcwDemoFacts facts;
  std::string error;
  CHECK_MSG(cl::rtcw_demo_facts<R>(file, facts, error), error.c_str());
  CHECK(facts.map == "village1" && facts.client == 0);
  CHECK(facts.messages == 41 && facts.game_states == 1);
  CHECK(facts.snapshots == 40 && facts.unusable == 0 && !facts.cut);
  CHECK(facts.first_time == 10000 && facts.last_time == 10000 + 39 * 50);
  CHECK(facts.most_entities == 4);

  // Block by block, the reader's stream holds each snapshot's player and the long config string.
  cl::RtcwDemoReader<R> d;
  d.file = file;
  int snapshots = 0;
  for (;;) {
    const cl::RtcwDemoRead got = cl::rtcw_demo_next(d, error);
    if (got != cl::RtcwDemoRead::message) {
      CHECK_MSG(got == cl::RtcwDemoRead::end, error.c_str());
      break;
    }
    if (d.news.snapshot_valid) {
      CHECK(d.stream.newest.player.origin[0] == float(snapshots));
      snapshots++;
    }
  }
  CHECK(snapshots == 40 && d.marked);
  CHECK(d.stream.game.strings[1900] == "past the kit's default count");
}

template <class R>
void a_lost_message_leaves_the_next_unusable() {
  const std::vector<uint8_t> file = recording<R>(10, {5});
  cl::RtcwDemoFacts facts;
  std::string error;
  CHECK_MSG(cl::rtcw_demo_facts<R>(file, facts, error), error.c_str());
  // Message 5 never came: every later snapshot is against the one before it, so none can be read.
  CHECK(facts.messages == 10 && facts.snapshots == 3 && facts.unusable == 6);
}

template <class R>
void a_cut_file_reads_up_to_the_cut() {
  std::vector<uint8_t> file = recording<R>(10);
  file.resize(file.size() - 20);
  cl::RtcwDemoFacts facts;
  std::string error;
  CHECK_MSG(cl::rtcw_demo_facts<R>(file, facts, error), error.c_str());
  CHECK(facts.cut && facts.snapshots == 9);
}

TEST(a_single_player_recording_reads_whole) { reads_whole<cn::RtcwSpRecords>(); }
TEST(a_multiplayer_recording_reads_whole) { reads_whole<cn::RtcwMpRecords>(); }
TEST(a_lost_message_leaves_the_snapshots_after_it_unusable) {
  a_lost_message_leaves_the_next_unusable<cn::RtcwSpRecords>();
  a_lost_message_leaves_the_next_unusable<cn::RtcwMpRecords>();
}
TEST(a_cut_file_reads_up_to_the_cut) {
  a_cut_file_reads_up_to_the_cut<cn::RtcwSpRecords>();
  a_cut_file_reads_up_to_the_cut<cn::RtcwMpRecords>();
}
TEST(text_is_not_a_recording) {
  const std::string text = "this is not a recording";
  CHECK(!cl::is_rtcw_demo({reinterpret_cast<const uint8_t*>(text.data()), text.size()}));
}

}  // namespace
