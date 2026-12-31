// A server's recording read into every player's samples (client/demos/ged_rows.hpp): a recording
// made by hand for a game whose watcher keeps one number a player (his x, or a dead mark), its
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
#include "shooters_edge/client/demos/ged_rows.hpp"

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
std::vector<uint8_t> recording(bool with_commands, bool with_weapons = false) {
  rp::StreamHeader h;
  h.game = "made-up";
  h.meta = {{"map", "hall"}, {"frame_us", "100000"}};
  h.tracks = {{gs::kRecordKeyframeTrack, rp::TrackKind::keyframe, rp::TrackCodec::zstd, "state"},
              {gs::kRecordFramesTrack, rp::TrackKind::state, rp::TrackCodec::zstd, "frames"}};
  if (with_commands) {
    rp::CommandLayout layout;
    layout.buttons = "use attack jump";
    if (with_weapons) layout.weapons = "axe shotgun super_shotgun rail rocket_launcher";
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
      if (with_weapons) {
        // The rocket launcher (5) from frame 4, the shotgun (2) before; it shoots on frames 4k.
        cmds[0].weapon = f >= 4 ? 5u : 2u;
        cmds[0].fired = f % 4 == 0 ? cmds[0].weapon : 0u;
        // Frame 10: the game's own "rail", a weapon no classic slot is.
        if (f == 10) cmds[0].weapon = 4u;
      }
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

// What the made-up recording should read as, side by side with what it did: one line a fact.
static std::string summary(const cl::GedRowRead& read) {
  std::string out = "map " + read.map + ", frames " + std::to_string(read.frames) + ", commands " +
                    std::to_string(read.commands) + ", paired " + std::to_string(read.paired) +
                    ", players " + std::to_string(read.players.size());
  for (const cl::GedPlayerTrack& p : read.players)
    out += "; slot " + std::to_string(p.slot) + ": " + std::to_string(p.track.segments) +
           " segments, " + std::to_string(p.track.samples.size()) + " samples";
  return out;
}

TEST(every_players_commands_start_from_his_place_in_the_frame_before) {
  const gs::ServerGame game = made_up_game();
  cl::GedRowGame g{&game, place, 2};
  cl::GedRowRead read;
  std::string error;
  CHECK_MSG(cl::ged_row_tracks(recording(true), g, read, error), error.c_str());
  // Slot 1 is dead throughout and gives nothing. Frame 1's commands have the keyframe's place but
  // no velocity yet; the teleport's frame's commands start a new segment from frame 20's place,
  // which has no velocity either: 40 frames, 38 samples in 2 segments.
  const std::string want =
      "map hall, frames 40, commands 80, paired 38, players 1; slot 0: 2 segments, 38 samples";
  CHECK_MSG(summary(read) == want, summary(read).c_str());
  if (read.players.empty()) return;
  const cl::RowTrack& track = read.players[0].track;
  // Frame 6's commands, from frame 5's place: 5 steps of 32 units at 320 units/s, the forward
  // key, attack held on even frames only, never a jump; the last sample is in the second segment.
  const cl::RowSample& six = track.samples[4];
  const float off = std::abs(six.origin.x - 160.0f) + std::abs(six.velocity.x - 320.0f) / 100;
  CHECK(off < 1e-3f);
  const ge::shooterbots::NetAction& hands = six.action;
  CHECK(hands.forward == 1 && hands.side == 0 && hands.fire == -1 && !hands.jump);
  CHECK(track.samples[5].action.fire == 0 && track.samples.back().segment == 1);
}

TEST(a_recording_without_the_commands_track_is_refused) {
  const gs::ServerGame game = made_up_game();
  cl::GedRowGame g{&game, place, 2};
  cl::GedRowRead read;
  std::string error;
  CHECK(!cl::ged_row_tracks(recording(false), g, read, error));
  CHECK(error.find("sv_demo_inputs") != std::string::npos);
}

TEST(the_weapon_fired_is_read_by_its_name) {
  const gs::ServerGame game = made_up_game();
  cl::GedRowGame g{&game, place, 2};
  cl::GedRowRead read;
  std::string error;
  CHECK_MSG(cl::ged_row_tracks(recording(true, true), g, read, error), error.c_str());
  if (read.players.empty()) return;
  const std::vector<cl::RowSample>& v = read.players[0].track.samples;
  // Sample k holds frame k + 2's commands: frame 2 attack with the shotgun in hand (slot 2), frame
  // 4 a rocket fired (slot 7), frame 6 attack with the launcher in hand, frame 10 the rail: no
  // slot.
  CHECK(v[0].action.fire == 2);
  CHECK(v[2].action.fire == 7);
  CHECK(v[3].action.fire == 0);
  CHECK(v[4].action.fire == 7);
  CHECK(v[8].action.fire == -1);
}
