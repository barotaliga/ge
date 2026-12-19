// Tests: a relay's stream on our TV wire (games/shooters_edge/q1/net/qw_relay_web.hpp). The records
// a QuakeWorld face releases go onto a broadcast that begins with the level's start: records before
// the first level are left out, the broadcast unpacks to the multiview recording from that level
// on and plays to the end a whole reader of the match reaches; a second level ends the first
// broadcast and begins a new one with that level's records alone.
//
// ge:summary Tests: a relay's released records broadcast a level at a time on our TV wire
// ge:keywords test relay-web qtv broadcast level multiview unpack
// ge:skill net shooter testing
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_v2.hpp"
#include "shooters_edge/client/recording_tv.hpp"
#include "shooters_edge/q1/client/q1_demo_write.hpp"
#include "shooters_edge/q1/net/qw_mv_state.hpp"
#include "shooters_edge/q1/net/qw_relay_web.hpp"

namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;

namespace {

struct Record {
  std::vector<uint8_t> bytes;
  bool level = false;
};

// The match's records, each marked where a level begins (as the face's release marks them).
std::vector<Record> records_of(const std::vector<uint8_t>& bytes) {
  std::vector<Record> out;
  cn::MvState s;
  size_t at = 0;
  while (at < bytes.size()) {
    cn::MvRecord h;
    if (cn::mv_record(std::span<const uint8_t>(bytes).subspan(at), h) != cn::MvSplit::ok) break;
    Record r;
    r.bytes.assign(bytes.begin() + static_cast<std::ptrdiff_t>(at),
                   bytes.begin() + static_cast<std::ptrdiff_t>(at + h.whole));
    const int64_t levels = s.levels;
    cn::mv_apply(s, r.bytes);
    r.level = s.levels != levels;
    out.push_back(std::move(r));
    at += h.whole;
  }
  return out;
}

// Frames a reader plays to the end ("unread" or "broke" when it cannot).
std::string played(const std::vector<uint8_t>& bytes, std::string& error) {
  cl::Demo d;
  if (!cl::open_demo(bytes, d, error)) return "unread";
  for (;;) {
    const cl::DemoRead r = cl::next_frame(d, error);
    if (r == cl::DemoRead::error) return "broke";
    if (r == cl::DemoRead::end) break;
  }
  return std::to_string(d.state.frames) + " frames, map " + d.state.map;
}

}  // namespace

TEST(a_relay_broadcast_begins_at_the_level_and_plays_to_the_end) {
  const std::vector<uint8_t> match = cl::write_multiview_match(cl::highlight_match());
  const std::vector<Record> recs = records_of(match);
  CHECK(recs.size() > 100);
  CHECK(!recs.empty() && recs.front().level);
  cn::RelayWeb r;
  // A record before any level (a stream joined between levels) is left out.
  cn::relay_web_record(r, recs[1].bytes, false);
  CHECK(!r.live);
  CHECK(r.broadcasts == 0);
  int64_t ms = 0;
  for (const Record& x : recs) {
    cn::relay_web_record(r, x.bytes, x.level);
    cl::recording_broadcast_tick(r.cast, ms += 50);
  }
  CHECK(r.live);
  CHECK(r.broadcasts == 1);
  cl::recording_broadcast_end(r.cast);
  std::vector<uint8_t> back;
  std::string error;
  CHECK_MSG(cl::unpack_demo(r.cast.out, back, error), error);
  CHECK(back == match);
  const std::string whole = played(match, error);
  CHECK_MSG(whole != "unread" && whole != "broke", error);
  CHECK(played(back, error) == whole);
}

TEST(a_new_level_ends_the_broadcast_and_begins_the_next) {
  const std::vector<uint8_t> match = cl::write_multiview_match(cl::highlight_match());
  const std::vector<Record> recs = records_of(match);
  cn::RelayWeb r;
  for (const Record& x : recs) cn::relay_web_record(r, x.bytes, x.level);
  const std::vector<uint8_t> first = r.cast.out;
  for (const Record& x : recs) cn::relay_web_record(r, x.bytes, x.level);
  CHECK(r.broadcasts == 2);
  CHECK(r.log.size() == 2);
  cl::recording_broadcast_end(r.cast);
  std::vector<uint8_t> back;
  std::string error;
  CHECK_MSG(cl::unpack_demo(r.cast.out, back, error), error);
  CHECK(back == match);  // the second level's alone
  CHECK(!first.empty());
}
