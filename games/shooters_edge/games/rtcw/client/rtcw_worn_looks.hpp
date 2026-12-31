// WHAT ANOTHER GAME'S WEAPON LOOKS AND SOUNDS LIKE IN THIS GAME'S HANDS (classic remix, the
// server's `sv_wear`; rtcw_worn_arms.hpp says what it does): the files that game's own packs hold
// for it, and whose hand moves its view model.
//
//   const RtcwWornLook* look = rtcw_worn_look(worn, weapon);  // null: the weapon is itself
//
// - **Files**: names as that game's packs have them; a sound's with its "sound/" in front. What the
//   packs open lack is left out by whoever reads it, which then shows or sounds the weapon itself.
// - **A view model** is moved by its own game's hand (`hand`; rtcw_worn_hand.hpp).
// - **A line**: the lightning guns' beam stands from the muzzle while they fire (in pieces of a
//   model of that game's, or as a ribbon where it has none), a railgun's shot leaves one that
//   fades.
//
// ge:summary The models, sounds and pictures of another game's weapons, as rows
// ge:keywords rtcw classic-remix sv_wear worn-looks
// ge:keywords rtcwwornlook rtcw_worn_look view-model fire-sound
// ge:keywords missile-model lightning-beam rail-trail weapon-icon
// ge:skill classic shooter
// ge:test tests/rtcw_worn_looks_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/held/worn_hand.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"

namespace shooters_edge::client {

enum class RtcwWornLine : uint8_t { kNone, kBeam, kRail };

// One sound of a weapon's: a '#' in its file is drawn from 1 to `choices`.
struct RtcwWornSample {
  std::string file;
  int32_t choices = 0;
  float after_s = 0;  // so long after what it goes with
};

// What the shared effects make of its missile above quality 0: a nail's streak, or a ball of light
// in the place of its picture. A bolt's and a cannon's ball bring their light; plasma's is the
// game's.
enum class RtcwWornBall : uint8_t { kNone, kNail, kBolt, kCannon, kPlasma, kGreatPlasma };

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
  WornArm
      hand;  // the weapon its own game's hand moves the view model as (client/held/worn_hand.hpp)
  float piece_long = 30;
  RtcwWornLine line = RtcwWornLine::kNone;
  RtcwWornBall ball = RtcwWornBall::kNone;
  bool parts = false;  // its view model is joined from its parts (classic/held_parts.hpp)
  bool glows = false;  // `missile` is a picture that faces the eye
  bool smokes = false;
  bool hums_held = false;
  bool steady = false;            // lit for as long as it is fired, not shot by shot
  float reach = 200;              // its light's, units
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

}  // namespace shooters_edge::client
