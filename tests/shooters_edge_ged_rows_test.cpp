// A server's recording read into every player's samples (client/ged_rows.hpp): a recording made
// by hand for a game whose watcher keeps one number a player (his x, or a dead mark), its
// commands track beside the frames; each player's commands start from his place in the frame
// before, his velocity is taken from his places, attack is read by the header's button name, a
// step past the teleport length starts a segment, a dead player gives none, and a recording
// without the commands track is refused.
//
// ge:summary Tests: a server recording's frames and commands paired into every player's samples
// ge:keywords test ged-rows ged_row_tracks server-record commands-track training-rows watch-place
// ge:skill shooterbots replay testing
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/commands.hpp"
#include "replay/stream.hpp"
#include "server/record.hpp"
#include "shooters_edge/client/ged_rows.hpp"

namespace cl = shooters_edge::client;
namespace rp = ge::replay;
namespace gs = ge::server;
namespace sv = shooters_edge::server;

namespace {

// The made-up game: two slots, each frame's bytes their x as two floats (a negative x: dead).
struct Watch {
  float x[2] = {0, 0};
};

bool apply(void* w, std::span<const uint8_t> bytes, std::string& error) {
  if (bytes.size() != sizeof(float) * 2) {
    error = "a frame of the made-up game is two floats";
    return false;
  }
  std::memcpy(static_cast<Watch*>(w)->x, bytes.data(), sizeof(float) * 2);
  return true;
}

void place(const void* w, int slot, sv::WatchPlace& out) {
  if (slot > 1) return;
  const float x = static_cast<const Watch*>(w)->x[slot];
  out.in = true;
  out.alive = x >= 0;
  out.origin = {x, 0, 24};
  out.yaw = 0;
}

gs::ServerGame made_up_game() {
  gs::ServerGame g;
  g.watch_open = [] { return static_cast<void*>(new Watch()); };
  g.watch_close = [](void* w) { delete static_cast<Watch*>(w); };
  g.watch_keyframe = apply;
  g.watch_frame = apply;
  return g;
}

std::vector<uint8_t> floats(float a, float b) {
  std::vector<uint8_t> v(sizeof(float) * 2);
  std::memcpy(v.data(), &a, sizeof a);
  std::memcpy(v.data() + sizeof a, &b, sizeof b);
  return v;
}

// 40 frames 0.1 s apart: slot 0 runs forward at 320 u/s firing every other frame and jumps 500
// units at frame 20; slot 1 is dead throughout. Both send a command every frame.
std::vector<uint8_t> recording(bool with_commands) {
  rp::StreamHeader h;
  h.game = "made-up";
  h.meta = {{"map", "hall"}, {"frame_us", "100000"}};
  h.tracks = {{gs::kRecordKeyframeTrack, rp::TrackKind::keyframe, rp::TrackCodec::zstd, "state"},
              {gs::kRecordFramesTrack, rp::TrackKind::state, rp::TrackCodec::zstd, "frames"}};
  if (with_commands) {
    rp::CommandLayout layout;
    layout.buttons = "use attack jump";
    rp::commands_meta(layout, h.meta);
    h.tracks.push_back(
        {gs::kRecordCommandsTrack, rp::TrackKind::commands, rp::TrackCodec::zstd, "commands"});
  }
  std::vector<uint8_t> out;
  rp::StreamWriter w;
  rp::stream_begin(w, h, out);
  rp::CommandState cs;
  float x = 0;
  rp::stream_add(w, gs::kRecordKeyframeTrack, 0, floats(x, -1));
  for (int f = 1; f <= 40; ++f) {
    x += f == 20 ? 500 : 32;
    const int64_t ms = int64_t{f} * 100;
    rp::stream_add(w, gs::kRecordFramesTrack, ms, floats(x, -1));
    if (with_commands) {
      std::vector<rp::PlayerCommand> cmds(2);
      cmds[0].player = 0;
      cmds[0].msec = 100;
      cmds[0].move[0] = 400;
      cmds[0].buttons = f % 2 == 0 ? 2u : 0u;  // bit 1: attack
      cmds[1].player = 1;
      cmds[1].msec = 100;
      cmds[1].move[1] = -400;
      std::vector<uint8_t> chunk;
      rp::commands_chunk(cs, cmds, chunk);
      rp::stream_add(w, gs::kRecordCommandsTrack, ms, chunk);
    }
    if (f % 10 == 0) {
      rp::stream_end_block(w, false);
      rp::commands_reset(cs);
    }
  }
  rp::stream_finish(w, {});
  return out;
}

}  // namespace

TEST(every_players_commands_start_from_his_place_in_the_frame_before) {
  const gs::ServerGame game = made_up_game();
  cl::GedRowGame g{&game, place, 2};
  cl::GedRowRead read;
  std::string error;
  const std::vector<uint8_t> file = recording(true);
  CHECK_MSG(cl::ged_row_tracks(file, g, read, error), error.c_str());
  CHECK((read.map) == (std::string("hall")));
  CHECK((read.frames) == (int64_t{40}));
  CHECK((read.commands) == (int64_t{80}));
  // Slot 0 alone: the dead slot gives none.
  CHECK((read.players.size()) == (size_t{1}));
  const cl::GedPlayerTrack& p = read.players.front();
  CHECK((p.slot) == (0));
  // Frame 1's commands have the keyframe's place but no velocity yet; the teleport's frame's
  // commands start a new segment from frame 20's place, which has no velocity either.
  CHECK((p.track.segments) == (2));
  CHECK((p.track.samples.size()) == (size_t{38}));
  CHECK((read.paired) == (int64_t{38}));
  const cl::RowSample& s = p.track.samples[4];  // frame 6's commands, from frame 5's place
  CHECK(std::abs(s.origin.x - 5 * 32.0f) < 1e-3f);
  CHECK(std::abs(s.velocity.x - 320.0f) < 1e-2f);
  CHECK((s.action.forward) == (1));
  CHECK((s.action.side) == (0));
  CHECK(s.action.attack);  // frame 6 is even: attack held
  CHECK(!p.track.samples[5].action.attack);
  CHECK(!s.action.jump);
  CHECK((p.track.samples.back().segment) == (1));
}

TEST(a_recording_without_the_commands_track_is_refused) {
  const gs::ServerGame game = made_up_game();
  cl::GedRowGame g{&game, place, 2};
  cl::GedRowRead read;
  std::string error;
  CHECK(!cl::ged_row_tracks(recording(false), g, read, error));
  CHECK(error.find("sv_demo_inputs") != std::string::npos);
}
