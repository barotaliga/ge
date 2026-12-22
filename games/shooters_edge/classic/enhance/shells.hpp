// SPENT CASES (r_shells): what a classic game's guns throw out as they fire, made here because the
// classic packs have none: the cases' kinds and sizes, which of the engine's cases each is drawn as
// (render/casing.hpp), and the sound each makes landing on a surface of each class
// (engine/detail/surfaces.hpp), made from its modes. Which gun throws which, and when, is each
// game's own (the game's table); the cases are the same in every classic game.
//
// - A SHOTGUN SHELL (`Casing::hull`): a red plastic hull on a brass head, 80 mm by 25 mm; it lands
//   with a dull knock and a short ring of its head.
// - A RIFLE'S CASE (`Casing::brass`): brass, 60 mm by 15 mm, ringing bright when it lands on
//   something hard.
// - A HEAVY GUN'S CASE (`Casing::heavy`): brass, 125 mm by 25 mm, ringing lower and longer.
// - A SPIKE'S CASE (`Casing::steel`): a rifle's in steel, ringing higher.
// Each a little larger than life, as the games' own things are, so a case reads at a few metres.
//
// ge:summary Spent cases: their kinds, sizes, the engine's look of each and the landing sounds
// ge:keywords classicenhance shells spent-case casing shotgun-shell brass eject r_shells
// ge:keywords casing_size casing_sound steel-case landing-sound tink
// ge:skill classic classicenhance
// ge:test tests/classic_enhance_shells_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "audio/pcm.hpp"
#include "detail/surfaces.hpp"

namespace ge::classic {

enum class Casing : uint8_t { hull, brass, heavy, steel };
inline constexpr int kCasings = 4;

// A case's length in map units (2.5 cm), its name in a sound's name and the engine's case it is
// drawn as (render/casing.hpp's `casing_look`).
struct CasingSize {
  float length_u = 0;
  std::string_view name, look;
};
CasingSize casing_size(Casing c);

// The sound of a case landing on a surface of class `on`, variant `variant` (any number: the same
// number, the same sound), at kCasingRate.
inline constexpr int kCasingRate = 48000;
inline constexpr int kCasingVariants = 4;
audio::Pcm casing_sound(Casing c, detail::SurfaceClass on, int variant);

// The name a game asks its sounds for one by ("ce/shell/<case>/<class>/<variant>"), and back:
// false for a name that is not one.
std::string casing_sound_name(Casing c, detail::SurfaceClass on, int variant);
bool parse_casing_sound(std::string_view name, Casing* c, detail::SurfaceClass* on, int* variant);

}  // namespace ge::classic
