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

inline constexpr float kLampGlow = 3.0f;          // what burns in it, painted dark, in whites
inline constexpr const char* kLampSet = "lamps";  // content/models/lamps/
inline constexpr size_t kLampKinds = 5;  // a ceiling's and a wall's, each warm or cold; a torch
inline constexpr double kLampFarM = 6;   // from here the kind's far model, a fifth of its triangles
inline constexpr double kLampMirrorM = 12;
inline constexpr size_t kLampsDrawn = 64;  // the nearest; the figures keep their room

// Whether caged electric lamps are of `map`'s world: a base (its `worldtype` 2, or tubes and no
// torch), not a castle or a rune temple, whose lights want fire. Every 38 map is one; a 46 map is
// one unless most of its walls are of a castle's texture sets.
bool suits_lamps(const ge::brush::Map& map);

// Finds where the lamps hang in `scene`'s map and moves its lights into them, in the map's copy and
// in Scene::lights. Caged lamps where they suit the
// map (`suits_lamps`), else wall torches, each with its fire (PointLight::fire). Before
// sort_scene_lights.
std::vector<ge::brush::LampFitting> hang_lamps(ge::brush::app::Scene& scene);

// Which of the kinds a fitting is, 0..kLampKinds - 1 (in the order `lamp_kinds` lists them).
size_t lamp_kind_of(const ge::brush::LampFitting& f);

// The lamp of `f` as a thing to draw: `first` the kinds' first (WorldModels::lamp_kinds), the
// far ones kLampKinds after the near.
Placed placed_lamp(const ge::brush::LampFitting& f, size_t index, uint32_t first,
                   bool alias_pitch_up, bool far = false);

// Whether a lamp at `at` (engine m) may be on the screen (`aspect` its width over its height), or
// mirrored on it by water or a floor up to kLampMirrorM under the eye. Cheap and never wrong the
// other way: what is left out is off the screen's sides or behind.
bool lamp_in_view(const ge::render::FrameView& view, double aspect, const double at[3]);

// `drawn` with the lamps after it that `view` may see (`lamp_in_view`, and the map's visibility),
// the nearest kLampsDrawn, in `out`, each glass as bright as its light's style is now
// (`styles`: BspDraw::light_styles); `drawn` itself where there are none.
std::span<const Placed> with_lamps(const ge::brush::Map& map,
                                   std::span<const ge::brush::LampFitting> lamps, uint32_t first,
                                   bool alias_pitch_up, const ge::render::FrameView& view,
                                   double aspect, std::span<const std::string> styles,
                                   std::span<const Placed> drawn, std::vector<Placed>& out);

}  // namespace shooters_edge::client
