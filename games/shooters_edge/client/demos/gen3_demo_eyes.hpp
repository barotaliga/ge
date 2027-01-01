// A MATCH A SERVER KEPT, PLAYED ONE EYE AT A TIME, for any game on kits/gen3: the replay file
// holds every player's view of the match, the game's reader plays one player's recording, so the
// eye is written out as that recording (gen3/tv_demo.hpp) and read as any other. The file rides
// the demo (`Demo::eyes_source`), and another player's eye is made from it when asked for.
//
// A CHANGE OF EYE keeps the moment. The new eye is read from its start until it stands where the
// old one stood: in the same level (told by the number the server gave it, which only rises), at
// the old eye's server time or the first frame after it. Neither the count of frames nor that of
// levels says it, since a player who came later has fewer of both. A player who is not in the match
// from there on is refused, and the eye stays.
//
// THE HAND-OVER. Writing an eye takes the broadcast's reader, which lives with a game's network
// code, and the demo reader may not reach up to it: that code hands both makers in when it is
// linked (`hand_over`). A program built without it does not open such a file.
//
// A game's traits `E` are one function, `stream(demo)`: the `gen3::ServerStream` its reader keeps
// behind the frame last read, null when the demo is not its own. Its client module's row then
// takes `unwrap`, `follow` and `live_eye` as they stand (Quake III Arena's traits are
// games/q3/client/q3_demo_play.hpp's `Q3EyeTraits`):
//
//   using Q3DemoEyes = Gen3DemoEyes<Q3EyeTraits>;
//   .demo_unwrap = &Q3DemoEyes::unwrap, .demo_follow = &Q3DemoEyes::follow, ...
//   Q3DemoEyes::hand_over(&q3_replay_eye, &q3_live_eye);  // net/, over gen3_live_eye.hpp
//
// ge:summary A server's replay file opened as one player's eye and followed, for a gen3 game
// ge:keywords gen3 demo ged replay-file eye pov follow demo_unwrap demo_follow demo_track
// ge:keywords eyes_source live-eye gen3-demo-eyes hand_over server-id level-number
// ge:skill gen3 replay
// ge:test tests/shooters_edge_q3_demo_convert_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "gen3/oob.hpp"
#include "gen3/server_message.hpp"
#include "gen3/tv_clock.hpp"
#include "replay/keys_trail.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

// `player`'s eye of a replay file as the game's own recording, -1 for the lowest slot in the match.
// 1: `out` is the eye; 0: the bytes are not a match of this game; -1: refused, `error` says why.
using Gen3ReplayEye = int (*)(std::span<const uint8_t> replay, int player,
                              std::vector<uint8_t>& out, std::string& error);
// The same, and the recording's two clocks, so the players' commands in it are timed right.
using Gen3ReplayEyeTimed = int (*)(std::span<const uint8_t> replay, int player,
                                   std::vector<uint8_t>& out,
                                   std::vector<ge::gen3::TvClockStep>& clock, std::string& error);
// A reader of one eye of a broadcast as it grows; null for a stream of another game.
using Gen3LiveEyeMake = std::unique_ptr<LiveEye> (*)(std::span<const uint8_t> stream);

// Where an eye stands: the server's number for the level and its clock there.
struct Gen3EyeAt {
  int32_t level = 0, time_ms = 0;
  bool reaches(const Gen3EyeAt& o) const {
    return level != o.level ? level > o.level : time_ms >= o.time_ms;
  }
};

template <class E>
struct Gen3DemoEyes {
  static inline Gen3ReplayEye make = nullptr;
  static inline Gen3ReplayEyeTimed make_timed = nullptr;
  static inline Gen3LiveEyeMake make_live = nullptr;

  // Returns true, so a file's own constant can do it as the program starts.
  static bool hand_over(Gen3ReplayEye eye, Gen3LiveEyeMake live) {
    make = eye;
    make_live = live;
    return true;
  }

