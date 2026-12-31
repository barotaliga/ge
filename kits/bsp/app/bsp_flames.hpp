// THE MAP'S FIRES (docs/rendering.md § Flames): every light entity that stands for a fire (a wall
// torch, a large flame) drawn as burning gas (render/flame.hpp) where its model's flame is, in
// place of the model. The gas keeps step with the light the map casts for it: both follow the
// flame's puffs (`fire_flicker`), so the fire and the wall it lights waver as one.
//
// BONFIRES (`FireLook::bonfires`, classic-enhance's r_bonfires): a large flame standing on the
// floor with room over it (a brazier's bowl, `place_fires`) burns as a bonfire rather than a big
// torch: a broad 2 m body with four lesser tongues round it, a brighter light from higher up, and
// sparks thrown up out of its bed (render/emitters.hpp's sparks, `bonfire_sparks`). One with no
// such room (a LANTERN: a cage round it, or a low roof) burns bigger than the pack's flame and
// smaller than a bonfire, filling its cage, with no sparks. A wall torch stays a torch. The flames
// lean and the sparks drift in the air at the fire: the map's wind (`FireLook::air`) as far as the
// sky is open over it (`PointLight::sky`), and a slow draught of its own, so a fire in a closed
// room still wavers.
//
// ge:summary A map's torches and large flames as render::Flame gas synced to their lights; bonfires
// ge:keywords brush bsp torch flame fire wall-torch light-entity flicker-sync bsp_fires bonfire
// ge:keywords bend_fires fire_lean passing-wind
// ge:keywords brazier sparks bonfire_sparks place_fires fire_air draught wind r_bonfires lantern
// ge:keywords fire-pace r_fire_speed fire_flicker flame-puffs
// ge:skill bsp render
// ge:test tests/bsp_bsp_flames_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "bake/trace.hpp"
#include "bsp/app/draw_data.hpp"
#include "render/flame.hpp"
#include "render/particles.hpp"

