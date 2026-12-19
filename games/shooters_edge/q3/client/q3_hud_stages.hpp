// QUAKE III ARENA'S 2D PICTURES OF SEVERAL LAYERS: a menu or HUD material whose script lays more
// than one picture, or moves or pulses its one, drawn stage by stage by the third generation's
// kit (gen3/stages.hpp: blends, colours, moves, time); these are the game's names for it and its
// art's clock and white.
//
// ge:summary Quake III Arena's 2D material stages: the shared stages drawn by its art's clock
// ge:keywords q3 hud menu stages layers q3_stage_blend q3_material_layered q3_wave_at alias
// ge:keywords q3_draw_stages
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_stages_test.cpp
#pragma once

#include <optional>

#include "brush/material.hpp"
#include "gen3/stages.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

struct Q3HudArt;
struct Q3HudPicture;

using Q3HudStage = ge::gen3::Stage;

inline std::optional<ge::ui::Blend> q3_stage_blend(ge::brush::Factor src, ge::brush::Factor dst) {
  return ge::gen3::stage_blend(src, dst);
}
inline bool q3_material_layered(const ge::brush::Material& m) {
  return ge::gen3::material_layered(m);
}
inline float q3_wave_at(const ge::brush::Wave& w, double seconds) {
  return ge::gen3::wave_at(w, seconds);
}

// `pic`'s stages over `rect`, its picture's share `s1,t1`-`s2,t2` (0 to 1), `tint` the caller's
// colour, at `art.seconds` and lit by `art.white_gain`.
void q3_draw_stages(ge::ui::DrawList& dl, const Q3HudArt& art, const Q3HudPicture& pic,
                    ge::ui::Rect rect, float s1, float t1, float s2, float t2, ge::ui::Color tint);

}  // namespace shooters_edge::client
