// A TV that has not started (engine/tv/node.hpp's `starts`, starts.hpp's words): a viewer who joins
// before the first block is told how long is left and counts it down, a relay adds its own delay,
// an older viewer is never sent the message and an older node takes the newer hello.
//
// ge:summary Tests the countdown before a TV's first block: said, counted down, relayed, old wires
// ge:keywords test tv starts-in countdown waiting relay old-viewer
// ge:skill replay testing
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/stream.hpp"
#include "tv/node.hpp"
#include "tv/starts.hpp"

namespace rp = ge::replay;
namespace tv = ge::tv;

namespace {

struct Made {
  std::vector<uint8_t> header, block;
};

Made make_stream() {
  Made m;
  std::vector<uint8_t> file;
  rp::StreamWriter w;
  rp::StreamHeader h;
  h.game = "tv-test";
  h.tracks = {{1, rp::TrackKind::inputs, rp::TrackCodec::stored, "inputs"}};
  rp::stream_begin(w, h, file);
  m.header = file;
  const std::vector<uint8_t> bytes(300, 7);
  rp::stream_add(w, 1, 0, bytes);
  rp::stream_end_block(w, true);
  m.block.assign(file.begin() + static_cast<std::ptrdiff_t>(m.header.size()), file.end());
  return m;
}

// One viewer's end and how many `starts` it was sent.
struct End {
  tv::Watch watch;
  int starts = 0;
  tv::Send send() {
    return [this](int, std::span<const uint8_t> m) {
      if (m[0] == static_cast<uint8_t>(tv::Msg::starts)) starts++;
      CHECK(tv::watch_receive(watch, m));
      return true;
    };
  }
};

void join(tv::Node& n, const std::vector<uint8_t>& hello) {
  tv::tv_join(n, 1);
  CHECK(tv::tv_receive(n, 1, hello));
}

}  // namespace

TEST(a_viewer_before_the_first_block_is_told_and_counts_down) {
  const Made m = make_stream();
  tv::Node n;
  n.config.delay_ms = 45000;
  End e;
  CHECK(tv::starts_text(e.watch, 0).empty());  // a node that said nothing
  join(n, tv::tv_hello("ann", false));
  tv::tv_update(n, 1000, e.send());
  CHECK(tv::starts_text(e.watch, 500000) == "The match has not started yet");
  CHECK(tv::tv_feed(n, m.header, 1500));
  CHECK(tv::tv_feed(n, m.block, 2000));
  tv::tv_update(n, 2000, e.send());
  CHECK(e.watch.have_header && e.watch.blocks == 0);
  // The viewer's clock is its own.
  CHECK(tv::starts_text(e.watch, 500000) == "Starts in 45 seconds");
  CHECK(tv::starts_text(e.watch, 500001) == "Starts in 45 seconds");
  CHECK(tv::starts_text(e.watch, 544000) == "Starts in 1 second");
  CHECK(tv::starts_text(e.watch, 546000) == "Starting");
  tv::tv_update(n, 30000, e.send());
  CHECK(e.starts == 2);  // not known, then the time: the viewer counts the rest itself
  tv::tv_update(n, 47000, e.send());
  CHECK(e.watch.blocks == 1 && tv::starts_text(e.watch, 546001).empty());
}

TEST(a_viewer_after_the_first_block_is_told_nothing) {
  const Made m = make_stream();
  tv::Node n;
  End e;
  CHECK(tv::tv_feed(n, m.header, 0) && tv::tv_feed(n, m.block, 0));
  tv::tv_update(n, 0, e.send());
  join(n, tv::tv_hello("bo", false));
  tv::tv_update(n, 10, e.send());
  CHECK(e.starts == 0 && e.watch.blocks == 1);
}

TEST(a_relay_adds_its_delay_to_what_its_source_said) {
  tv::Node n;
  n.config.relay = true;
  n.config.delay_ms = 5000;
  n.source_due_ms = 41000;
  End e;
  join(n, tv::tv_hello("cy", false));
  tv::tv_update(n, 1000, e.send());
  CHECK(tv::watch_starts(e.watch, 0).left_ms == 45000);
  // The source's match put off: said again.
  n.source_due_ms = 61000;
  tv::tv_update(n, 1000, e.send());
  CHECK(e.starts == 2 && tv::watch_starts(e.watch, 0).left_ms == 65000);
}

TEST(an_older_viewer_is_never_sent_the_message) {
  tv::Node n;
  End e;
  std::vector<uint8_t> old = tv::tv_hello("dee", false);
  old.pop_back();  // the hello of a viewer that does not know it ends at the name
  join(n, old);
  tv::tv_update(n, 0, e.send());
  CHECK(tv::tv_greeted(n, 1) && e.starts == 0);
}

TEST(a_node_of_recordings_says_nothing_of_a_match) {
  tv::Node n;
  n.shelf.push_back({});
  End e;
  join(n, tv::tv_hello("eve", false));
  tv::tv_update(n, 0, e.send());
  CHECK(e.starts == 0);
}

TEST(a_long_wait_is_minutes_and_seconds) {
  CHECK(tv::starts_text(tv::StartWait{true, 119000}) == "Starts in 119 seconds");
  CHECK(tv::starts_text(tv::StartWait{true, 125000}) == "Starts in 2:05");
}