namespace ge::bsp::app {

// A model's flame over its entity's origin, in map units (1 unit is kUnitM): where its gas leaves
// the fuel and how tall it stands. A wall torch's flame roots 4 units below its origin, at the foot
// of its pitch head, so the gas wraps the pitch it burns, and stands to 26 (from 6 it floated a
// hand's width over the head); a large flame's bowl about 2 and its flame to 43; a bonfire on
// that bowl to 82.
inline constexpr double kTorchBase = -4, kTorchHeight = 30;
inline constexpr double kLargeBase = 2, kLargeHeight = 41;
inline constexpr double kBonfireHeight = 80;
// m: how far from a bonfire's middle its lesser tongues burn, round the bowl.
inline constexpr double kBonfireBed = 0.28;
// How much brighter a bonfire's light is than the large flame's the map was lit for.
inline constexpr double kBonfireLight = 1.6;
// A lantern's flame under bonfires: its height, units (a large flame's 41, a bonfire's 80), how
// many times a large flame's width it burns, and how much brighter its light is.
inline constexpr double kLanternHeight = 58, kLanternWidth = 1.5, kLanternLight = 1.25;
// A flame that burns in place of the map's flame faces (PointLight::fire_box): how tall its gas
// stands and its body's radius, shares of the faces' height and width. The painted fire fills its
// face: at a wall torch's own size a skull's bowl of fire burnt as thin as a candle.
inline constexpr double kFaceFireTall = 0.7, kFaceFireRadius = 0.45;
// A bonfire's sparks a second.
inline constexpr double kBonfireSparks = 12;

// How the fires burn this frame.
struct FireLook {
  bool bonfires = false;      // a large flame burns as a bonfire, with sparks
  double air[3] = {0, 0, 0};  // m/s: the wind over the open map now (bsp_air's wind_air)
  double draught = 0.15;      // m/s: the slow draught every fire wavers in, open sky or not
  double pace = kFirePace;    // the fires' pace: 1 a real fire's puffing (render/flame.hpp)
  // How each light's fire hangs in the air of what goes by (bend_fires; index Scene::lights);
  // empty: every fire stands as it does with nobody near.
  std::span<const render::FlameBend> bends;
};

// The share of the map's light a fire's flicker averages (the candle flicker's 0.72, which the
// maps' fires were lit at).
inline constexpr double kFireFlickerMean = 0.72;

// Light `l`'s flicker at `t_s` (its share of the map's light, `flicker_at`'s scale): a fire's
// swells and dims with its flame's puffs (render::flame_puff_level, the gas's level too), so the
// wall and the fire waver as one; a light that is no fire keeps its own flicker.
double fire_flicker(const PointLight& l, double t_s, const FireLook& look);

// How far a fire's flame stands off its place at `t_s`, engine metres (0 for a light that is no
// fire): a slow wander, its share kFireSway of the flame's height to a side and less up and down,
// at `look`'s pace, so the shadows it throws (render::set_relight_sway) stir with it. The same
// light at the same time always stands in the same place.
inline constexpr double kFireSway = 0.1;
void fire_sway(const PointLight& l, double t_s, const FireLook& look, float out[3]);
// From the lamp of `l`'s fire at `lamp` (engine metres) to the middle of its gas, which is where
// its shadows are thrown from: the map's light entity lies at the torch's head, or a step out from
// it. 0 for a light that is no fire, and for a lamp over kFireStandM from its flame, whose pool on
// the wall lies elsewhere.
inline constexpr double kFireStandM = 1.0;
void fire_stand(const PointLight& l, const double lamp[3], bool bonfires, float out[3]);
// How wide a fire's gas is as what it shines on sees it, m: half of it, so the shadow of a torch's
// stick has an edge. (A lamp of the map's is softer: it may be a panel.)
inline constexpr double kFireWide = 0.07;
// The fire each of `lamps` burns in, an index of `lights` (-1: none, a lamp of glass or a panel):
// the nearest within kFireLampM of the lamp, from the light's own place or from its gas.
inline constexpr double kFireLampM = 1.0;
std::vector<int32_t> lamp_fires(std::span<const bake::Light> lamps,
                                std::span<const PointLight> lights);

// The middle of light `l`'s gas (engine metres), where the air that bends it is asked for.
void fire_middle(const PointLight& l, bool bonfires, double out[3]);
// THE FIRES IN PASSING AIR: each fire of `scene` moved `dt_s` on in the air `air` says stirs at the
// middle of its gas (m/s), into `bends` (index Scene::lights, kept by the caller from frame to
// frame): it leans, swings back and stands. False when none leans any more, `bends` emptied: such a
// frame is the same as if nothing had ever gone by.
using FireAirFn = void (*)(const void* ctx, const double at[3], double out[3]);
bool bend_fires(const Scene& scene, const FireLook& look, FireAirFn air, const void* ctx,
                double dt_s, std::vector<render::FlameBend>& bends);
// How far the middle of `l`'s gas has leaned under `bend`, engine metres: its light, and the
// shadows it throws, come from there.
void fire_lean(const PointLight& l, const FireLook& look, const render::FlameBend& bend,
               float out[3]);

// Whether a light's fire burns as a bonfire under `look`.
bool is_bonfire(const PointLight& light, const FireLook& look);

// A fire's flame's height in map units under `bonfires` or not (0 for a light that is no fire).
double fire_height(const PointLight& light, bool bonfires = false);
// How far above its entity's origin a fire's light shines from, m: from the middle of its gas
// (where render::flame_light puts a flame's), 0 for a light that is no fire.
double fire_light_lift(const PointLight& light, bool bonfires = false);
// A fire's light softened over its flame's height, m (0 for a light that is no fire).
double fire_light_size(const PointLight& light, bool bonfires = false);
// How many times the map's light a fire's light is under `bonfires` (a bonfire's, a lantern's).
double fire_light_gain(const PointLight& light, bool bonfires = false);

// How bright a fire's core is against a lightmap's 1 (a white face as the map's light lights it).
inline constexpr double kFireGlow = 5;

// m: the room a bonfire needs over its bed and round it, free of the map's walls (a lantern's cage,
// a low roof); a large flame without it burns as a plain flame.
inline constexpr double kBonfireRoom = 2.2, kBonfireReach = 0.6;

// Each light's fire placed in the map, once a map (draw_data's scene does it): the share of open
// sky over it (`PointLight::sky`, its columns looked up the map's tree), and a large flame without
// a bonfire's room over and round it made a `Fire::lantern`.
void place_fires(Scene& scene);

// The air at light `light`'s fire at `t_s`, m/s: the wind times its open sky and its own draught.
void fire_air(const PointLight& light, const FireLook& look, double t_s, double out[3]);

// The scene's fires at `t_s` (into `out`, cleared first), each seeded by its light; `brightness`
// is the renderer's (Options::brightness), what a lightmap's 1 is against the open day's white.
void bsp_fires(const Scene& scene, double t_s, double brightness, std::vector<render::Flame>& out,
               const FireLook& look = {});

// The sparks the scene's bonfires throw in [t0_s, t1_s), each flown to t1_s, appended to `out`
// (none unless `look.bonfires`).
void bonfire_sparks(const Scene& scene, double t0_s, double t1_s, const FireLook& look,
                    std::vector<render::Particle>& out);

}  // namespace ge::bsp::app
