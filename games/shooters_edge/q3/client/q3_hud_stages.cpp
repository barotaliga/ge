// A 2D material's stages drawn as layered boxes (q3_hud_stages.hpp).
//
// ge:summary A Quake III 2D material's stages drawn as layered boxes: blends, waves, slides, turns
// ge:keywords q3 hud menu stages layers blendfunc rgbgen wave tcmod scroll rotate clampmap
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_stages_test.cpp
#include "shooters_edge/q3/client/q3_hud_stages.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "shooters_edge/q3/client/q3_hud_draw.hpp"

namespace shooters_edge::client {

namespace {

namespace br = ge::brush;
namespace ui = ge::ui;

constexpr double kPi = 3.14159265358979323846;
constexpr float kRadians = static_cast<float>(kPi / 180);
// A turned picture that repeats is drawn this much wider each way than its square, so its turn
// never shows a corner of the box (the diagonal of a square over its side, and a little).
constexpr float kTurnReach = 1.42F;

std::optional<ui::BlendFactor> factor_of(br::Factor f) {
  switch (f) {
    case br::Factor::zero:
      return ui::BlendFactor::zero;
    case br::Factor::one:
      return ui::BlendFactor::one;
    case br::Factor::dst_colour:
      return ui::BlendFactor::dst_color;
    case br::Factor::one_minus_dst_colour:
      return ui::BlendFactor::one_minus_dst_color;
    case br::Factor::src_colour:
      return ui::BlendFactor::src_color;
    case br::Factor::one_minus_src_colour:
      return ui::BlendFactor::one_minus_src_color;
    case br::Factor::src_alpha:
      return ui::BlendFactor::src_alpha;
    case br::Factor::one_minus_src_alpha:
      return ui::BlendFactor::one_minus_src_alpha;
    case br::Factor::dst_alpha:
      return ui::BlendFactor::dst_alpha;
    case br::Factor::one_minus_dst_alpha:
      return ui::BlendFactor::one_minus_dst_alpha;
    case br::Factor::unset:
    case br::Factor::src_alpha_saturate:
      break;
  }
  return std::nullopt;
}

// Whether the mode scales what is below rather than painting over or onto it: its colour is read
// before the screen's lift.
bool scales_below(ui::Blend b) {
  return b == ui::Blend::multiply || b == ui::Blend::multiply_inverse || b == ui::Blend::modulate2x;
}

float clamp01(float v) { return std::clamp(v, 0.0F, 1.0F); }

// The stage's colour, where 1 is the screen's own white.
ui::Color colour_of(const Q3HudStage& s, ui::Color tint, float gain, double seconds) {
  float c[3] = {1, 1, 1};
  bool by_tint = false;
  switch (s.colour) {
    case br::ColourFrom::identity:
      c[0] = c[1] = c[2] = gain;
      break;
    case br::ColourFrom::wave:
      c[0] = c[1] = c[2] = clamp01(q3_wave_at(s.colour_wave, seconds));
      break;
    case br::ColourFrom::constant:
      for (int i = 0; i < 3; ++i) c[i] = s.constant[i] * gain;
      break;
    case br::ColourFrom::vertex:
    case br::ColourFrom::exact_vertex:
      c[0] = tint.r, c[1] = tint.g, c[2] = tint.b;
      by_tint = true;
      break;
    default:  // the default light, and what a flat picture has no use for (the entity, the light)
      break;
  }
  float a = 1;
  switch (s.alpha) {
    case br::AlphaFrom::wave:
      a = clamp01(q3_wave_at(s.alpha_wave, seconds));
      break;
    case br::AlphaFrom::constant:
      a = s.constant[3];
      break;
    case br::AlphaFrom::vertex:
      a = tint.a;
      break;
    case br::AlphaFrom::identity:
    case br::AlphaFrom::as_colour:
      if (by_tint) a = tint.a;
      break;
    default:
      break;
  }
  if (scales_below(s.blend))
    for (float& v : c) v /= gain;
  return {c[0], c[1], c[2], a};
}

}  // namespace

std::optional<ui::Blend> q3_stage_blend(br::Factor src, br::Factor dst) {
  if (src == br::Factor::unset && dst == br::Factor::unset) return ui::Blend::over;
  const std::optional<ui::BlendFactor> s = factor_of(src), d = factor_of(dst);
  if (!s || !d) return std::nullopt;
  return ui::blend_from_factors(*s, *d);
}

bool q3_material_layered(const br::Material& m) {
  int drawn = 0;
  for (const br::Stage& st : m.stages) {
    if (!st.active) break;
    ++drawn;
    const std::optional<ui::Blend> b = q3_stage_blend(st.src, st.dst);
    if (b && *b != ui::Blend::over && *b != ui::Blend::add && *b != ui::Blend::plus) return true;
    if (!st.layers[0].moves.empty() || st.colour == br::ColourFrom::wave ||
        st.alpha == br::AlphaFrom::wave)
      return true;
  }
  return drawn > 1;
}

float q3_wave_at(const br::Wave& w, double seconds) {
  const double turns = w.phase + seconds * w.frequency;
  const auto f = static_cast<float>(turns - std::floor(turns));
  float v = 0;
  switch (w.cycle) {
    case br::Cycle::sine:
      v = static_cast<float>(ge::core::libm::sin(turns * 2 * kPi));
      break;
    case br::Cycle::square:
      v = f < 0.5F ? 1.0F : -1.0F;
      break;
    case br::Cycle::triangle:  // up from 0 to 1, down through 0 to -1, back to 0
      v = f < 0.25F ? 4 * f : f < 0.75F ? 2 - 4 * f : 4 * f - 4;
      break;
    case br::Cycle::saw:
      v = f;
      break;
    case br::Cycle::inverse_saw:
      v = 1 - f;
      break;
    case br::Cycle::none:
    case br::Cycle::noise:
      break;
  }
  return w.base + w.amplitude * v;
}

void q3_draw_stages(ui::DrawList& dl, const Q3HudArt& art, const Q3HudPicture& pic, ui::Rect rect,
                    float s1, float t1, float s2, float t2, ui::Color tint) {
  dl.push_clip(rect);
  for (const Q3HudStage& s : pic.stages) {
    if (s.image.empty()) continue;
    // The picture's corners moved: each slide and scale in its order, a turn kept for the box.
    float a[2] = {1, 1}, b[2] = {0, 0};
    float turn_deg = 0;
    for (const br::CoordMove& mv : s.moves) {
      switch (mv.kind) {
        case br::MoveKind::scroll:
          for (int i = 0; i < 2; ++i) {
            const double moved = static_cast<double>(mv.scroll[i]) * art.seconds;
            b[i] += static_cast<float>(moved - std::floor(moved));
          }
          break;
        case br::MoveKind::scale:
          for (int i = 0; i < 2; ++i) a[i] *= mv.scale[i], b[i] *= mv.scale[i];
          break;
        case br::MoveKind::stretch: {
          const float v = q3_wave_at(mv.wave, art.seconds);
          const float p = v != 0 ? 1 / v : 1;
          for (int i = 0; i < 2; ++i) a[i] *= p, b[i] = (b[i] - 0.5F) * p + 0.5F;
          break;
        }
        case br::MoveKind::rotate:
          turn_deg += static_cast<float>(static_cast<double>(mv.rotate_speed) * art.seconds);
          break;
        default:  // a wobble or a free transform: the picture held still
          break;
      }
    }
    const auto iw = static_cast<float>(s.image.width), ih = static_cast<float>(s.image.height);
    ui::Box box;
    box.rect = rect;
    box.image = &s.image;
    box.uv = {(a[0] * s1 + b[0]) * iw, (a[1] * t1 + b[1]) * ih, a[0] * (s2 - s1) * iw,
              a[1] * (t2 - t1) * ih};
    box.tile = !s.clamp;
    box.feather = 0;
    box.blend = s.blend;
    box.fill = ui::solid(colour_of(s, tint, art.white_gain, art.seconds));
    if (turn_deg != 0) {
      box.rotation = std::fmod(turn_deg, 360.0F) * kRadians;
      if (!s.clamp) {  // wider, the same picture per pixel, so its turn covers the square
        const float grow = (kTurnReach - 1) / 2;
        box.rect = {rect.x - rect.w * grow, rect.y - rect.h * grow, rect.w * kTurnReach,
                    rect.h * kTurnReach};
        box.uv = {box.uv.x - box.uv.w * grow, box.uv.y - box.uv.h * grow, box.uv.w * kTurnReach,
                  box.uv.h * kTurnReach};
      }
    }
    dl.box(box);
  }
  dl.pop_clip();
}

}  // namespace shooters_edge::client
