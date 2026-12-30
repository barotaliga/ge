// LAMPS HUNG WHERE THE MAP'S LIGHTS ARE UNSEEN (r_lamps, the modern look under the living light).
//
// A classic map lights its rooms with points in the air nothing shows. Here each gets a lamp of our
// own, bolted to the ceiling over it or the wall beside it (brush/fittings.hpp finds the place and
// moves the light into it, in the renderer's copy of the map alone). The lamps are drawn and no
// more: nothing stands on one, bumps into one or hides behind one, and the server never hears of
// them.
//   read_world          `hang_lamps(scene)`: the places, and the scene's lights moved into them
//   start_models        `lamp_kinds(...)`: the four lamps and the torch as model kinds past the
//   server's draw_world          `with_lamps(...)`: the frame's models and the lamps the eye may
//   see
//
// ge:summary Our own lamps hung where a map's lights hang unseen in the air, and drawn there
// ge:keywords r_lamps hung-torch wall-torch hung-lamp hang_lamps lamp_kinds with_lamps
// ge:keywords lamp_in_view ceiling-lamp wall-lamp fitting
// ge:skill render classic
// ge:test tests/shooters_edge_lamps_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "brush/app/draw_data.hpp"
#include "brush/fittings.hpp"
#include "render/view.hpp"
#include "shooters_edge/client/world_models.hpp"

namespace shooters_edge::client {

// THREE WAYS (r_lamps, `LampMode`):
//   none     no lamp is hung, and a light nothing shows shines no more: what it gave the walls is
//            theirs to throw back, soft and without a shadow (brush/fittings.hpp's soften_unseen)
//   every    a lamp at each such light, wherever the nearest ceiling or wall is
//   likely   a lamp only where one would have been hung (brush/fittings.hpp's Hang::likely); a
//            light with no such place is put out, one beside a real lamp is that lamp's soft light
// THE GAME'S OWN TORCH (kGameTorch) hangs in place of ours where its files hold one: upright at its
// light, as the maps set theirs.
//
inline constexpr float kLampGlow = 3.0f;  // what burns in it, painted dark, in whites
// The game's own torch, in the files of the maps' first family.
inline constexpr const char* kGameTorch = "progs/flame.mdl";
// Its bowl of fire, whose second frames are the large one.
inline constexpr const char* kGameBowl = "progs/flame2.mdl";
inline constexpr size_t kLampKinds = 5;  // a ceiling's and a wall's, each warm or cold; a torch
// A lamp is its far model, a fifth of the triangles, once it is this small on the screen: by its
// size there and not by metres, so the change can't be seen on a large screen or in a zoom either.
inline constexpr double kLampFarPixels = 20;
inline constexpr double kLampSpanM = 0.7;  // a lamp's longest side
inline constexpr double kLampMirrorM = 12;
inline constexpr size_t kLampsDrawn = 64;  // the nearest; the figures keep their room

// Each game's lamps are in its own style (content/models/<set>/): caged and rusted, a war factory's
// cast steel, an arena's thorned iron and bronze, a 1940s bunker's enamel and field grey. Which
// set, and what says that a map wants them, is its game's row (classic/map_look.hpp's LampRow).

// Whether caged electric lamps are of `map`'s world: a base (its `worldtype` 2, or tubes and no
// torch), not a castle or a rune temple, whose lights want fire. A game may have only bases, or
// tell a castle by most of its walls' textures.
bool suits_lamps(const ge::brush::Map& map);

enum class LampMode : uint8_t { none, every, likely };
LampMode lamp_mode(double r_lamps);

// Finds where the lamps hang in `scene`'s map and moves its lights into them, in the map's copy and
// in Scene::lights. Caged lamps where they suit the
// map (`suits_lamps`), else wall torches, each with its fire (PointLight::fire). Before
// sort_scene_lights.
std::vector<ge::brush::LampFitting> hang_lamps(ge::brush::app::Scene& scene,
                                               LampMode mode = LampMode::every);

// Which of the kinds a fitting is, 0..kLampKinds - 1 (in the order `lamp_kinds` lists them).
size_t lamp_kind_of(const ge::brush::LampFitting& f);

// The model kinds that are hung: the first of ours (WorldModels::lamp_kinds) and the game's own
// torch (WorldModels::game_torch; kNone: ours hangs).
struct LampModels {
  uint32_t first = ModelKind::kNone;
  uint32_t torch = ModelKind::kNone;
};

// The lamp of `f` as a thing to draw, the far ones of ours kLampKinds after the near.
Placed placed_lamp(const ge::brush::LampFitting& f, size_t index, const LampModels& models,
                   bool alias_pitch_up, bool far = false);

// Whether a lamp at `at` (engine m) may be on the screen (`aspect` its width over its height), or
// mirrored on it by water or a floor up to kLampMirrorM under the eye. Cheap and never wrong the
// other way: what is left out is off the screen's sides or behind.
bool lamp_in_view(const ge::render::FrameView& view, double aspect, const double at[3]);

// How far off, m, a lamp is kLampFarPixels long on a screen `high` pixels high.
double lamp_far_m(const ge::render::FrameView& view, double high);

// `drawn` with the lamps after it that `view` may see (`lamp_in_view`, and the map's visibility),
// the nearest kLampsDrawn, in `out`, on a screen `wide` by `high` pixels, each glass as bright as
// its light's style is now
// (`styles`: BspDraw::light_styles); `drawn` itself where there are none.
std::span<const Placed> with_lamps(const ge::brush::Map& map,
                                   std::span<const ge::brush::LampFitting> lamps,
                                   const LampModels& models, bool alias_pitch_up,
                                   const ge::render::FrameView& view, double wide, double high,
                                   std::span<const std::string> styles,
                                   std::span<const Placed> drawn, std::vector<Placed>& out);

// THE MAP'S OWN TORCHES. A map of the first family names its torches and bowls of fire as light
// entities, and it is that game's rules that stand a model at each (rules_common_map.cpp). Under
// another game's rules nobody does, and the flames burn on nothing: the window stands them there
// itself, in every look and whatever r_lamps says, as the map's own game would.
struct MapTorch {
  ge::shooter::Vec3f at{};  // map units
  bool bowl = false;        // kGameBowl, else kGameTorch
  int frame = 0;
};
std::vector<MapTorch> map_torches(const ge::brush::Map& map);

// `drawn` with the torches after it that `view` may see, the nearest kLampsDrawn, in `out`.
// `kinds`: the model kinds of the torch and of the bowl (WorldModels::map_torch; kNone: left out).
std::span<const Placed> with_torches(const ge::brush::Map& map, std::span<const MapTorch> torches,
                                     const uint32_t (&kinds)[2], const ge::render::FrameView& view,
                                     double aspect, std::span<const Placed> drawn,
                                     std::vector<Placed>& out);

}  // namespace shooters_edge::client
