// WHAT ANOTHER GAME'S WEAPON LOOKS AND SOUNDS LIKE IN THIS GAME'S HANDS (classic remix, the
// server's `sv_wear`; rtcw_worn_arms.hpp says what it does): the files that game's own packs hold
// for it, and how its view model plays a shot.
//
//   const RtcwWornLook* look = rtcw_worn_look(worn, weapon);  // null: the weapon is itself
//   rtcw_worn_view_frame(*look, now_ms, since_ms, firing)     // the view model's frame
//
// - **Files**: names as that game's packs have them; a sound's with its "sound/" in front. What the
//   packs open lack is left out by whoever reads it, which then shows or sounds the weapon itself.
// - **A view model** plays ten frames a second: the rest, then a shot's frames once; a weapon that
//   fires for as long as it is held goes round them.
// - **A hand that raises and lowers its weapon** (Quake II's) has runs of frames for both, and one
//   for the time between shots, resting on some of its frames for a while. The lowering is as long
//   as this game's own, so its run is fitted to it.
// - **A line**: the lightning guns' beam stands from the muzzle while they fire (in pieces of a
//   model of that game's, or as a ribbon where it has none), a railgun's shot leaves one that
//   fades.
//
// ge:summary The models, sounds, pictures and view frames of another game's weapons, as rows
// ge:keywords rtcw classic-remix sv_wear worn-looks
// ge:keywords rtcwwornlook rtcw_worn_look view-model fire-sound
// ge:keywords missile-model lightning-beam rail-trail weapon-icon
// ge:skill classic shooter
// ge:test tests/rtcw_worn_looks_test.cpp
#pragma once

#include "shooters_edge/rtcw/defs/rtcw_built.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/rtcw/defs/rtcw_worn_arms.hpp"

namespace shooters_edge::client {

enum class RtcwWornLine : uint8_t { kNone, kBeam, kRail };

// One sound of a weapon's: a '#' in its file is drawn from 1 to `choices`.
struct RtcwWornSample {
  std::string file;
  int32_t choices = 0;
  float after_s = 0;  // so long after what it goes with
};

struct RtcwWornLook {
  std::string_view arm;  // RtcwWornArm::name
  std::string view;      // at the eye
  std::string held;      // in another's hands; "" where its game keeps no such model
  std::string missile;
  std::string icon;  // a picture, or "<wad>:<lump>"
  std::string fire;
  std::string again;  // a beam's, while it lasts, every `again_ms`
  std::string hum;    // over and over as it fires, or with `hums_held` as it is held
  std::string flight, bounce, blast;
  std::vector<RtcwWornSample> shots;  // what a shot is heard as where that is more than `fire`
  // Where a round, a nail or a bolt ends on a wall: one of these, each as likely; "" is silence.
  std::vector<std::string> walls;
  std::string body;           // what a cut into a body says
  std::string rest_hum;       // held and not fired
  std::string starts, stops;  // as the fire is begun and let go
  std::string empty;          // with nothing left to fire
  std::string piece;          // the model a beam is laid of, `piece_long` units each
  int32_t again_ms = 0;
  int32_t rest = 0, first = 0, last = 0;  // the view model's frames; `last` 0: it does not move
  int32_t up_last = -1;                   // the last frame of its coming up, from 0
  int32_t idle_last = -1;                 // of the run between shots, from `rest`
  int32_t down_last = -1;                 // of its going down, from after `idle_last`
  std::array<int32_t, 4> pauses{};        // the idle run's frames that hold; 0: none
  float piece_long = 30;
  RtcwWornLine line = RtcwWornLine::kNone;
  bool parts = false;  // its view model is joined from its parts (classic/held_parts.hpp)
  bool glows = false;  // `missile` is a picture that faces the eye
  bool smokes = false;
  bool loops = false;
  bool hums_held = false;
  std::array<float, 3> light{};   // its shot's
  std::array<float, 3> shines{};  // its missile's; none at 0
};

// A sound of the worn game's as the client is told to play it, so that it is that game's own file
// where both games have one by the name; "" for none. And back: the file, or "" for any other name.
std::string rtcw_guest_sound(std::string_view file);
std::string_view rtcw_guest_sound_file(std::string_view told);

// The games that can be worn, by what `sv_wear` holds, and each one's looks.
std::span<const std::string_view> rtcw_worn_games();
std::span<const RtcwWornLook> rtcw_worn_looks(std::string_view id);

// What `weapon` of the release's own numbers looks like, or null.
const RtcwWornLook* rtcw_worn_look(const ge::classic::RtcwWorn* worn, int32_t weapon);

// `since_ms` since the last shot, under 0 for none.
int32_t rtcw_worn_view_frame(const RtcwWornLook& look, int32_t now_ms, int32_t since_ms,
                             bool firing);

// The view model in the hand from frame to frame.
struct RtcwWornHand {
  const RtcwWornLook* look = nullptr;
  int32_t raised_ms = -1;  // when it last began to come up; under 0: it was there from the start
  int32_t idle = 0;        // its frame of the idle run
  int32_t idle_ms = 0;     // and since when
};
struct RtcwWornHandNow {
  int32_t now_ms = 0;
  int32_t since_ms = -1;  // the last shot
  bool firing = false;
  bool raising = false, lowering = false;
  int32_t change_from_ms = 0, change_for_ms = 0;  // of either; `for` 0: seen only midway
};
struct RtcwWornFrames {
  int32_t from = 0, to = 0;
  float part = 0;  // how far it is from the one to the other
};
RtcwWornFrames rtcw_worn_hand_frames(const RtcwWornLook& look, const RtcwWornHandNow& now,
                                     RtcwWornHand& hand, ge::core::Rng& dice);

}  // namespace shooters_edge::client
