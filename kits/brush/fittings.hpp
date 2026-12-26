// LAMPS WHERE A MAP HAS LIGHT AND NOTHING THAT GIVES IT: many maps light a room from a point in the
// air. The light falls on the floor and glints off it, and the player finds no lamp. Here each such
// light is given a place for one, on the ceiling over it or the wall beside it, and moved there:
// the renderer hangs a lamp of its own at the place (it is drawn, never solid: nothing a game's
// rules read changes) and the room's light, its shadows and its glints come from a thing he sees.
//
// WHICH LIGHTS (`fit_lamps`): a `light` entity that light_sources.hpp's sort leaves a fill, or
// would hand to a lamp more than kFitFarM away. One at a lamp's texture, a torch, a globe, one
// handed to the sky or a glowing pool, one aimed (a spot), one at a model or a `corona` set into
// the map (46: the mapper's own lamp or torch) and one too dim to be a lamp (kFitLeast) stay.
//
// WHERE. The strongest first; one that sees a lamp already hung within kFitJoinM hangs in that one.
// A map its faces light (38, 46) has many faint lights between them: there one lamp serves every
// light within kTorchJoinM, and a light deeply coloured (a team's blue, an alarm's red) stays: no
// such fitting gives it. Else the nearest fit place it sees is taken, of
// - **the ceiling** straight above, to kFitUpM, drawn to the middle of a passage or a small room;
// - **a wall** along eight ways, to kFitAsideM, at the light's height but over a head
//   (kFitHeadM) and clear of the ceiling.
// A place is fit when the lamp lies flat there: every ray at its outline meets the one plane, of
// the world's own still faces (no door, no liquid, sky, glowing or cut-out texture), and nothing
// stands within its outline; the spots round the first are tried in rings. A light with no fit
// place stays as it was.
//
// FIRE (`Fitting::torch`): a castle's light is a torch on a wall, never on a ceiling, looked for
// farther (kTorchAsideM) and with room over it for its flame. Torches stand well apart: one serves
// every light within kTorchJoinM that sees it, and a light that already sees one of the map's own
// fires so near stays as it was, as does one
// whose place is within kTorchApartM of one. None burns in a liquid: a light in one is softened
// (below), and a torch near one hangs clear of it.
//
// WHAT CHANGES IN THE MAP (the renderer's copy): the moved light's `origin`, and a key kFittedKey
// of "1", which light_entities reads as LightEntity::fitted (a light at a source the game draws);
// of kFittedTorch for a torch, read as a wall torch too: the flame's colour, flicker and gas.
//
// ONLY WHERE ONE WOULD HANG (`Hang::likely`): a light in the air may stand anywhere, so its nearest
// face is often the top of a wall or a beam nobody would bolt a lamp to. Here a lamp hangs on a
// wall as high over the floor as the map hangs its own lamps and torches (the middle three fifths
// of them; kTellingLamps at least, else what suits any), over a floor one can stand on; or on a
// ceiling no higher than the map's own hang, whole for a metre round it. One serves every light
// within kTorchJoinM. A light with no such place goes out: it is taken off the lights (its
// classname behind kOffLight, `lights_off`), and the living light takes it off the paint too
// (living.hpp).
//
// NO LAMP AT ALL (`soften_unseen`): a light nothing shows is what the walls throw back, not a thing
// that shines: its classname goes behind kSoftLight, so nothing takes it for a lamp, and the living
// light finds what it gave in the paint, as soft light from everywhere with no shadow of its own.
// One the game switches (a style of kSwitched or more) stays a light in both.
//
// ge:summary Places for lamps where a map's lights hang in the air, the lights moved into them
// ge:keywords lamp fitting fit_lamps fill-light invisible-light ceiling-lamp wall-lamp r_lamps
// ge:keywords likely-place own-heights soften_unseen lights_off soft-light switched-off reflector
// ge:keywords hung-lamp light-without-source lamp-fitting fitted-key wall-torch hung-torch
// ge:skill brush
// ge:test tests/brush_fittings_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "brush/light_sources.hpp"
#include "brush/map.hpp"

namespace ge::brush {

inline constexpr double kFitFarM = 2.4;    // a lamp the light is this near gives it already
inline constexpr double kFitJoinM = 2.8;   // lights this near a hung lamp share it
inline constexpr double kFitUpM = 6.0;     // the highest ceiling, over the light
inline constexpr double kFitAsideM = 3.2;  // the farthest wall
inline constexpr double kFitHeadM = 2.1;   // a wall lamp's middle over the floor below it, at least
inline constexpr double kFitLeast = 60;    // a light's value, at least
inline constexpr double kFitLeast38 = 80;  // the same in a 38 map, its faces' light between them
inline constexpr double kFitLeast46 = 35;  // and in a 46 one, whose lights fall by the square
inline constexpr double kFitOutM = 0.28;   // the light in front of the lamp's back: past its glass

inline constexpr double kTorchJoinM = 5.0;   // lights this near a torch are its own
inline constexpr double kTorchApartM = 3.0;  // none is hung nearer one of the map's own fires
inline constexpr double kTorchAsideM = 4.5;  // the farthest wall for one

inline constexpr double kLikelyAsideM = 7.5;  // the farthest wall a likely lamp lights a place from

inline constexpr const char* kFittedKey = "_fitted";
inline constexpr const char* kFittedTorch = "torch";  // the key's value for one hung in a torch

// Before the classname of a light no lamp shows, and of one put out for want of a likely place.
inline constexpr const char* kSoftLight = "_soft:";
inline constexpr const char* kOffLight = "_off:";
// A light of this style or past it is one the game turns on and off: it stays a light whatever
// hangs.
inline constexpr int kSwitched = 32;

enum class Hang : uint8_t { every, likely };

// What is hung: a lamp on the ceiling or a wall, or a torch on a wall.
enum class Fitting : uint8_t { lamp, torch };

struct LampFitting {
  double pos[3] = {0, 0, 0};      // engine m: the middle of its back, on the face
  double normal[3] = {0, -1, 0};  // the way it looks, unit
  double colour[3] = {1, 1, 1};   // its strongest light's, luminance 1
  bool ceiling = true;            // else a wall
  bool cold = false;              // more blue than red: a tube, not a bulb
  bool torch = false;             // a wall torch, its fire drawn by the light it holds
  int style = 0;                  // its strongest light's style number
  uint32_t lights = 0;            // how many lights hang in it
};

// Finds the places in `map` and moves the lights there;
// `glows` one a Map::textures entry, as sort_lights'.
std::vector<LampFitting> fit_lamps(Map* map, std::span<const TextureGlow> glows,
                                   Fitting what = Fitting::lamp, Hang hang = Hang::every);

// Takes every light nothing shows out of `map`'s lights (kSoftLight); how many. After fit_lamps,
// the ones no lamp was hung for.
size_t soften_unseen(Map* map, std::span<const TextureGlow> glows);

// `map`'s entities alone, with the lights `fit_lamps` put out as its only lights, as they were
// (what they aim at is there too); no entity where it put none out.
Map lights_off(const Map& map);

}  // namespace ge::brush
