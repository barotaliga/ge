// THE BODIES' ANIMATIONS ON RETURN TO CASTLE WOLFENSTEIN'S SERVER: which figure each client wears,
// that figure's animation table and script (rtcw_anim_table.hpp, rtcw_anim_script.hpp), and what
// each body's conditions are now, so the game can play an event, a change of alert state or a way
// of moving on a client's state (rtcw_anim_play.hpp). A body's clips and timers live in its
// `RtcwPlayerState`; the move counts the timers down.
//
//   game.anims.files = {&packs, read_text};                // before the level starts
//   rtcw_anims_wear(game.anims, slot, "infantryss");       // as a client or character enters
//   move.anim = rtcw_anims_for_move(game.anims);           // every move of the frame
//   const int32_t ms = rtcw_anims_event(game.anims, ps, gc::kRtcwEventPain, false, true);
//
// - **Figures** are read once, from `models/players/<name>/wolfanim.cfg` and `.script`, and shared
//   by every body that wears them. One that is missing or does not read leaves a line in `faults`
//   once, and its bodies play nothing. A body with no figure plays nothing either: every call on
//   it answers as a script with no item would (-1).
// - **An event** answers how long it plays (ms) when the legs took its clip, else -1; the torso
//   alone answers -1 too. Its sound, when its command names one, goes into `sounds` for the game to
//   play and clear.
// - **The move's hook** (`rtcw_anims_for_move`) sends the move's own events, conditions and ways of
//   moving here; it holds a pointer to `anims`, which must outlive the move.
//   The way of moving is the one for the state's `ai_state`, which the game keeps at combat for a
//   player. The distance between footfalls is not worked out: it comes from the figure's posed
//   feet, so footsteps keep the move's own beat.
//
// ge:summary Return to Castle Wolfenstein's bodies' animations on the server: figures, conditions
// ge:keywords rtcw body-anims rtcw_anims_wear rtcw_anims_event rtcw_anims_for_move animation
// ge:keywords wolfanim figure condition animation-event state-change legs-timer server
// ge:skill shooter morph
// ge:test tests/rtcw_body_anims_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"

namespace shooters_edge::server {

namespace gc = ge::classic;

inline constexpr int kRtcwAnimBodies = 64;

// Where the figures' files are read from, text and models alike; `read` false when the game has
// no such file.
struct RtcwAnimFiles {
  void* ctx = nullptr;
  bool (*read)(void* ctx, const std::string& path, std::string& text) = nullptr;
};

struct RtcwFigureAnims {
  std::string name;  // lower case
  bool reads = false;
  gc::RtcwAnimTable table;
  gc::RtcwAnimScript script;
};

// A sound an animation asked for, by its sound script's name.
struct RtcwAnimSound {
  int32_t slot = 0;
  std::string sound;
};

struct RtcwBodyAnims {
  gc::RtcwRelease release = gc::RtcwRelease::kSingle;
  RtcwAnimFiles files;
  std::vector<std::shared_ptr<const RtcwFigureAnims>> figures;
  std::array<std::shared_ptr<const RtcwFigureAnims>, kRtcwAnimBodies> worn{};  // by client slot
  std::array<gc::RtcwAnimNow, kRtcwAnimBodies> now{};
  ge::core::Rng rng = ge::core::make_rng(1);
  std::vector<RtcwAnimSound> sounds;  // the game plays and clears them
  std::vector<std::string> faults;
  std::array<bool, kRtcwAnimBodies> hushed{};  // the sounds of its clips are not heard
};

// The client in `slot` wears `figure` from now on, its conditions cleared; false when the figure
// does not read.
bool rtcw_anims_wear(RtcwBodyAnims& anims, int32_t slot, std::string_view figure);
// The figure a character's skin (`<figure>/<skin>`) names.
std::string_view rtcw_skin_figure(std::string_view skin);

// Whether the body wears a figure that reads.
bool rtcw_anims_reads(const RtcwBodyAnims& anims, int32_t slot);
// Whether the body's script answers `event` at all, whatever its conditions.
bool rtcw_anims_knows(const RtcwBodyAnims& anims, int32_t slot, int32_t event);

// Sets condition `cond` of a body: a condition of bits holds the one bit `value`.
void rtcw_anims_tell(RtcwBodyAnims& anims, int32_t slot, int32_t cond, int32_t value);
// Clears it.
void rtcw_anims_forget(RtcwBodyAnims& anims, int32_t slot, int32_t cond);

// How the body moves as its clients are told it: the campaign's movetype last played, 0 before one
// and in multiplayer, where only a crouch is told, as 1.
int32_t rtcw_anims_movetype(const RtcwBodyAnims& anims, const gc::RtcwPlayerState& ps);

int32_t rtcw_anims_event(RtcwBodyAnims& anims, gc::RtcwPlayerState& ps, int32_t event,
                         bool keep_going, bool force);
// The change of alert state from `from` to `to`.
int32_t rtcw_anims_turn(RtcwBodyAnims& anims, gc::RtcwPlayerState& ps, int32_t from, int32_t to);

// The clip named `clip` played on `part` (an RtcwBodyPart), forced, with its timer set: `ms` as an
// event's answer; false when the body has no such clip.
bool rtcw_anims_clip(RtcwBodyAnims& anims, gc::RtcwPlayerState& ps, std::string_view clip,
                     int8_t part, int32_t& ms);

// How many clips past the one named `clip` its torso's clip is in the figure's table; -1 before it,
// or with no such clip.
int32_t rtcw_anims_clip_past(const RtcwBodyAnims& anims, const gc::RtcwPlayerState& ps,
                             std::string_view clip);

gc::RtcwBodyAnim rtcw_anims_for_move(RtcwBodyAnims& anims);

}  // namespace shooters_edge::server
