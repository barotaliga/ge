// Tests: Quake II's match broadcast (games/shooters_edge/games/q2/net/q2_tv.hpp). Fed a made-up
// recording block by block, the broadcast (given the hub's words for the match) writes exactly the
// bytes `pack_demo` writes for the finished recording; a live broadcast through a TV node
// (engine/tv/node.hpp), held by a delay, is watched by a viewer from the start and one who joins
// half way: each one's stream unpacks to the whole recording byte for byte.
//
// ge:summary Tests: Quake II's broadcast: the same bytes as the file, watched live through TV
// ge:keywords test q2 broadcast tv-node late-viewer replay-v2 round-trip dm2
// ge:skill replay shooter testing
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q2/client/q2_demo.hpp"
#include "shooters_edge/games/q2/net/q2_tv.hpp"
#include "tv/node.hpp"

namespace cl = shooters_edge::client;
namespace tv = ge::tv;

TEST(the_broadcast_writes_the_bytes_the_file_has) {
  const std::vector<uint8_t> rec = cl::q2_fixture(25, 5);
  std::vector<uint8_t> file;
  std::string error;
  cl::DemoPackOptions plain;
  plain.describe = false;  // a finished file's own description is not in the broadcast
  CHECK(cl::pack_demo(rec, file, error, plain));
  // Given the words a hub files the match by (a finished file knows them up front).
  ge::replay::Meta head, last_meta;
  cl::demo_hub_meta(rec, head, last_meta);
  std::erase_if(last_meta, [](const auto& kv) { return kv.first == "duration_ms"; });
  cl::Q2Broadcast b;
  cl::q2_broadcast_begin(b, 30, rec.size(), head);
  std::vector<uint8_t> live;
  for (const std::span<const uint8_t> block : cl::q2_blocks(rec)) {
    cl::q2_broadcast_block(b, block);
    const std::span<const uint8_t> fresh = cl::q2_broadcast_fresh(b);
    live.insert(live.end(), fresh.begin(), fresh.end());
  }
  cl::q2_broadcast_end(b, last_meta);
  const std::span<const uint8_t> last = cl::q2_broadcast_fresh(b);
  live.insert(live.end(), last.begin(), last.end());
  CHECK(live == file);
  std::vector<uint8_t> back;
  CHECK_MSG(cl::unpack_demo(live, back, error) && back == rec, error);
}

TEST(a_live_q2_match_is_watched_through_a_tv_node_from_its_start_and_late) {
  const std::vector<uint8_t> rec = cl::q2_fixture(40, 11);
  const std::vector<std::span<const uint8_t>> blocks = cl::q2_blocks(rec);
  tv::Node node;
  node.config.delay_ms = 2000;
  tv::Watch early, late;
  tv::Watch* watch[2] = {&early, &late};
  const tv::Send send = [&](int link, std::span<const uint8_t> msg) {
    return tv::watch_receive(*watch[link], msg);
  };
  cl::Q2Broadcast b;
  cl::q2_broadcast_begin(b, 0);
  int64_t late_catch_up = -1;
  int64_t now = 0;
  for (size_t i = 0; i <= blocks.size() + 40; i++, now += 100) {
    if (i < blocks.size()) {
      cl::q2_broadcast_block(b, blocks[i]);
    } else if (i == blocks.size()) {
      cl::q2_broadcast_end(b);
      CHECK(tv::tv_feed(node, cl::q2_broadcast_fresh(b), now));
      tv::tv_end(node);
    }
    const std::span<const uint8_t> fresh = cl::q2_broadcast_fresh(b);
    if (!fresh.empty()) CHECK(tv::tv_feed(node, fresh, now));
    if (i == 0) {
      tv::tv_join(node, 0);
      CHECK(tv::tv_receive(node, 0, tv::tv_hello("early", false)));
    }
    if (i == blocks.size() / 2) {
      late_catch_up = tv::tv_catch_up_blocks(node);
      tv::tv_join(node, 1);
      CHECK(tv::tv_receive(node, 1, tv::tv_hello("late", false)));
    }
    tv::tv_update(node, now, send);
  }
  CHECK(early.ended && late.ended);
  CHECK(late_catch_up > 10);  // the match from its start, not from a later keyframe
  std::string error;
  for (const tv::Watch* w : watch) {
    std::vector<uint8_t> back;
    CHECK_MSG(cl::unpack_demo(w->stream, back, error), error);
    CHECK(back == rec);
  }
}

TEST(a_viewer_of_a_node_that_keyframes_levels_starts_at_this_level_and_the_others_read_on) {
  const std::vector<uint8_t> first = cl::q2_fixture(12, 3), second = cl::q2_fixture(12, 4);
  tv::Node node;
  tv::Watch early, late;
  tv::Watch* watch[2] = {&early, &late};
  const tv::Send send = [&](int link, std::span<const uint8_t> msg) {
    return tv::watch_receive(*watch[link], msg);
  };
  cl::Q2Broadcast b;
  b.keyframe_levels = true;
  cl::q2_broadcast_begin(b, 0);
  tv::tv_join(node, 0);
  CHECK(tv::tv_receive(node, 0, tv::tv_hello("early", false)));
  int64_t now = 0;
  const auto play = [&](const std::vector<uint8_t>& level) {
    for (const std::span<const uint8_t> block : cl::q2_blocks(level)) {
      cl::q2_broadcast_block(b, block);
      if (const auto fresh = cl::q2_broadcast_fresh(b); !fresh.empty())
        CHECK(tv::tv_feed(node, fresh, now));
      tv::tv_update(node, now += 100, send);
    }
  };
  play(first);
  play(second);
  tv::tv_join(node, 1);
  CHECK(tv::tv_receive(node, 1, tv::tv_hello("late", false)));
  cl::q2_broadcast_end(b);
  CHECK(tv::tv_feed(node, cl::q2_broadcast_fresh(b), now));
  tv::tv_end(node);
  for (int i = 0; i < 20; i++) tv::tv_update(node, now += 100, send);
  std::string error;
  std::vector<uint8_t> back;
  CHECK_MSG(cl::unpack_demo(late.stream, back, error), error);
  CHECK(back == second);
  std::vector<uint8_t> both(first.begin(), first.end() - 4);  // the end mark is the last's alone
  both.insert(both.end(), second.begin(), second.end());
  CHECK_MSG(cl::unpack_demo(early.stream, back, error), error);
  CHECK(back == both);
}
