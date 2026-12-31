// EVERY PLAYER'S KEYS GUESSED OFF A MULTIVIEW RECORDING (docs/goals/M82.md § M82f). A QuakeWorld
// multiview recording (.mvd) shows every player's place, view and weapon frame by frame, but
// none of the commands that moved them; a client recording (.qwd) keeps its one player's
// commands. A KEYS MODEL (a small net, kits/shooterbots/net.hpp) is taught on games recorded both
// ways to name each stretch's keys from what the multiview shows, so every player of every
// multiview recording becomes training rows for the bots' net (demo_rows.hpp).
//
// THE STEPS:
// - `mvd_tracks`: one pass over a multiview recording, every player's frames, a track a player a
//   level. A frame is kept for a player only when the recording updated him in it (his
//   `playerinfo`), so a STRETCH (one frame to his next) is the time his commands ran in.
// - `qwd_truth`: a client recording's own frames (the server's place for him, the sequence its
//   packet acknowledged) and its commands, the first level's.
// - `pair_truth`: the client recording's player found among the tracks (the slot whose places
//   match his exactly, on the server's 1/8 unit grid, at one offset of the two clocks: a
//   multiview frame and a client frame of the same server frame hold the same place), and each
//   stretch of his labelled with the commands that ran in it: the commands between the sequences
//   acknowledged at its two frames (`KeysTruth`), read off his frame of the same snapshot, or
//   else his last frame before.
// - `keys_view`: a stretch's input for the keys model (`kKeysInputs` floats, `kKeysViewVersion`):
//   his motion before, over and after it in his view's frame, the view's turn, whether he stood,
//   the weapon's frames and his ammo, and THE SEARCH: every one of the 18 key choices (forward,
//   back or none; left, right or none; jump or not) run through our move (shooter/pmove.hpp) from
//   the stretch's first frame for its length, and how far each lands from the next frame. The
//   choice landing nearest is the simulation's own guess (`KeysSearch::pick`), the baseline the
//   model is measured against (`se-mvkeys`).
// - `guess_track`: a track's stretches through the keys model, each a row sample (`RowSample`)
//   with its keys, fire, view and arms, and how sure the model is (`RowSample::sure`, the
//   product of the move and jump picks' odds); `rows_of_track` writes rows only for samples at
//   least as sure as the caller asks.
//
// THE KEYS ROWS (what `secli bots keys train` writes and the keys trainer reads,
// kits/shooterbots/train/keys_train.py): the rows file of demo_rows.hpp with the keys view's
// version, `kKeysInputs` inputs and `kKeysHeads` heads: the move keys (9, as the bots' net's
// first head), jump (2), fire held (2), then three heads the trainer only scores by, never
// learns: the search's pick (18: 9 x jump + move), a fire hint (2: the weapon's frame moved or
// its ammo fell within the next two frames) and whether the stretch's truth is sure (2: both its
// frames on the same snapshot as a frame of the client recording, `KeysTruth::exact`).
//
// ge:summary Every player's keys guessed off a multiview recording: tracks, pairing, view, guess
// ge:keywords mvd multiview keys-model key-recovery reverse-training mvd_tracks qwd_truth
// ge:keywords pair_truth keys_view guess_track keys-rows simulation-search usercmd m82f bot-ml
// ge:keywords hidden-keys stretch confidence
// ge:skill shooterbots bots replay
// ge:test tests/shooters_edge_mvd_keys_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "shooter/pmove.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/net_view.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_rows.hpp"