  static bool hand_over(Gen3ReplayEyeTimed eye, Gen3LiveEyeMake live) {
    make_timed = eye;
    make_live = live;
    return true;
  }
  static bool handed() { return make != nullptr || make_timed != nullptr; }
  static int made(std::span<const uint8_t> replay, int player, std::vector<uint8_t>& out,
                  std::vector<ge::gen3::TvClockStep>& clock, std::string& error) {
    return make_timed != nullptr ? make_timed(replay, player, out, clock, error)
                                 : make(replay, player, out, error);
  }

  // The client module's `live_eye`.
  static std::unique_ptr<LiveEye> live_eye(std::span<const uint8_t> stream) {
    return make_live != nullptr ? make_live(stream) : nullptr;
  }

  // The client module's `demo_unwrap`.
  static int unwrap(std::vector<uint8_t>& bytes, Demo& out, std::string& error) {
    if (!handed() || !ge::replay::is_stream(bytes)) return 0;
    std::vector<uint8_t> eye;
    std::vector<ge::gen3::TvClockStep> clock;
    const int got = made(bytes, -1, eye, clock, error);
    if (got <= 0) return got;
    if (out.keys != nullptr) {  // the players' commands, by the clock the demo goes by
      auto keys = std::make_shared<ge::replay::InputTrack>(*out.keys);
      for (ge::replay::TimedCommand& c : keys->commands)
        c.time_ms += ge::gen3::tv_clock_ahead(clock, c.time_ms);
      out.keys = std::move(keys);
    }
    out.eyes_source = std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
    bytes = std::move(eye);
    return 1;
  }

  // Where `d` stands; false before its first frame, or when it is not this game's.
  static bool where(const Demo& d, Gen3EyeAt& at) {
    const auto* const stream = E::stream(d);
    if (stream == nullptr || d.state.frames == 0) return false;
    at.level = ge::gen3::packet_number(ge::gen3::packet_info_value(
        stream->game.strings[size_t(ge::gen3::kCsSystemInfo)], "sv_serverid"));
    at.time_ms = stream->newest.server_time;
    return true;
  }

  // The client module's `demo_follow`: `d` stays as it was when it returns false.
  static bool follow(Demo& d, int slot, std::string& error) {
    if (d.eyes_source == nullptr || !handed()) {
      error = "the demo holds one player's eye only";
      return false;
    }
    // His own recording already: the eyes may be another's he watches, dead or a spectator.
    if (const auto* const own = E::stream(d);
        own != nullptr && d.state.frames > 0 && own->game.client == slot) {
      d.track = slot;
      return true;
    }
    std::vector<uint8_t> eye;
    std::vector<ge::gen3::TvClockStep> clock;
    if (made(*d.eyes_source, slot, eye, clock, error) <= 0) return false;
    Demo next;
    if (!open_demo(std::move(eye), next, error, d.state.module)) return false;
    Gen3EyeAt old, now;
    const bool begun = where(d, old);
    do {
      const DemoRead r = next_frame(next, error);
      if (r == DemoRead::error) return false;
      if (r == DemoRead::end) {
        error = "player " + std::to_string(slot) + " is not in the match from this moment on";
        return false;
      }
    } while (begun && where(next, now) && !now.reaches(old));
    // The level the old eye stood in is the one already loaded, however many starts each eye had.
    if (begun) next.state.levels = d.state.levels + (now.level != old.level ? 1 : 0);
    next.eyes_source = std::move(d.eyes_source);
    next.archive = d.archive;
    next.series = std::move(d.series);
    next.series_at = d.series_at;
    next.layers = std::move(d.layers);
    next.inner_name = std::move(d.inner_name);
    next.truncated = next.truncated || d.truncated;
    next.keys = std::move(d.keys);
    next.replay_v2 = d.replay_v2;
    next.track = slot;
    d = std::move(next);
    return true;
  }
};

}  // namespace shooters_edge::client
