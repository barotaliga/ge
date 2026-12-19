// Quake III Arena's 2D material stages drawn by its art's clock (q3_hud_stages.hpp).
//
// ge:summary Quake III Arena's 2D material stages: the shared stages drawn by its art's clock
// ge:keywords q3 hud menu stages q3_draw_stages
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_stages_test.cpp
#include "shooters_edge/q3/client/q3_hud_stages.hpp"

#include "shooters_edge/q3/client/q3_hud_draw.hpp"

namespace shooters_edge::client {

void q3_draw_stages(ge::ui::DrawList& dl, const Q3HudArt& art, const Q3HudPicture& pic,
                    ge::ui::Rect rect, float s1, float t1, float s2, float t2, ge::ui::Color tint) {
  ge::gen3::draw_stages(dl, pic.stages, art.seconds, art.white_gain, rect, s1, t1, s2, t2, tint);
}

}  // namespace shooters_edge::client
