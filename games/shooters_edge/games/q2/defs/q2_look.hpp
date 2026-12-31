// QUAKE II'S LOOK BITS: what an entity's effect bits and render bits (Quake II protocol's two
// fields) ask of the picture, read once into a `Q2Look` the draw applies.
//
// - SEE-THROUGH: the render bits exactly "translucent" draw it at 0.7; a beam at 0.3; the BFG's
//   effect bit (its ball in flight and its burst) at 0.3. A sprite is solid (its clear texels cut
//   out) unless it is see-through.
// - SPIN: the rotate effect bit turns it about its yaw on the picture's clock, its own angles
//   ignored (an item on the floor).
// - GLOW (render bit 512, every item): its light pulses, gaining 0.1 * sin(7 t) a channel, never
//   under 80 % of the light before the pulse (client/effects/power_shells.hpp's `power_pulse`).
// - THE SHELL: quad damage (an effect bit) is a blue shell, invulnerability a red one, a power
//   shield's hit a green one, god mode all three (white); a shell is a second copy of the model,
//   untextured, its points pushed 4 units out along their normals, a flat colour that ignores the
//   room's light, at 0.3. The copy under it is drawn plain: no glow, no see-through.
// - TRAILS: a rocket's smoke and fire, a grenade's smoke, a blaster's and a hyperblaster's
//   bolt, the BFG's ball (`Q2Look::missile`).
// - FLIES round a corpse (the flies bit); a POWER SCREEN's plate (the screen bit, while it takes
//   a blow): its own model (`kSqPowerScreenModel`, frame 0) at the bearer's place and angles,
//   drawn as a green shell alone.
// - THE DISGUISE (render bit 1 << 18, the mission pack's): a player's figure in its folder's
//   `disguise` skin (`q2_disguised`); a figure without one wears its own.
//
// ge:summary Quake II's effect and render bits read into what the picture draws
// ge:keywords q2 render-fx effects shell quad invulnerability translucent glow pulse rotate
// ge:keywords colour-shell power-shield god-mode see-through items-glow trails
// ge:keywords disguise use-disguise q2_disguised
// ge:skill classic render shooter
// ge:test tests/shooters_edge_q2_look_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ge::classic {

// The effect bits (the entity's `effects`) this client reads.
inline constexpr uint32_t kSqRotate = 1u, kSqGib = 2u, kSqBob = 4u, kSqBlaster = 8u,
                          kSqRocket = 16u, kSqGrenade = 32u, kSqHyperblaster = 64u, kSqBfg = 128u,
                          kSqColourShell = 256u, kSqPowerScreen = 512u, kSqFlies = 16384u,
                          kSqQuad = 32768u, kSqInvulnerable = 65536u, kSqFlag1 = 1u << 18,
                          kSqFlag2 = 1u << 19, kSqIonRipper = 1u << 20, kSqGreenGib = 1u << 21,
                          kSqBlueHyperblaster = 1u << 22, kSqSpinningLights = 1u << 23,
                          kSqPlasma = 1u << 24, kSqTrap = 1u << 25, kSqTracker = 1u << 26,
                          kSqDoubleDamage = 1u << 27, kSqSphereTrans = 1u << 28,
                          kSqTagTrail = 1u << 29, kSqHalfDamage = 1u << 30,
                          kSqTrackerTrail = 1u << 31;
// The render bits (the entity's `renderfx`).
inline constexpr uint32_t kRfMinLight = 1u, kRfFullBright = 8u, kRfTranslucent = 32u,
                          kRfBeam = 128u, kRfGlow = 512u, kRfShellRed = 1024u,
                          kRfShellGreen = 2048u, kRfShellBlue = 4096u, kRfShellDouble = 65536u,
                          kRfShellHalf = 131072u, kRfShellLiteGreen = 1u << 19,
                          kRfIrVisible = 32768u, kRfNoShadow = 8192u, kRfUseDisguise = 1u << 18,
                          kRfCustomSkin = 256u;
// The view's bit for infra-red goggles: an `kRfIrVisible` model drawn red, lit by nothing.
inline constexpr int kQ2RdIrGoggles = 4;