namespace shooters_edge::client {

// One player in one multiview frame that updated him.
struct MvFrame {
  double t = 0;                           // the recording's clock, s
  ge::shooter::Vec3f origin, angles;      // units; degrees (pitch down positive)
  int model_frame = 0, weapon_frame = 0;  // his figure's frame, his weapon's frame
  int weapon = 0;                         // the weapon slot in hand (1..8; 0 not known)
  int ammo = 0;                           // the ammo of the weapon in hand
  bool playing = false;                   // alive, in the game, not paused or the level's end
  ge::shooterbots::NetArms arms;          // what he carries
  ge::shooterbots::NetMatch match;        // the match round him
};

struct MvTrack {
  int slot = -1;
  std::string name, map;
  std::vector<MvFrame> frames;  // in time order
};

// Every player's track of `opened` (a multiview recording as `open_demo` left it), a track a
// player a level. False with the reason and the next step when it is another format or damaged.
bool mvd_tracks(const Demo& opened, std::vector<MvTrack>& out, std::string& error);

// A client recording's own player, its first level: his frames and commands.
struct QwdFrame {
  double t = 0;
  ge::shooter::Vec3f origin;
  int64_t acked = -1;  // the last command sequence the server had run for this frame
  bool playing = false;
};
struct QwdTruth {
  std::string name, map;
  std::vector<QwdFrame> frames;
  std::vector<DemoCmd> cmds;  // in sequence order
};
bool qwd_truth(const Demo& opened, QwdTruth& out, std::string& error);

// The truth of one stretch (a track's frame to its next): the commands that ran in it.
struct KeysTruth {
  bool known = false;
  int forward = 0, side = 0;        // the keys of the command holding the most of its time
  bool jump = false, fire = false;  // any of its commands
  ge::shooter::Vec3f angles;        // the last command's view
  int msec = 0, cmds = 0;           // their time and count
  size_t first = 0;                 // the first one's index in `QwdTruth::cmds`
  bool exact = false;               // both frames read on the same snapshot as his own
};

struct KeysPairing {
  int slot = -1;                   // the track (an index into the tracks) that is his
  double offset = 0;               // the multiview clock less the client recording's, s
  int64_t moving = 0;              // his frames where he moved
  int64_t matched = 0, exact = 0;  // his frames given commands; of them, on the same snapshot
  std::vector<KeysTruth> truth;    // a stretch each of the track's frames (the last none)
};

// The client recording's player found among `tracks` of the same level and his stretches
// labelled. False when no track matches enough of his frames.
bool pair_truth(const std::vector<MvTrack>& tracks, const QwdTruth& qwd, KeysPairing& out,
                double nudge_s = 0);

// THE KEYS VIEW.
inline constexpr uint32_t kKeysViewVersion = 1001;  // a .genet of the keys model; the bots' net's
                                                    // own versions stay below 1000
inline constexpr int kKeysChoices = 18;             // 9 move key sets x jump
inline constexpr int kKeysInputs = 56;
inline constexpr int kKeysHeads = 6;
inline constexpr std::array<int, kKeysHeads> kKeysHeadSizes = {9, 2, 2, kKeysChoices, 2, 2};
inline constexpr int kKeysLearnt = 3;           // the heads the model answers (move, jump, fire)
inline constexpr int kKeysOutputs = 9 + 2 + 2;  // its scores
inline constexpr double kKeysLongestS = 0.12;   // a stretch longer than this is not guessed, s
inline constexpr double kKeysCommandS = 0.013;  // the search's command length (77 a second), s

// A key choice 0..17: jump x 9 + 3 x (forward + 1) + (side + 1).
inline int keys_choice(int forward, int side, bool jump) {
  return (jump ? 9 : 0) + 3 * (forward + 1) + (side + 1);
}

// What the search carries from one stretch to the next.
struct KeysCarry {
  bool have = false;
  ge::shooter::Vec3f velocity;  // the best choice's end velocity (a view input; the search
                                // starts at the stretch before's velocity when there is one)
  bool jump_held = false;
};

// The search over one stretch.
struct KeysSearch {
  std::array<float, kKeysChoices> off{};  // how far each choice lands from the next frame, units
  int pick = 0;                           // the nearest (ties: the first)
  bool ground = false;                    // he stood at the stretch's start
  ge::shooter::MoveState start, end;      // where it started; the pick's end
};

// Whether stretch `i` of `track` (frames i and i + 1, both playing, at most `kKeysLongestS` and
// no teleport apart) can be guessed.
bool keys_stretch_ok(const MvTrack& track, size_t i);
// The keys view of stretch `i` into `out` (`kKeysInputs` floats), its search into `search`;
// `carry` is the stretch before's and becomes this one's.
void keys_view(const ge::shooter::MoveWorld& world, const ge::shooter::MoveSettings& settings,
               const MvTrack& track, size_t i, KeysCarry& carry, KeysSearch& search,
               std::span<float> out);
// The fire hint of stretch `i`: the weapon's frame moved or its ammo fell within two frames on.
bool keys_fire_hint(const MvTrack& track, size_t i);

// A paired track's keys rows (one a stretch with truth; every `every`-th) added to `out`, the
// rows' views `kKeysInputs` wide.
void keys_rows(const ge::shooter::MoveWorld& world, const ge::shooter::MoveSettings& settings,
               const MvTrack& track, const KeysPairing& pairing, int every, RowSet& out);
// The keys rows file's header (demo_rows.hpp's file with the keys view) and `rows` as its rows.
std::vector<uint8_t> keys_rows_header();
void append_keys_rows(const RowSet& rows, std::vector<uint8_t>& file);

// `track` guessed by `net` (a keys model: `kKeysViewVersion`, `kKeysInputs` in, `kKeysOutputs`
// out) into a row track: a sample a stretch, its hands the model's best picks and the view the
// recording's, `sure` the move pick's odds times the jump pick's. Stretches that cannot be
// guessed cut the track's segments. False with the reason when the net is not a keys model.
bool guess_track(const ge::shooter::MoveWorld& world, const ge::shooter::MoveSettings& settings,
                 const ge::shooterbots::Net& net, const MvTrack& track, RowTrack& out,
                 std::string& error);

}  // namespace shooters_edge::client
