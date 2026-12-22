// A Return to Castle Wolfenstein server's stream written as it is told, and a playback over it:
// what the tests of the playback and of the game's screen stand on.
//
//   Tape<cn::RtcwSpRecords> t(49);
//   t.game.strings[3] = "Village";
//   t.begin();                       // the level told
//   t.tick({"cp \"Found\""});        // a snapshot of `t.now`, 50 ms on, after these words
//   Watch w(std::move(t.file));
//   const cl::RtcwDemoView& v = w.next();
//
// ge:summary A told Return to Castle Wolfenstein level as a recording, and its playback, for tests
// ge:keywords rtcw tape recording fixture playback test-stream
// ge:skill replay testing
// ge:test tests/rtcw_demo_play_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "gen3/server_message.hpp"
#include "shooters_edge/rtcw/client/rtcw_demo.hpp"
#include "shooters_edge/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"

namespace rtcw_tape {

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
namespace g3 = ge::gen3;

struct Moment {
  cn::RtcwPlayerState player;
  std::vector<cn::RtcwEntityState> entities;
};

// A server's stream written as it is told.
template <class R>
class Tape {
 public:
  explicit Tape(int protocol) {
    game.strings[0] = "\\mapname\\village1\\protocol\\" + std::to_string(protocol);
    game.client = 0;
    now.player.view_height = 40;
    now.player.stats[gc::kRtcwStatHealth] = 80;
  }
  cn::RtcwGameState<R> game;
  Moment now;

  void begin() {
    write([&](g3::BitWriter& w) { cn::rtcw_write_game_state<R>(w, game); });
  }
  // One more snapshot, 50 ms on, with what was said since the last.
  void tick(const std::vector<std::string>& said = {}) {
    time_ms += 50;
    now.player.command_time = time_ms;
    told.push_back(now);
    const uint8_t areas[1] = {0xfe};
    write([&](g3::BitWriter& w) {
      for (const std::string& line : said) {
        g3::write_server_command(w, ++commands, line);
      }
      const Moment& m = told.back();
      const cn::RtcwSnapshotOut<R> to = {time_ms, 0, areas, &m.player, m.entities};
      cn::rtcw_write_snapshot<R>(w, to, nullptr, 0, game.baselines);
    });
  }
  std::vector<uint8_t> file;

 private:
  template <class F>
  void write(F&& what) {
    std::vector<uint8_t> buffer(cn::kRtcwWireLimits.message_bytes);
    g3::BitWriter w{buffer};
    w.write_long(0);
    what(w);
    w.write_byte(g3::kSvcEnd);
    cl::rtcw_demo_append(file, ++sequence, {buffer.data(), w.size()});
  }
  std::deque<Moment> told;
  int32_t time_ms = 10000, commands = 0, sequence = 0;
};

struct Watch {
  cl::Demo demo;
  std::string error;
  explicit Watch(std::vector<uint8_t> file) {
    CHECK(cl::rtcw_play_reads(file));
    cl::rtcw_demo_end(file);
    demo.bytes = std::move(file);
    cl::rtcw_play_begin(demo);
  }
  const cl::RtcwDemoView& next() {
    demo.state.started.clear();
    demo.state.prints.clear();
    CHECK_MSG(cl::rtcw_play_next(demo, error) == cl::DemoRead::frame, error);
    const cl::RtcwDemoView* v = cl::rtcw_demo_view(demo.state);
    CHECK(v != nullptr);
    return *v;
  }
};

}  // namespace rtcw_tape