inline constexpr const char* kSqPowerScreenModel = "models/items/armor/effect/tris.md2";
inline constexpr double kSqSpinDegPerS = 500;  // spinning lights' turn
// Seen through infra-red goggles (the view's `kQ2RdIrGoggles`): a model marked `kRfIrVisible`
// is drawn as its skin times pure red, lit by nothing, unless a shell or full light holds it.
bool q2_infra_red(int rdflags, uint32_t render_fx, bool shell, bool full_bright);
// The bob bit's lift at `t` s, units.
double q2_bob_units(double t);

struct Q2Look {
  float alpha = 1;     // the model's (or sprite's) share that shows; 1 solid
  bool turns = false;  // about its yaw on the picture's clock
  // Upside down, spinning 500 degrees a second, a red light 64 units ahead of it (spinning lights;
  // the rotate bit wins).
  bool spinning = false;
  // Its light: full whatever the room (fullbright), or never darker than a tenth (minlight).
  bool full_bright = false, min_light = false;
  bool no_shadow = false;  // it casts no ground shadow (model_shadow.hpp)
  bool disguise = false;   // a player's figure in its folder's disguise skin (`q2_disguised`)
  bool bobs = false;    // rises and sinks 5 units, a cycle every 2.5 s, all in step (the bob bit)
  bool pulse = false;   // its light pulses (`power_pulse`)
  bool shell = false;   // a shell copy over it
  bool bleeds = false;  // a body's piece: a blood trail behind it (the gib bit)
  bool green_blood = false;        // that trail green (the green gib bit alone)
  bool flies = false;              // a corpse: flies swarm round it (effects::q2_flies)
  bool power_screen = false;       // a power screen's plate before it, a green shell (it was hit)
  float shell_rgb[3] = {0, 0, 0};  // the shell's flat colour, 0..1
  // Its trail and light: a rocket (smoke and fire), a grenade (smoke), a bolt (a blaster's or a
  // hyperblaster's), the BFG's ball; a flag carried (red or blue: a fuzzy column of specks and a
  // light), a tag token (the same in yellow), an ion ripper's bolt (red specks shaken across,
  // a pink light), a blue bolt (a blue light), a plasma bolt (a pink light, see-through at 0.6);
  // none: a plain entity.
  enum class Missile : uint8_t {
    none,
    rocket,
    grenade,
    bolt,
    bfg,
    flag1,
    flag2,
    tag,
    ion,
    blue,
    plasma,
    trap,
    tracker,
    tracker_dark,
    tracker_shell
  } missile = Missile::none;
};

// The look of an entity with these effect and render bits.
Q2Look q2_look(uint32_t effects, uint32_t render_fx);

// The powers an entity with these effect bits wears (classic/power_looks.hpp's WornPower).
uint32_t q2_worn(uint32_t effects);

// The colour a glowing bolt with these effect bits flies in (0xRRGGBB): the blaster's own orange 0,
// Ground Zero's green, the blue hyperblaster's, the plasma's hot pink.
uint32_t q2_bolt_tint(uint32_t effects);

// The frame a Quake II brush model's animated textures show at the picture's clock `t`, by its
// effect bits (the first set of: ANIM01 0x400, frames 0 and 1 by the half second; ANIM23 0x800,
// 2 and 3; ANIM_ALL 0x1000, one more each half second; ANIM_ALLFAST 0x2000, ten a second), else
// its own `frame`.
int q2_texture_frame(uint32_t effects, int frame, double t);

// The disguise's look for a player's look ("male/grunt"): its folder's `disguise` skin
// ("male/disguise"); a look with no folder, "male/disguise".
std::string q2_disguised(std::string_view look);

// The look a player's figure is drawn in, its bad names replaced: no `/` → "male/grunt"; an empty
// figure → "male"; a skin or figure not of letters, digits, `_` and `-` → "male/grunt"
// ("female/athena" for the figure "female").
std::string q2_plain_look(std::string_view look);

// A picture the server names by its list's name: a name after a slash is a path in the game's
// files ("/models/x/skin.pcx"), any other is under `pics/` as a .pcx ("i_health").
std::string q2_picture_path(std::string_view name);
// The custom skin bit (`kRfCustomSkin`, read only from an extended server or recording): the skin
// number names a picture of the server's list (`images`) the model wears in place of its own, by
// its path (`q2_picture_path`); "" when the bit is clear or the number names none.
std::string q2_custom_skin(uint32_t render_fx, int skin, std::span<const std::string> images);

// The glow's pulse on a light (each channel, 0..1 a lightmap's white) at the picture's clock `t`.

}  // namespace ge::classic
