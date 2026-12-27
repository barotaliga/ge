// A BRUSH MAP LIT LIVE (engine/relight): its world handed to the light field as map_scene.hpp makes
// it, the map's own lightmaps handed over as the brightness the map's maker meant (its MOOD), and
// each lamp's light style kept beside it, so a game's flickering and switched lamps are levels
// a frame.
//
// The brush models that move (doors, lifts, trains) are no part of the field: they are lit as
// figures are (`light_body`), and so are players and items. `bodies` is what they are lit from.
//
// ge:summary A brush map's living light: its field, lamps' styles, the lightmap as the mood
// ge:keywords bsp brush living-light relight living_light map_mood lamp-style lightmap mood field
// ge:keywords r_living lamp_levels aimed-light spot-beam ease_near_beams
// ge:skill brush render
// ge:test tests/brush_living_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "bake/dome.hpp"
#include "bake/trace.hpp"
#include "brush/map.hpp"
#include "brush/map_scene.hpp"
#include "relight/field.hpp"

namespace ge::brush {

struct LivingInput {
  LightInput light;
  // Each lamp's light style (0 or past the list: always lit as the map's 'm'), in the lamps' order.
  std::vector<int> style;
  // The sky as the map's one broad lamp (bake/dome.hpp), seen through its sky faces; none:
  // `light`'s even sky.
  std::optional<bake::SkyDome> dome;
  // The lamp panels are among the lamps (living_lamps.hpp): their faces glow not for the solver.
  bool panels = false;
  // What a lightmap byte of 128 shows at, as shown (a family whose light is shown brighter than
  // its bytes: 2 a doubling).
  double mood_gain = 1;
  // The lamps that stand where the map's lightmap knew none (a torch hung for a light in the air,
  // brush/fittings.hpp), among `light`'s too: the wall round each was painted without it.
  std::vector<bake::Light> hung;
  // The map's lights that were put out (brush/fittings.hpp's `lights_off`), not among `light`'s:
  // the paint still holds what they gave.
  std::vector<bake::Light> off;
  // How much of the soft light the lamps take over (living_lean.hpp), 0..1. Done to the field once
  // it is there, so it is no part of the key.
  double lean = 0;
};

struct LivingLight {
  MapScene world;  // the brush model that stays, and its lamps
  relight::Field field;
  bake::Bvh tree;  // the world's, for what is lit by `light_body`
  std::vector<int> style;
  relight::Stats stats;
  bool kept = false;  // the field was read from the store
};

// The irradiance the map's own lightmaps give at a point of a triangle of `world`, every light
// style at its normal level, in linear light (128: 1; 64: what looks half as bright); false where
// the face has no lightmap. Reads `map` and `world` when asked: both must outlive it.
relight::MoodSample map_mood(const Map& map, const MapScene& world, double gain = 1);

// `mood` with what each of `hung` gives the faces it sees within kHungPoolM added, or the solver
// would hold a torch's own wall down to the dark it was painted. `tree` is `world`'s; all of them
// must outlive it.
inline constexpr double kHungPoolM = 4.0;
relight::MoodSample mood_with_hung(relight::MoodSample mood, const MapScene& world,
                                   const bake::Bvh& tree, std::span<const bake::Light> hung);

// `mood` without what each of `off` gave the faces it sees, where `lit` are the lights that stay: a
// face keeps the share of its paint that is theirs, or what is left once the others' light is
// taken away, whichever is more (a strength read a little wrong never blacks out a lit wall).
relight::MoodSample mood_without(relight::MoodSample mood, const MapScene& world,
                                 const bake::Bvh& tree, std::span<const bake::Light> off,
                                 std::span<const bake::Light> lit);

// AN AIMED LIGHT CLOSE BEFORE WHAT IT POINTS AT. A map's maker aims a strong light at a wall a step
// away to wash it, and the lightmap's coarse grain and its limit made a soft patch of it. Lit by
// the pixel the beam's edge is a hard ring, many times brighter than the room. Within kBeamNearM
// the beam opens to all that is before the lamp, and it gives what it points at kBeamMost at most
// (1 is a lightmap byte of 128); from there to kBeamFarM less and less of both.
inline constexpr double kBeamNearM = 1.0, kBeamFarM = 2.5, kBeamMost = 1.0;
void ease_near_beams(const bake::Bvh& tree, std::span<bake::Light> lights);

// Where a map's field is kept between runs, so its lamps are asked once: `read` fills `bytes` with
// what `write` last kept for a key, false when it holds none. Both are called on the caller's
// thread.
struct FieldStore {
  std::function<bool(const std::string& key, std::vector<uint8_t>* bytes)> read;
  std::function<void(const std::string& key, std::span<const uint8_t> bytes)> write;
};

// Everything `living_light` works from, as a name: the scene, its lamps, the lightmap that holds
// them, `spec` and the solver's version. The same light, the same key.
std::string living_key(const Map& map, const MapScene& world, const LivingInput& input,
                       const relight::Spec& spec);

// `map`'s light: read from `store` when it holds it, else worked out (seconds of every core on a
// big map: a load's own thread) and kept there. `stats` stay zero for a field that was read. Once
// `spec.stop` is set it ends early with a light of no tiles, which is never kept.
//
// `draft`, when given and `store` holds no light for the map, is called first with a rough one
// (`draft_spec`, about a tenth of the work): the same lamps, bounce and brightness with softer
// shadow edges, to light the map until the whole one is there. It is called on this thread and is
// never kept.
using LivingDraft = std::function<void(LivingLight draft)>;
LivingLight living_light(const Map& map, const LivingInput& input, const relight::Spec& spec = {},
                         double (*now_ms)() = nullptr, const FieldStore* store = nullptr,
                         const LivingDraft& draft = {});
relight::Spec draft_spec(relight::Spec spec);

// Whether brush model `model` stops light as its box would (a shut door): solid all over, and
// filling at least half of the box seen from each side. A door cut in a zigzag counts, for the
// other half of it fills the rest; a grate, a liquid or a slanted sliver does not.
bool fills_its_box(const Map& map, size_t model);

// The brush models that are doors (`func_door`, one that turns too) and fill their box, and the box
// each fills when it is shut, m in the world: where the map's file draws it. The light is worked
// out with them open and held back while they are shut (bake::Scene::doors).
struct ShutDoors {
  std::vector<uint32_t> model;       // rising
  std::vector<bake::DoorBox> boxes;  // one a model
};
ShutDoors shut_doors(const Map& map);

// Each lamp's level now from the light styles' (`styles[k]` style k's as shown, 1 the light as
// built), in linear light.
void lamp_levels(const LivingLight& light, std::span<const float> styles, std::vector<float>* out);

}  // namespace ge::brush
