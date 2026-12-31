// THE HELD WEAPON PREDICTED, WHAT EVERY GAME'S JOIN SHARES: a game's weapon rules run forward on
// the client over the commands the server has not yet answered (QuakeWorld's in
// net/remote_weapon.hpp, Quake II's in games/q2/net/q2_weapon.hpp), so a shot is drawn and heard
// when the button goes down. The rules are the game's; what is decided here is the same in every
// game:
//
// - THE SHOWN COMMAND (`weapon_shown_command`): the one `cl_predict_weapon_buffer` + 1 before the
// next to
//   make (1: the second newest), never past the newest, never before the second after the last
//   one the server answered. The weapon drawn, its frame and the ammunition are the prediction's
//   at that command; each pass rebuilds them from the server's state, so the server corrects a
//   mistake at its next frame.
// - A SHOT PLAYED ONCE (`weapon_shot_fresh`): a shot is played when the shown command first
//   reaches its command (`played_to`), and one a correction moves is not played twice: one of the
//   same kind within `gap` of game time of the last is the same shot. One a correction moves back
//   onto a command already shown plays then, unless one of its kind was played beside it
//   (`weapon_played_near`).
// - WHICH SOUNDS THE PREDICTION PLAYS (`weapon_sound_plays`, `cl_predict_weapon_sound`): 0 none
// (the
//   server's are heard), 1 every one; above 1 its bits name the weapons left to the server, bit
//   2^n the weapon on key n (QuakeWorld: 2 the axe .. 256 the lightning gun; Quake II: 2 the
//   blaster .. 512 the railgun, 1024 the BFG10K).
// - THE SERVER'S COPIES (`WeaponPlayed`): each sound the prediction played is kept with its kind
//   and the server's frame it is sent with (Quake II: the rules frame; QuakeWorld: the command,
//   which the server runs as it arrives); a server copy of the same kind in or beside one not yet
//   matched is that one, dropped; any other plays as it comes, late, so a shot the prediction
//   missed is never lost.
// - THE HAND FIRED (`weapon_shot_fired`): each predicted shot counts in `DemoState::own_shots`,
//   which the window's hand fires on (client/held/held.cpp).
// - THE FRAME DRAWN only once the server has sent a weapon frame other than 0 (`frames_live`):
//   rules that never animate it leave the hand to play its own shot.
//
// ge:summary The held weapon predicted, the part every game shares: the shown command, a shot
// ge:summary played once, the server's copies matched, the sound mask by weapon key, the hand fired
// ge:keywords weapon-prediction shown-command cl_predict_weapon_buffer cl_predict_weapon_sound
// ge:keywords cl_predict_weapon same-shot played_to own_shots weapon-key sound-mask
// ge:keywords server-copies late-fill
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_weapon_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/client/demos/demo.hpp"

namespace shooters_edge::net {

// The shown command: `next` is the next command to make (not yet made), `answered` the newest the
// server has answered; `buffer` the commands held back (`cl_predict_weapon_buffer`).
inline uint32_t weapon_shown_command(uint32_t answered, uint32_t next, int buffer) {
  uint32_t shown = next - 1 - static_cast<uint32_t>(buffer > 0 ? buffer : 0);
  if (static_cast<int32_t>(shown - (answered + 2)) < 0) shown = next - 1;
  return shown;
}

// Whether the prediction plays a sound of the weapon on key `key` under `cl_predict_weapon_sound`
// `mask` (above).
inline bool weapon_sound_plays(int mask, int key) {
  return mask == 1 || (mask > 1 && (mask & (1 << key)) == 0);
}

// Whether a shot of `kind` at game time `clock` is new: none of that kind within `gap` of the last
// (`last[kind]`, 0 none yet), which it then becomes. `last` holds `kinds` entries.
inline bool weapon_shot_fresh(float* last, int kinds, int kind, float clock, float gap) {
  if (kind < 0 || kind >= kinds) return true;
  float& l = last[kind];
  if (l != 0 && clock < l + gap && clock > l - gap) return false;
  l = clock;
  return true;
}

// The sounds the prediction played, the newest 16: each one's kind and the server frame it is sent
// with, and whether a server copy was matched to it (above).
struct WeaponPlayed {
  int32_t frame[16] = {};
  int16_t kind[16] = {};
  bool matched[16] = {};
  uint32_t n = 0;
};

inline void weapon_played_add(WeaponPlayed& p, int32_t frame, int kind) {
  p.frame[p.n & 15] = frame;
  p.kind[p.n & 15] = static_cast<int16_t>(kind);
  p.matched[p.n++ & 15] = false;
}

// Whether a server copy of `kind` sent with `frame` is one the prediction played (in that frame,
// else one beside it), which is then matched.
inline bool weapon_played_match(WeaponPlayed& p, int32_t frame, int kind) {
  const uint32_t kept = p.n < 16 ? p.n : 16;
  for (const int32_t off : {0, -1, 1})
    for (uint32_t k = 0; k < kept; k++) {
      const uint32_t at = (p.n - 1 - k) & 15;
      if (!p.matched[at] && p.kind[at] == kind && p.frame[at] == frame + off) {
        p.matched[at] = true;
        return true;
      }
    }
  return false;
}

// `a` - `b` on frames that wrap (a command count).
inline int32_t weapon_frames_apart(int32_t a, int32_t b) {
  return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

// Whether the prediction played a sound of `kind` within `within` frames of `frame`, matched or
// not: a shot a correction moved is the one played beside it.
inline bool weapon_played_near(const WeaponPlayed& p, int32_t frame, int kind, int32_t within) {
  const uint32_t kept = p.n < 16 ? p.n : 16;
  for (uint32_t k = 0; k < kept; k++) {
    const uint32_t at = (p.n - 1 - k) & 15;
    const int32_t apart = weapon_frames_apart(p.frame[at], frame);
    if (p.kind[at] == kind && apart >= -within && apart <= within) return true;
  }
  return false;
}

// Whether a server copy of `kind` from a frame in [`lo`, `hi`] is one the prediction played (the
// oldest not yet matched), which is then matched. QuakeWorld's copies come with the newest command
// the server has run, so a copy is from one of the commands acknowledged since the last pass.
inline bool weapon_played_match_within(WeaponPlayed& p, int32_t lo, int32_t hi, int kind) {
  const uint32_t kept = p.n < 16 ? p.n : 16;
  for (uint32_t k = kept; k-- > 0;) {
    const uint32_t at = (p.n - 1 - k) & 15;
    if (!p.matched[at] && p.kind[at] == kind && weapon_frames_apart(p.frame[at], lo) >= 0 &&
        weapon_frames_apart(hi, p.frame[at]) >= 0) {
      p.matched[at] = true;
      return true;
    }
  }
  return false;
}

// A predicted shot: the window's hand fires on it, from weapon frame `frame`.
inline void weapon_shot_fired(client::DemoState& d, int frame) {
  d.own_shots++;
  d.own_shot_frame = frame;
}

}  // namespace shooters_edge::net
