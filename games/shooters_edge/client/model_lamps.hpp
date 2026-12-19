// THE MAP'S LAMPS ON A MODEL (the modern look): a model is lit from the way its light really comes,
// so it shades itself. The classic rule lights every model from one made-up way (above and a
// little toward the eye: a face turned to the player is never black) at a fixed split of its floor
// light (most of it from every side), so a box beside a torch is as lit on the side away from the
// torch as on the side toward it, while the floor round it shows the shadow it throws.
//
// - THE LAMPS (`lamps_on_model`): the frame's lights that throw the figures' shadows
//   (bsp_draw's frame_lights with `more.z` 1; a moment's light, `info.z` 1, and a physical one,
//   `colour.w` 1, are the dynamic lights' own path and left out), each within its reach of the
//   model's middle and with no wall between (`clear`), weighed by what it gives there in the
//   classic's rule: its value less the distance (a luxel's byte over 255, the floor probe's units;
//   the light ends at its reach over 1.5), tinted as the world weighs a figure's shadow. Their sum
//   over the floor light is the SHARE the lamps give straight (at most kLampMost: the room's bounce
//   is always some of it), and their pull, each by its weight, the WAY it comes from.
// - THE SHADE (`shade_by_lamps`): of the light `l` (a channel each), the lamps' share leaves the
//   classic split and becomes kLampBounce of it from every side (the light bounced off the room
//   round the model, as a figure's shadow on the floor keeps: bsp.wgsl's kShadowBounce) and the
//   rest from the lamps' way, so the lit side is as bright as before and the side turned away
//   keeps only the bounce. The two ways (the classic's for what is left of it, the lamps') are
//   added as vectors; their sum's length is the shade, its direction the one the model is lit
//   from.
// - ITS OWN SHADOW (`ModelShade::self_shadow`): the share of that shade the lamps give, which a
//   part of the model loses where another part stands between it and them (render/morph's
//   `MorphDraw::self_shadow`); what is left of the classic's way is light from no one place.
//
// The classic looks never come here: they light the models as the games did.
//
// ge:summary The map's lamps on a model: the share and the way of its light, the self-shading split
// ge:keywords model-light self-shadow self-shading lamps_on_model shade_by_lamps shade-direction
// ge:keywords attached-shadow cast-self-shadow part-on-part figure-light morph-light lamp-share
// ge:keywords bounce modern-look
// ge:skill render shooter
// ge:test tests/shooters_edge_model_lamps_test.cpp
#pragma once

#include <functional>
#include <span>

#include "brush/app/light_grid.hpp"

namespace shooters_edge::client {

inline constexpr double kLampMost = 0.85;    // the lamps' most share of a model's light
inline constexpr double kLampBounce = 0.35;  // of the lamps' light, back from every side

struct LampsOnModel {
  double share = 0;              // of the model's floor light, 0..kLampMost
  double toward[3] = {0, 0, 0};  // the unit way to the lamps (engine axes); 0 when share is 0
};

// Whether the line from the lamp at `lamp` to the model at `model` (engine metres) is clear.
using LampClear = std::function<bool(const double lamp[3], const double model[3])>;

// The lamps' share of the light at the model's middle `mid` (engine metres) and their way, given
// its floor light `floor_light` (the probe's units, the channels' mean).
LampsOnModel lamps_on_model(std::span<const ge::brush::app::GpuLight> lamps, const double mid[3],
                            double floor_light, const LampClear& clear);

struct ModelShade {
  float ambient[3] = {0, 0, 0};  // from every side, a channel each
  float shade[3] = {0, 0, 0};    // from `dir`
  float dir[3] = {0, 1, 0};      // unit, engine axes
  float self_shadow = 0;         // of `shade`, the lamps' part: lost where a part hides another
};

// The model's shade with the lamps' share `on` taken from the classic split: `l` its light a
// channel, `ambient_share` and `shade_share` the classic's split of it, `classic_dir` the classic's
// way (unit). With no share, the classic's shade unchanged.
ModelShade shade_by_lamps(const LampsOnModel& on, const float l[3], float ambient_share,
                          float shade_share, const float classic_dir[3]);

}  // namespace shooters_edge::client
