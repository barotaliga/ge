// THE CLASSIC PACK'S HELD WEAPONS, put into the engine's view-model layer (engine/viewmodel): the
// first-person models the pack carries (`progs/v_*.mdl`) read by the classic model reader
// (genres/morph) and turned into a `viewmodel::HeldModel`, placed the way Quake places
// them, and lit by the map the player stands in.
//
// - **The form** (`held_from_morph`): every frame, metres, in the held frame (+x right, +y up, +z
//   forward). The file authors a held weapon at the EYE (its origin is the eye, +x forward, +y
//   left, +z up, map units), so the model needs no grip mount: the eye is the held frame's origin
//   and the classic row (`classic_weapon_row`) puts it there. The file's axes are right-handed and
//   the held frame's left-handed, so the triangles are wound the other way round to keep their
//   fronts out. Normals are the frame's own smooth ones (`morph::frame_normals`).
// - **The skin**: the palette indices through the pack's palette, and the GLOW mask from the
//   palette's fullbright range (`kFullbrightFirst` up): a sight or a nail gun's lamp lights itself.
//   The SHINE mask from each texel's colour (`skin_shine`): the greys and the steel blues are metal
//   and take the highlight; a warm, saturated texel (a stock's wood, leather, a hand) does not, so
//   it only grows lighter in the light.
// - **The flash and the muzzle**: a held weapon's file draws its muzzle flash as glowing triangles
//   parked behind the eye between shots and brought in front of the barrel on the firing frames.
//   Those are marked as the model's `flame` (a game whose engine draws the flash hides them); the
//   muzzle is the barrel's front on the rest frame, the flash left out (`find_muzzle`), so the tip
//   rides the recoil frames with the barrel. Where the flash stands on each firing frame says
//   which barrel fired (a nailgun's two in turn, the super nailgun's cluster round and round): the
//   model's vertices nearest it are that barrel's tip (`barrels`, `frame_barrel`).
// - **The light** (`probe_under`): Quake lights a model by the floor under it, so the
//   probe is the lightmap of the first surface straight below the player, read where the line down
//   meets it. A luxel of 128 is a surface as painted, so 128 is 1 in the view model's light unit;
//   it is split into an ambient share and a direct share from above. Quake never lets
//   the held weapon go darker than 24 of those 128, which is the floor `kClassicFloor`.
// - **The dynamic lights** (`muzzle_flash_light`, `flame_lights`): a shot's flash at the muzzle,
//   the classic size and life; and every torch and flame the map places as a live light, for the
//   enhanced mode whose torches are lights of their own (otherwise their light is in the lightmaps
//   already and adding them counts it twice).
// - **The fire** (`classic_fire_of`, `classic_fire_frame`): which of the engine's muzzle-fire
//   looks (render/muzzle.hpp's presets, by id) each weapon fires in the enhanced mode, in place of
//   the flash its file draws (hidden by the model's `flame` mask), how often it fires, and which
//   frames a shot plays: the firing frames at ten a second, then the rest frame; or, for a weapon
//   whose firing frames are several takes (`takes`, the axe's two swings), one take of them.
//   A weapon whose flash is an ARC across its prongs (`arc`, the lightning gun) has the arc's two
//   ends found (`find_arc`): the game draws its own arc between them in place of the file's.
//
// Everything here reads what the pack holds; nothing it makes is committed or shipped
// (docs/classic-enhance.md).
//
// ge:summary The classic pack's held weapons as view models: the form, the skin, the floor's light
// ge:keywords viewmodel view-model held-weapon first-person weapon mdl morph classic palette
// ge:keywords fullbright glow light-point lightmap probe floor muzzle-flash torch flame dlight
// ge:keywords held_from_morph probe_under classic_weapon_row classic_fire_of muzzle-look refire
// ge:keywords find_arc arc prongs lightning-gun
// ge:keywords firing-frames barrels alternating classic_shot_barrel classic_stream_frame puff
// ge:keywords axe-swing two-swings takes
// ge:skill classic classicenhance
// ge:test tests/classic_enhance_weapons_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "brush/map.hpp"
#include "morph/model.hpp"
#include "shooters_edge/classic/enhance/palette.hpp"
#include "viewmodel/held.hpp"
#include "viewmodel/light.hpp"
#include "viewmodel/place.hpp"

