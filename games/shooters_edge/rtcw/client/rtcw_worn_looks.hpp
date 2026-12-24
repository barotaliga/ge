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

#include "shooters_edge/rtcw/defs/rtcw_worn_arms.hpp"

namespace shooters_edge::client {

enum class RtcwWornLine : uint8_t { kNone, kBeam, kRail };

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
  std::string piece;  // the model a beam is laid of, `piece_long` units each
  int32_t again_ms = 0;
  int32_t rest = 0, first = 0, last = 0;  // the view model's frames; `last` 0: it does not move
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

// The games that can be worn, by what `sv_wear` holds, and each one's looks.
std::span<const std::string_view> rtcw_worn_games();
std::span<const RtcwWornLook> rtcw_worn_looks(std::string_view id);

// What `weapon` of the release's own numbers looks like, or null.
const RtcwWornLook* rtcw_worn_look(const ge::classic::RtcwWorn* worn, int32_t weapon);

// `since_ms` since the last shot, under 0 for none.
int32_t rtcw_worn_view_frame(const RtcwWornLook& look, int32_t now_ms, int32_t since_ms,
                             bool firing);

}  // namespace shooters_edge::client
