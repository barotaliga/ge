// A RETURN TO CASTLE WOLFENSTEIN CLIENT'S RECORDING (`.dm_49`, `.dm_60`) CUT TO A STRETCH OF ITS
// TIME (client/demos/demo_trim.hpp), the same for both releases over their records.
//
// THE OPENING is one message: the game state as the client had it then, as a recording started in
// the middle of a match begins. What the server had said since the level began and still holds (the
// board, the side's own, the music, the map's surfaces changed) goes in the first message kept, as
// commands numbered between the game state's and the message's own.
//
// THE SNAPSHOTS are changes from one the client had; one after the start that changes one from
// before it is written from nothing. Every other message is the recording's own bytes.
//
// A scripted camera that was already running at the start is not taken up again: what it shows
// depends on when it began.
//
// ge:summary A Wolfenstein recording cut to a stretch: game state as it stood, first
// ge:summary snapshots whole
// ge:keywords trim cut dm_49 dm_60 rtcw_trim opening gamestate snapshot delta remapshader music
// ge:keywords standing-commands
// ge:skill replay shooter
// ge:test tests/rtcw_trim_test.cpp
#include <array>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>

#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/client/demos/demo_trim.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace shooters_edge::client {

namespace {

namespace g3 = ge::gen3;
using Buffer = std::vector<uint8_t>;

// What a server command is about, when it stands until the next about the same; "" when it was
// only heard then.
std::string_view about(std::string_view line) {
  static constexpr std::array<std::pair<std::string_view, std::string_view>, 7> kStanding = {{
      {"scores", "scores"},
      {"tinfo", "tinfo"},
      {"mu_start", "music"},
      {"mu_play", "music"},
      {"mu_stop", "music"},
      {"mu_fade", "music's loudness"},
      {"snd_fade", "loudness"},
  }};
  const size_t end = line.find(' ');
  const std::string_view word = line.substr(0, end);
  if (word == "remapShader") return line.substr(0, line.find(' ', end + 1));  // each surface's own
  for (const auto& [said, on] : kStanding)
    if (said == word) return on;
  return {};
}

template <class R>
class Cutter {
 public:
  Cutter(const std::vector<uint8_t>& recording, const TrimRange& range)
      : recording_(recording),
        whole_(range.first <= 0),
        from_ms_(int32_t(std::lround(range.clock_s * 1000))),
        to_ms_(int32_t(std::lround(range.end_s * 1000))) {
    d_.file = recording;
  }

  bool run(Buffer& out, std::string& error) {
    out.clear();
    for (;;) {
      const size_t block = d_.at;
      const int32_t before = d_.stream.command_sequence;
      const RtcwDemoRead read = rtcw_demo_next(d_, error);
      if (read == RtcwDemoRead::error) return false;
      if (read == RtcwDemoRead::end) break;
      const bool shown =
          d_.news.snapshot_valid && (d_.stream.newest.flags & g3::kSnapNotActive) == 0;
      const int32_t time = shown ? d_.stream.newest.server_time : 0;
      if (d_.news.game_state) begin_level({recording_.data() + block, d_.at - block});
      const bool starts = first_ < 0 && (whole_ || (shown && time >= from_ms_));
      if (starts) first_ = d_.sequence;
      if (starts && !whole_ && !open(before, out)) {
        error = "what stood then does not fit a message";
        return false;
      }
      if (first_ >= 0 && !(starts && !whole_)) {
        Buffer again;
        if (!whole_ && shown && from_before() && write_whole({}, before, again))
          rtcw_demo_append(out, d_.sequence, again);
        else
          out.insert(out.end(), recording_.begin() + std::ptrdiff_t(block),
                     recording_.begin() + std::ptrdiff_t(d_.at));
      }
      remember();
      if (shown && time >= to_ms_) break;
    }
    rtcw_demo_end(out);
    return true;
  }