namespace ge::classic {

// The least light on the held weapon, as a share of white: the classic 24 of a luxel's 128.
inline constexpr float kClassicFloor = 24.0f / 128.0f;
// How far down the light under the player is looked for, map units.
inline constexpr double kProbeDepth = 2048;
// A classic frame's time, s: the held weapons animate at ten frames a second.
inline constexpr double kFrameSeconds = 0.1;

// `model` as a held model: every frame into the held frame in metres, the skin `skin` through
// `palette` with its fullbright texels as the glow mask.
viewmodel::HeldModel held_from_morph(const morph::Model& model, const Palette& palette,
                                     int skin = 0);

// The classic placement: the weapon at the eye (no offset), riding forward with the bob, a little
// lag on a turn, the classic kick.
viewmodel::PlaceRow classic_weapon_row();

// How far a skin's texel of sRGB colour `r, g, b` shines (0..255, viewmodel::Skin::shine): 255
// for a grey or a cool colour (metal), falling to 0 as a warm hue (red through yellow: wood,
// leather, skin) grows saturated.
uint8_t skin_shine(uint8_t r, uint8_t g, uint8_t b);

// The light under `at` (map units, z up): the lightmap of the first surface straight below it,
// within kProbeDepth, as a probe in the engine's frame. `found` (optional) says whether a lit
// surface was there (without one the probe is dark: the gun gets the floor alone), and
// `floor_z` (optional) the height it was met at, map units.
viewmodel::Probe probe_under(const brush::Map& map, const float at[3], bool* found = nullptr,
                             float* floor_z = nullptr);

// The shot's light at `muzzle` (engine frame, m): the classic flash, warm, reaching 5 m.
viewmodel::PointLight muzzle_flash_light(const double muzzle[3]);

// Every torch and flame the map places (its `light_torch*` and `light_flame*` entities), as live
// point lights in the engine's frame, each as bright as its `light` key says.
std::vector<viewmodel::PointLight> flame_lights(const brush::Map& map);

// A held weapon's fire in the enhanced mode: the file it is (`v_shot`), the engine's muzzle-fire
// preset it fires (empty: it throws no flame, as the axe and the lightning gun do not), and the
// time between its shots, s. `takes`: the firing frames are that many animations of equal length
// one after another, and a shot plays one of them (the axe's two swings, frames 1-4 and 5-8: the
// classic game picks one of the two at random on each swing, even odds); 1, a shot plays them all.
struct ClassicFire {
  std::string_view weapon;
  std::string_view muzzle;
  std::string_view knobs;  // turned on the preset: "knob=value,..." (render/muzzle.hpp's names)
  double refire_s;
  int takes = 1;
  bool arc = false;  // its flash is an arc across its prongs (`find_arc`)
};
std::span<const ClassicFire> classic_fires();
// The fire of the weapon at `path` (`progs/v_shot.mdl` or `v_shot`; a model named for its folder,
// `models/weapons/v_rail/tris.md2`, by the folder), or null for a file the table does not name.
const ClassicFire* classic_fire_of(std::string_view path);
// The frames a shot plays `since_s` after it went off, on a model of `frames` frames: the firing
// frames 1.. at ten a second, each blended toward the next by `*t`, and then the rest frame 0.
void classic_fire_frame(int frames, double since_s, int* a, int* b, double* t);
// The frames a weapon held firing plays `since_s` after its first shot: the firing frames round
// and round at ten a second (a nailgun's, one frame a shot).
void classic_stream_frame(int frames, double since_s, int* a, int* b, double* t);
// The barrel a shot fired on firing frame `frame` leaves from: the barrel the file shows its
// flash on for that frame (`frame_barrel`, read by `held_from_morph`), or the next frame's that
// shows one; -1 for a model with no barrels (its one muzzle).
int classic_shot_barrel(const viewmodel::HeldModel& model, int frame);
// THE ARC's ENDS of a model whose flash (`flame`) is an arc across its prongs: on the firing frame
// where the flash stands widest across the gun, the model's own vertices nearest each side of it
// are the prongs' tips (`HeldModel::arc_ends`), which then ride every frame. False, and the model
// untouched, when it has no flash in front of the eye or the flash is narrower than kArcSpanM.
inline constexpr double kArcSpanM = 0.15;
bool find_arc(viewmodel::HeldModel& model);

// The pack's held weapons by name (`progs/v_*.mdl`, sorted), read; a model the reader refuses is
// skipped with its reason in `*skipped`.
struct PackWeapon {
  std::string name;  // the file's path in the pack
  morph::Model model;
};
std::vector<PackWeapon> pack_weapons(std::span<const uint8_t> pack,
                                     std::vector<std::string>* skipped = nullptr);

}  // namespace ge::classic
