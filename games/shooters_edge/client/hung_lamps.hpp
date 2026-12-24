// LAMPS HUNG WHERE THE MAP'S LIGHTS ARE UNSEEN (r_lamps, the modern look under the living light).
//
// A classic map lights its rooms with points in the air nothing shows. Here each gets a lamp of our
// own, bolted to the ceiling over it or the wall beside it (brush/fittings.hpp finds the place and
// moves the light into it, in the renderer's copy of the map alone). The lamps are drawn and no
// more: nothing stands on one, bumps into one or hides behind one, and the server never hears of
// them.
//   read_world          `hang_lamps(scene)`: the places, and the scene's lights moved into them
//   start_models        `lamp_kinds(...)`: the four lamps as model kinds past the server's
//   draw_world          `with_lamps(...)`: the frame's models and the lamps the eye may see
//
// ge:summary Our own lamps hung where a map's lights hang unseen in the air, and drawn there
// ge:keywords r_lamps hung-lamp hang_lamps lamp_kinds with_lamps ceiling-lamp wall-lamp fitting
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
#include "shooters_edge/client/world_models.hpp"

namespace shooters_edge::client {

inline constexpr float kLampGlow = 3;  // a lit glass over the white of the scene: it blooms
inline constexpr const char* kLampSet = "lamps";  // content/models/lamps/
inline constexpr size_t kLampKinds = 4;           // a ceiling's and a wall's, each warm or cold
inline constexpr size_t kLampsDrawn = 64;         // the nearest; the figures keep their room

// Whether caged electric lamps are of `map`'s world: a base (its `worldtype` 2, or tubes and no
// torch), not a castle or a rune temple, whose lights want fire.
bool suits_lamps(const ge::brush::Map& map);

// Finds where the lamps hang in `scene`'s map and moves its lights into them, in the map's copy and
// in Scene::lights. None where the lamps do not suit the
// map. Before sort_scene_lights.
std::vector<ge::brush::LampFitting> hang_lamps(ge::brush::app::Scene& scene);

// Which of the four a fitting is, 0..kLampKinds - 1 (in the order `lamp_kinds` lists them).
size_t lamp_kind_of(const ge::brush::LampFitting& f);

// The lamp of `f` as a thing to draw: `first` the kinds' first (WorldModels::lamp_kinds).
Placed placed_lamp(const ge::brush::LampFitting& f, size_t index, uint32_t first,
                   bool alias_pitch_up);

// `drawn` with the lamps after it that the eye at `eye` (engine m) may see, the nearest
// kLampsDrawn, in `out`, each glass as bright as its light's style is now at `time_s`
// (`styles`: BspDraw::light_styles); `drawn` itself where there are none.
std::span<const Placed> with_lamps(const ge::brush::Map& map,
                                   std::span<const ge::brush::LampFitting> lamps, uint32_t first,
                                   bool alias_pitch_up, const double eye[3],
                                   std::span<const std::string> styles, double time_s,
                                   std::span<const Placed> drawn, std::vector<Placed>& out);

}  // namespace shooters_edge::client