 private:
  // A level's first message: nothing said before it stands any more.
  void begin_level(std::span<const uint8_t> block) {
    pieces_.clear();
    standing_.clear();
    if (std::string date; rtcw_demo_began(block, date))
      began_.assign(ge::classic::kRecordedStart).append(date) += '\n';
  }

  bool from_before() const {
    const auto& snap = d_.stream.newest;
    return snap.delta_message > 0 && snap.delta_message < first_;
  }

  // The game state, and the message last read with what stood before it. The texts are as they
  // were before that message: its own commands change them again.
  bool open(int32_t before, Buffer& out) {
    const std::vector<Buffer> said = standing_.blocks(1);
    net::RtcwGameState<R> game = d_.stream.game;
    game.command_sequence = before - int32_t(said.size());
    Buffer state(net::kRtcwWireLimits.message_bytes), first;
    g3::BitWriter w{state};
    w.write_long(d_.stream.command_acknowledged);
    net::rtcw_write_game_state<R>(w, game);
    w.write_byte(g3::kSvcEnd);
    if (w.overflowed || !write_whole(said, before, first)) return false;
    const size_t opening = out.size();
    rtcw_demo_append(out, d_.sequence - 1, {state.data(), w.size()});
    ge::classic::mark_game_state_start(out, opening, began_);
    rtcw_demo_append(out, d_.sequence, first);
    return true;
  }

  // The message last read, its snapshot from nothing, after `said`, which takes the numbers up to
  // `before`. With any, no command the file's reader has already had is sent again.
  bool write_whole(const std::vector<Buffer>& said, int32_t before, Buffer& out) const {
    const net::RtcwServerStream<R>& stream = d_.stream;
    Buffer room(net::kRtcwWireLimits.message_bytes);
    g3::BitWriter w{room};
    w.write_long(stream.command_acknowledged);
    int32_t number = before - int32_t(said.size());
    for (const Buffer& line : said)
      g3::write_server_command(w, ++number, std::string(line.begin(), line.end()));
    for (int32_t c = d_.news.first_sent; c <= d_.news.last_sent; c++)
      if (c > before) g3::write_server_command(w, c, stream.command(c));
    const auto& snap = stream.newest;
    std::vector<net::RtcwEntityState> now;
    now.reserve(size_t(snap.entity_count));
    for (int i = 0; i < snap.entity_count; i++) now.push_back(stream.entity(snap, i));
    net::rtcw_write_snapshot<R>(
        w, {snap.server_time, snap.flags, {snap.areas, snap.area_bytes}, &snap.player, now},
        nullptr, 0, stream.game.baselines);
    w.write_byte(g3::kSvcEnd);
    if (w.overflowed) return false;
    room.resize(w.size());
    out = std::move(room);
    return true;
  }

  // The commands the message brought: a text's change goes into the game state, and what stands
  // is kept.
  void remember() {
    for (int32_t c = d_.news.first_command; c <= d_.news.last_command; c++) {
      std::string line = d_.stream.command(c);
      if (g3::take_string_command(d_.stream.game.strings, pieces_, line) >= 0) continue;
      const std::string_view on = about(line);
      if (!on.empty())
        standing_.say(on, {reinterpret_cast<const uint8_t*>(line.data()), line.size()});
    }
  }

  const std::vector<uint8_t>& recording_;
  bool whole_;  // from the recording's own first message
  int32_t from_ms_, to_ms_;
  RtcwDemoReader<R> d_;
  LastWords standing_;
  std::string pieces_;
  std::string began_;   // the recording's own line about its start
  int32_t first_ = -1;  // the first message kept
};

}  // namespace

bool rtcw_trim(const std::vector<uint8_t>& recording, const TrimRange& range,
               std::vector<uint8_t>& out, std::string& error) {
  if (rtcw_recording_release(recording) == ge::classic::RtcwRelease::kSingle)
    return Cutter<net::RtcwSpRecords>(recording, range).run(out, error);
  return Cutter<net::RtcwMpRecords>(recording, range).run(out, error);
}

}  // namespace shooters_edge::client
