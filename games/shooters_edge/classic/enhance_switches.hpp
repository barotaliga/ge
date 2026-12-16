// EVERY ENHANCEMENT A SWITCH: what classic-enhance adds to Quake, each thing on or off
// on its own, so a player keeps what they like and has the original for the rest. A switch off
// means the classic original, as the pack has it (the pack's picture, its light, its sound, its
// effect sprite).
//
// - **The catalog** (`kSwitches`) is the one list: a switch's id, its group, the words the menu
//   shows, its default, and whether it changes what the pipeline BAKES into the cache (the
//   textures' upscaler) or only what is DRAWN and PLAYED from it.
//   The menu's pages (menu.hpp), the cvars and the tests all read it.
// - **The values** (`Switches`) are one bool a switch, read by whatever draws or plays the thing
//   (the brush renderer, the effects, the sound) through the cvar bound to it.
// - **The cvars** are the ids themselves, each in its category's prefix (`r_decals`,
//   `r_textures_upscale`, `scr_upscale`, `s_upscale`; `bind_switches`), saved with the player's
//   settings, so a config or the console flips one (`r_decals 0`) the same as the menu does.
// - Classic enhance's pipeline turns the bake switches into its options
//   (classicenhance/switches.hpp's `apply_bakes`), so a switch that changes the cache reruns the
//   stage it touches. They live here, beside the look that reads them, so a game on the classic
//   plugin draws by them without linking the pipeline.
//
// ge:summary Every classic-enhance effect a switch: the catalog, the values, the cvars
// ge:keywords classicenhance switches settings toggle cvar r_decals decals flames skies water lava
// ge:keywords muzzle teleports fog bloom reflections sounds models upscaler options menu
// ge:keywords relief parallax bonfires r_bonfires scr_upscale pictures hud-art r_trails r_hits
// ge:keywords trails hits heathaze heat-haze fumes burning r_heathaze r_fumes r_burning
// ge:keywords wade wading r_wade r_missiles monster-attacks r_blood blood gore splatter
// ge:keywords r_respawns respawns item-respawn hologram v_ragdoll ragdolls limp-bodies
// ge:skill classic
// ge:test tests/shooters_edge_classicenhance_switches_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "console/cvar.hpp"

namespace ge::classic {

struct Switches {
  // Textures
  bool textures = true, upscaler = true, relief = true, parallax = true, glow = true,
       pictures = true;
  // Light
  bool rebake = true, flicker = true, shadows = true, ao = true;
  // World
  bool decals = true;
  // Liquids and sky
  bool water = true, lava = true, slime = true, heathaze = true, fumes = true, wade = true,
       teleports = true, teleports_lit = true, skies = true;
  // The only switch off by default: a teleporter showing the other side is no game's own look.
  bool teleports_view = false;
  // Effects
  bool flames = true, bonfires = true, muzzles = true, explosions = true, trails = true,
       hits = true, blood = true, flares = true, bubbles = true, beams = true, warps = true,
       burning = true, monsters = true, respawns = true, shells = true, ragdolls = true;
  // Air
  bool fog = true, fog_areas = true, clouds = true, wind = true;
  // Picture
  bool reflections = true, bloom = true;
  // Models
  bool models = true, smooth = true, weapons = true;
  // Sound
  bool sounds = true, acoustics = true;
};

struct SwitchSpec {
  std::string_view id;     // the cvar's name: r_decals, s_upscale
  std::string_view group;  // the menu's page
  std::string_view text;   // the menu's words
  std::string_view hint;   // on: what it does; off: what the original shows
  bool Switches::*field;
  bool bake;  // changes the cache, not only the drawing
};

extern const SwitchSpec kSwitches[];
extern const size_t kSwitchCount;
std::span<const SwitchSpec> switches();

// The groups in the menu's order.
extern const std::string_view kSwitchGroups[];
extern const size_t kSwitchGroupCount;

// The switch with that id; null when none.
const SwitchSpec* find_switch(std::string_view id);

// A switch's words as its cvar says them (console/words.hpp), from the menu's hint: the help its
// first sentence, the values what 0 leaves and 1 turns on, the default marked.
struct SwitchWords {
  std::string help;
  std::string values;
};
SwitchWords switch_words(const SwitchSpec& s, bool on_by_default);

// Each switch as the cvar its id names (boolean, archived), writing `values` on every change; the
// defaults are the catalog's (a default `Switches`). A second reader of the same switches in
// another layer (a menu over the picture's) passes `Overlap::same`, so both its `values` and the
// first are written (console/cvar.hpp § LAYERS).
void bind_switches(console::Cvars& cvars, Switches* values,
                   console::Overlap overlap = console::Overlap::none);

}  // namespace ge::classic
