// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A 46 map as its materials draw it (material_scene.hpp): pictures prepared and the stored light
// lifted, and a stage's numbers on a frame: its colour, its layers' moves, its deforms, the fog
// and light passes.
//
// ge:summary A 46 map's material scene: pictures prepared and a stage's numbers on a frame
// ge:keywords material scene prepare_picture lift_light fill_stage wave_value sine_step
// ge:keywords layer_frame fill_deforms fog-pass light-pass over-parts picmip box-filter q3
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#include "brush/app/material_scene.hpp"

#include <algorithm>

#include "brush/app/lattice_noise.hpp"
#include "brush/app/material_scene_internal.hpp"
#include "core/libm/libm.hpp"

namespace ge::brush::app {

using namespace detail::material_scene;

namespace detail::material_scene {

uint32_t power_at_most(uint32_t n) {
  uint32_t p = 1;
  while (p * 2 <= n) p *= 2;
  return p;
}

// `in` (iw x ih) brought to ow x oh: every new texel the mean of four old ones, picked a quarter
// and three quarters of the way across it each way; sums are shifted down, never rounded.
Texels resample(const Texels& in, uint32_t iw, uint32_t ih, uint32_t ow, uint32_t oh) {
  const uint32_t step = iw * 0x10000u / ow;  // 16.16 old texels a new one
  std::vector<uint32_t> near_col(ow), far_col(ow);
  for (uint32_t x = 0; x < ow; ++x) {
    near_col[x] = std::min((step / 4 + x * step) >> 16, iw - 1);
    far_col[x] = std::min((3 * (step / 4) + x * step) >> 16, iw - 1);
  }
  Texels out(size_t(ow) * oh * 4);
  for (uint32_t y = 0; y < oh; ++y) {
    const auto row_at = [&](double part) {
      return std::min(uint32_t((double(y) + part) * double(ih) / double(oh)), ih - 1);
    };
    const uint8_t* upper = &in[size_t(row_at(0.25)) * iw * 4];
    const uint8_t* lower = &in[size_t(row_at(0.75)) * iw * 4];
    uint8_t* to = &out[size_t(y) * ow * 4];
    for (uint32_t x = 0; x < ow; ++x) {
      const size_t a = size_t(near_col[x]) * 4, b = size_t(far_col[x]) * 4;
      for (size_t c = 0; c < 4; ++c) {
        to[size_t(x) * 4 + c] =
            uint8_t((upper[a + c] + upper[b + c] + lower[a + c] + lower[b + c]) >> 2);
      }
    }
  }
  return out;
}

// `t` (w x h) halved each way where it can be; a line one texel thick is halved along itself.
void halve(Texels& t, uint32_t& w, uint32_t& h) {
  if (w == 1 && h == 1) return;
  const uint32_t nw = w / 2, nh = h / 2;
  if (nw == 0 || nh == 0) {
    const uint32_t n = nw + nh;
    for (uint32_t i = 0; i < n; ++i) {
      for (size_t c = 0; c < 4; ++c) {
        t[size_t(i) * 4 + c] = uint8_t((t[size_t(i) * 8 + c] + t[size_t(i) * 8 + 4 + c]) >> 1);
      }
    }
  } else {
    const size_t row = size_t(w) * 4;
    for (uint32_t y = 0; y < nh; ++y) {
      const uint8_t* from = &t[size_t(y) * 2 * row];
      uint8_t* to = &t[size_t(y) * nw * 4];
      for (uint32_t x = 0; x < nw; ++x) {
        const size_t at = size_t(x) * 8;
        for (size_t c = 0; c < 4; ++c) {
          to[size_t(x) * 4 + c] = uint8_t(
              (from[at + c] + from[at + 4 + c] + from[row + at + c] + from[row + at + 4 + c]) >> 2);
        }
      }
    }
  }
  w = std::max(nw, 1u);
  h = std::max(nh, 1u);
  t.resize(size_t(w) * h * 4);
}

float table_step(Cycle cycle, int step) {
  const int i = step & (kSteps - 1);
  switch (cycle) {
    case Cycle::sine:
      return sine_step(i);
    case Cycle::square:
      return i < kSteps / 2 ? 1.0f : -1.0f;
    case Cycle::saw:
      return float(i) / float(kSteps);
    case Cycle::inverse_saw:
      return 1.0f - float(i) / float(kSteps);
    case Cycle::triangle: {
      const int quarter = kSteps / 4, in_half = i % (kSteps / 2);
      const float up = in_half < quarter ? float(in_half) / float(quarter)
                                         : 1.0f - float(in_half - quarter) / float(quarter);
      return i < kSteps / 2 ? up : -up;
    }
    case Cycle::none:
    case Cycle::noise:
      break;
  }
  return 0;
}

// A place along a wave as a table step: its fraction dropped, toward zero.
int step_of(float place) {
  const float steps = place * float(kSteps);
  if (!(steps > -2.0e9f && steps < 2.0e9f)) return 0;
  return int(steps);
}

float clamped(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

void set_all(float v[4], float to) { v[0] = v[1] = v[2] = v[3] = to; }
void set_rgb(float v[4], float to) { v[0] = v[1] = v[2] = to; }

// A direction's fade with this for a bound has none: its second form (AlphaFrom::normal_z_fade).
constexpr float kFadeNoBound = -1000.0f;

void fill_colour(const Stage& s, float seconds, const MaterialLook& look, const StageEntity* entity,
                 StageRecord* r) {
  const bool scaled = look.light_scale != 1.0f;
  const float dim_white = float(int(255.0f * look.light_scale));
  set_all(r->add, 0);
  set_all(r->sign, 0);
  set_all(r->scale, 1);
  switch (s.colour) {
    case ColourFrom::identity:
      set_all(r->add, 255);
      break;
    case ColourFrom::unset:
    case ColourFrom::identity_lighting:
      set_all(r->add, dim_white);
      break;
    case ColourFrom::exact_vertex:
      set_all(r->sign, 1);
      break;
    case ColourFrom::vertex:
      set_all(r->sign, 1);
      set_rgb(r->scale, look.light_scale);
      break;
    case ColourFrom::one_minus_vertex:
      set_rgb(r->add, 255);
      set_rgb(r->sign, -1);
      set_rgb(r->scale, look.light_scale);
      r->add[3] = 255;
      break;
    case ColourFrom::wave: {
      // A noise wave is a flicker, and brighter than any other: the whole of the display's white.
      const Wave& w = s.colour_wave;
      const float glow =
          w.cycle == Cycle::noise
              ? w.base + noise_at(0, 0, 0, (seconds + w.phase) * w.frequency) * w.amplitude
              : wave_value(w, seconds) * look.light_scale;
      set_rgb(r->add, float(int(255.0f * clamped(glow))));
      r->add[3] = 255;
      break;
    }
    case ColourFrom::entity:  // the map's own entity carries no colour
      for (int c = 0; c < 4 && entity != nullptr; ++c) r->add[c] = float(entity->colour[c]);
      break;
    case ColourFrom::one_minus_entity:
      for (int c = 0; c < 4; ++c)
        r->add[c] = entity != nullptr ? float(255 - entity->colour[c]) : 255;
      break;
    case ColourFrom::diffuse_light:  // and no light of its own; an entity's is at its vertices
      if (entity != nullptr) set_rgb(r->sign, 1);
      r->add[3] = 255;
      break;
    case ColourFrom::constant:
      for (int c = 0; c < 4; ++c) r->add[c] = float(s.constant[c]);
      break;
  }
  const auto alpha = [&](float add, float sign) {
    r->add[3] = add;
    r->sign[3] = sign;
    r->scale[3] = 1;
  };
  switch (s.alpha) {
    case AlphaFrom::as_colour:
      break;
    case AlphaFrom::identity:
      if (s.colour != ColourFrom::identity && (s.colour != ColourFrom::vertex || scaled)) {
        alpha(255, 0);
      }
      break;
    case AlphaFrom::constant:
      alpha(float(s.constant[3]), 0);
      break;
    case AlphaFrom::wave:
      alpha(float(int(255.0f * clamped(wave_value(s.alpha_wave, seconds)))), 0);
      break;
    case AlphaFrom::specular_light:
      r->alpha_mode = 1;
      break;
    case AlphaFrom::entity:
      alpha(entity != nullptr ? float(entity->colour[3]) : 0, 0);
      break;
    case AlphaFrom::one_minus_entity:
      alpha(entity != nullptr ? float(255 - entity->colour[3]) : 255, 0);
      break;
    case AlphaFrom::vertex:
      alpha(0, 1);
      break;
    case AlphaFrom::one_minus_vertex:
      alpha(255, -1);
      break;
    case AlphaFrom::portal:
      r->alpha_mode = 2;
      break;
    case AlphaFrom::normal_z_fade: {
      // By the vertex's direction: of the peak, or of the entity's own alpha alone where the
      // bounds are marked out of reach.
      const bool by_entity = s.fade_low <= kFadeNoBound || s.fade_high <= kFadeNoBound;
      const float own = entity != nullptr ? float(entity->colour[3]) : 255.0f;
      alpha(by_entity ? own : own * clamped(s.fade_alpha), 0);
      r->alpha_mode = by_entity ? 4 : 3;
      std::copy_n(entity != nullptr ? entity->rise : StageEntity{}.rise, 3, r->rise);
      r->rise[3] = s.fade_high;
      break;
    }
  }
}

StageMove affine(float m0, float m1, float m2, float m3, float sx, float sy) {
  StageMove out;
  out.kind = 1;
  out.m[0] = m0, out.m[1] = m1, out.m[2] = m2, out.m[3] = m3;
  out.shift[0] = sx, out.shift[1] = sy;
  return out;
}

void fill_layer(const Layer& layer, float seconds, StageLayer* out) {
  switch (layer.coords) {
    case CoordsFrom::unset:
    case CoordsFrom::texture:
      out->coords = 1;
      break;
    case CoordsFrom::lightmap:
      out->coords = 2;
      break;
    case CoordsFrom::environment:
    case CoordsFrom::fire_rise_environment:  // seen from the eye until the renderer turns it
      out->coords = 3;
      break;
    case CoordsFrom::vector:
      out->coords = 4;
      break;
  }
  for (int k = 0; k < 3; ++k) {
    out->s_axis[k] = layer.vectors[0][k];
    out->t_axis[k] = layer.vectors[1][k];
  }
  int n = 0;
  for (const CoordMove& move : layer.moves) {
    if (n == 4 || move.kind == MoveKind::none) break;  // a move that did not read ends them
    StageMove& to = out->moves[n++];
    switch (move.kind) {
      case MoveKind::none:
      case MoveKind::entity_translate:  // the map's own entity slides nothing
        to = affine(1, 0, 0, 1, 0, 0);
        break;
      case MoveKind::transform:
        to = affine(move.matrix[0][0], move.matrix[0][1], move.matrix[1][0], move.matrix[1][1],
                    move.translate[0], move.translate[1]);
        break;
      case MoveKind::scale:
        to = affine(move.scale[0], 0, 0, move.scale[1], 0, 0);
        break;
      case MoveKind::swap:  // s from t, t from 1 - s
        to = affine(0, -1, 1, 0, 0, 1);
        break;
      case MoveKind::scroll: {
        // Whole turns are dropped so the coordinates stay small.
        const float s = move.scroll[0] * seconds, t = move.scroll[1] * seconds;
        to = affine(1, 0, 0, 1, s - std::floor(s), t - std::floor(t));
        break;
      }
      case MoveKind::stretch: {
        const float p = 1.0f / wave_value(move.wave, seconds);
        to = affine(p, 0, 0, p, 0.5f - 0.5f * p, 0.5f - 0.5f * p);
        break;
      }
      case MoveKind::rotate: {
        // Clockwise about the picture's middle; the angle read off the sine table.
        const float turned = -move.rotate_speed * seconds * (float(kSteps) / 360.0f);
        const int at = std::fabs(turned) < 2.0e9f ? int(turned) : 0;
        const float sn = sine_step(at), cs = sine_step(at + kSteps / 4);
        to = affine(cs, sn, -sn, cs, 0.5f - 0.5f * cs + 0.5f * sn, 0.5f - 0.5f * sn - 0.5f * cs);
        break;
      }
      case MoveKind::turbulence:
        to.kind = 2;
        to.m[0] = move.wave.amplitude;
        to.m[1] = move.wave.phase + seconds * move.wave.frequency;
        break;
    }
  }
}

// The scene under construction: the pictures by what was asked of them, the materials by how a
// texture is lit.
// A prepared picture's key: its name and what was asked of it.

}  // namespace detail::material_scene

namespace detail::material_scene {

void fill_deforms(const Material& m, float seconds, StageRecord* r) {
  for (size_t i = 0; i < m.deforms.size() && i < 3; ++i) {
    const Deform& d = m.deforms[i];
    StageDeform& to = r->deforms[i];
    switch (d.kind) {
      case DeformKind::wave:
        to.kind = d.along_rise == 0 ? 1 : 5;
        to.down = d.along_rise < 0 ? 1 : 0;
        if (to.kind == 5 && r->rise[0] == 0 && r->rise[1] == 0 && r->rise[2] == 0)
          std::copy_n(StageEntity{}.rise, 3, r->rise);  // no entity's: straight up
        to.cycle = uint32_t(d.wave.cycle);
        to.v[0] = d.wave.base;
        to.v[1] = d.wave.amplitude;
        to.v[2] = d.wave.phase;
        // A wave that never runs moves every vertex alike.
        to.v[3] = d.wave.frequency == 0 ? 0 : d.spread;
        to.turn = seconds * d.wave.frequency;
        break;
      case DeformKind::move: {
        const float by = wave_value(d.wave, seconds);
        to.kind = 2;
        for (int k = 0; k < 3; ++k) to.v[k] = d.move[k] * by;
        break;
      }
      case DeformKind::bulge:
        to.kind = 3;
        to.v[0] = d.bulge_width;
        to.v[1] = d.bulge_height;
        to.v[2] = seconds * d.bulge_speed;
        break;
      case DeformKind::normals:
        to.kind = 4;
        to.v[0] = d.wave.amplitude;
        to.v[1] = seconds * d.wave.frequency;
        break;
      case DeformKind::none:
      case DeformKind::projection_shadow:
      case DeformKind::autosprite:
      case DeformKind::autosprite2:
      case DeformKind::text:
        break;
    }
  }
}

}  // namespace detail::material_scene

void brighten_picture(std::span<uint8_t> rgba, float gamma) {
  if (gamma == 1) return;
  const double power = 1.0 / double(std::clamp(gamma, 0.5f, 3.0f));
  std::array<uint8_t, 256> to;
  for (size_t c = 0; c < to.size(); ++c) {
    to[c] = uint8_t(std::lround(255.0 * core::libm::pow(double(c) / 255.0, power)));
  }
  for (size_t i = 0; i + 3 < rgba.size(); i += 4) {
    for (size_t k = 0; k < 3; ++k) rgba[i + k] = to[rgba[i + k]];
  }
}

ScenePicture prepare_picture(const assets::Image& src, bool mipmaps, bool picmip,
                             const MaterialLook& look) {
  ScenePicture out;
  out.mipmaps = mipmaps;
  if (src.width <= 0 || src.height <= 0 ||
      src.rgba.size() < size_t(src.width) * size_t(src.height) * 4) {
    return out;
  }
  auto w = uint32_t(src.width), h = uint32_t(src.height);
  Texels texels(src.rgba.begin(), src.rgba.begin() + ptrdiff_t(size_t(w) * h * 4));
  const uint32_t pw = power_at_most(w), ph = power_at_most(h);
  if (pw != w || ph != h) {
    texels = resample(texels, w, h, pw, ph);
    w = pw;
    h = ph;
  }
  uint32_t want_w = w, want_h = h;
  if (picmip && look.picmip > 0) {
    want_w >>= std::min(look.picmip, 31);
    want_h >>= std::min(look.picmip, 31);
  }
  want_w = std::max(want_w, 1u);
  want_h = std::max(want_h, 1u);
  while (want_w > look.most_side || want_h > look.most_side) {
    want_w = std::max(want_w / 2, 1u);
    want_h = std::max(want_h / 2, 1u);
  }
  const bool shrunk = w > want_w || h > want_h;
  while (w > want_w || h > want_h) halve(texels, w, h);
  if (mipmaps || shrunk) brighten_picture(texels, look.picture_gamma);
  out.width = w;
  out.height = h;
  out.levels.push_back(texels);
  while (mipmaps && (w > 1 || h > 1)) {
    halve(texels, w, h);
    out.levels.push_back(texels);
  }
  return out;
}

void lift_light(const uint8_t in[3], int bits, uint8_t out[3]) {
  const int shift = std::clamp(bits, 0, 8);
  int c[3] = {in[0] << shift, in[1] << shift, in[2] << shift};
  const int most = std::max({c[0], c[1], c[2]});
  if (most > 255) {
    for (int& v : c) v = v * 255 / most;
  }
  for (int k = 0; k < 3; ++k) out[k] = uint8_t(c[k]);
}

void grey_light(float rgb[3]) { rgb[0] = rgb[1] = rgb[2] = std::max({rgb[0], rgb[1], rgb[2]}); }

void grey_light(uint8_t rgb[3]) { rgb[0] = rgb[1] = rgb[2] = std::max({rgb[0], rgb[1], rgb[2]}); }

float sine_step(int i) {
  // The last step closes the circle: 1023 steps span the whole turn.
  const float degrees = float(i & (kSteps - 1)) * 360.0f / float(kSteps - 1);
  return float(core::libm::sin(double(degrees) * 3.14159265358979323846 / 180.0));
}

float wave_value(const Wave& w, float seconds) {
  if (w.cycle == Cycle::none || w.cycle == Cycle::noise) return w.base;
  return w.base + table_step(w.cycle, step_of(w.phase + seconds * w.frequency)) * w.amplitude;
}

int layer_frame(const Layer& layer, float seconds) {
  const int frames = std::min(layer.animated, int(layer.frames.size()));
  if (frames < 2) return 0;
  // Timed off the wave tables' steps, so a frame changes with a wave of the same frequency.
  const int at = step_of(seconds * layer.frames_per_second) >> 10;
  return at < 0 ? 0 : at % frames;
}

void place_record(const float eye[3], const ScenePlace* place, StageRecord* record) {
  const ScenePlace world;
  const ScenePlace& at = place != nullptr ? *place : world;
  const float from[3] = {eye[0] - at.origin[0], eye[1] - at.origin[1], eye[2] - at.origin[2]};
  for (int row = 0; row < 3; ++row) {
    for (int k = 0; k < 3; ++k) record->place[row][k] = at.axis[k][row];
    record->place[row][3] = at.origin[row];
    record->eye[row] = dot3(from, at.axis[row]);
  }
  record->eye[3] = 1;
}

void keep_deforms(const Material& m, float seconds, StageRecord* record) {
  fill_deforms(m, material_seconds(m, seconds), record);
}

StageRecord fill_fog_pass(const Material& m, const SceneFog& volume, const StageFog& fog,
                          float seconds) {
  StageRecord r;
  seconds = material_seconds(m, seconds);
  set_all(r.sign, 0);
  for (int k = 0; k < 3; ++k) r.add[k] = volume.colour[k];
  r.add[3] = 255;
  r.fog = fog;
  r.fog.fade = 0;
  r.layers[0].coords = 5;
  fill_deforms(m, seconds, &r);
  return r;
}

StageRecord fill_light_pass(const Material& m, float seconds, const float at[3], float radius,
                            const float colour[3]) {
  StageRecord r;
  seconds = material_seconds(m, seconds);
  set_all(r.sign, 0);
  for (int k = 0; k < 3; ++k) r.add[k] = colour[k] * 255.0f;
  r.add[3] = 255;
  r.light = 1;
  r.layers[0].coords = 6;
  std::copy_n(at, 3, r.layers[0].s_axis);
  r.layers[0].s_axis[3] = radius;
  fill_deforms(m, seconds, &r);
  return r;
}

StageRecord fill_stage(const Material& m, int stage, float seconds, const MaterialLook& look,
                       const StageFog* fog, const StageEntity* entity) {
  StageRecord r;
  if (stage < 0 || size_t(stage) >= m.stages.size()) return r;
  seconds = material_seconds(m, seconds);
  const Stage& s = m.stages[size_t(stage)];
  fill_colour(s, seconds, look, entity, &r);
  if (entity != nullptr) std::copy_n(entity->rise, 3, r.rise);
  fill_deforms(m, seconds, &r);
  if (fog != nullptr) {
    r.fog = *fog;
    r.fog.fade = uint32_t(s.fog_fade);
  }
  r.alpha_test = uint32_t(s.alpha_test);
  r.range = s.alpha == AlphaFrom::normal_z_fade ? s.fade_low : m.portal_range;
  fill_layer(s.layers[0], seconds, &r.layers[0]);
  if (stage == 0 && m.combine != Combine::none) {
    r.combine = uint32_t(m.combine);
    fill_layer(s.layers[1], seconds, &r.layers[1]);
  }
  return r;
}

int over_parts(const Stage& stage, OverPart out[2]) {
  // The frame's alpha reads 1, so a factor of it is one or nothing.
  const auto plain = [](Factor f, Factor unset) {
    switch (f) {
      case Factor::unset:
        return unset;
      case Factor::dst_alpha:
        return Factor::one;
      case Factor::one_minus_dst_alpha:
      case Factor::src_alpha_saturate:
        return Factor::zero;
      default:
        return f;
    }
  };
  const Factor src = plain(stage.src, Factor::one), dst = plain(stage.dst, Factor::zero);
  const bool scales_frame =
      src == Factor::zero || src == Factor::dst_colour || src == Factor::one_minus_dst_colour;
  const bool dst_reads_colour = dst == Factor::src_colour || dst == Factor::one_minus_src_colour;
  const OverColour as_factor =
      dst == Factor::one_minus_src_colour ? OverColour::factor_left : OverColour::factor;
  if (scales_frame) {
    out[0] = {src, dst, as_factor};
    return 1;
  }
  if (!dst_reads_colour) {
    const bool adds = dst == Factor::one && (src == Factor::one || src == Factor::src_alpha);
    if (!adds) {
      out[0] = {src, dst, OverColour::light};
      return 1;
    }
    out[0] = {Factor::dst_colour, Factor::one,
              src == Factor::one ? OverColour::lift : OverColour::lift_alpha};
    out[1] = {src, dst, OverColour::light};
    return 2;
  }
  out[0] = {Factor::zero, dst, as_factor};
  out[1] = {src, Factor::one, OverColour::light};
  return 2;
}

bool dimmed_after(const Material& m, int stage) {
  // A stage drawn where the depth is equal multiplies only what wrote it: a cut-out ring's
  // lightmap leaves the glow round the ring as it is.
  bool wrote = false;
  for (int i = 0; i <= stage; ++i) {
    const Stage& s = m.stages[size_t(i)];
    wrote = wrote || (s.depth_write && s.alpha_test == AlphaTest::none);
  }
  for (int i = stage + 1; i < m.drawn(); ++i) {
    OverPart parts[2];
    over_parts(m.stages[size_t(i)], parts);
    const Stage& s = m.stages[size_t(i)];
    if (s.detail || (s.depth == DepthTest::equal && !wrote)) continue;
    if (parts[0].colour == OverColour::factor) return true;
  }
  return false;
}

bool held_after(const Material& m, int stage) {
  const auto adds = [&](int i) {
    OverPart parts[2];
    return over_parts(m.stages[size_t(i)], parts) == 2 && parts[0].colour != OverColour::factor &&
           parts[0].colour != OverColour::factor_left;
  };
  if (!adds(stage) || dimmed_after(m, stage)) return false;
  int before = 0;
  for (int i = 0; i < stage; ++i) {
    OverPart parts[2];
    const int count = over_parts(m.stages[size_t(i)], parts);
    before += parts[count - 1].colour == OverColour::light ? 1 : 0;
  }
  for (int i = stage + 1; i < m.drawn(); ++i)
    if (adds(i)) return false;
  return before > 0;
}

namespace {

// `m` is one picture that no light of the map falls on, blended by its alpha over `dst` of what
// is there.
bool one_unlit(const Material& m, Factor dst) {
  if (m.refused() || m.sky || m.drawn() != 1) return false;
  const Stage& only = m.stages[0];
  if (only.src != Factor::src_alpha || only.dst != dst) return false;
  if (only.depth_write || only.alpha_test != AlphaTest::none) return false;
  for (const Layer& layer : only.layers)
    if (layer.lightmap || (!layer.frames.empty() && layer.frames[0].kind == PictureKind::lightmap))
      return false;
  return true;
}

}  // namespace

bool is_mist(const Material& m) { return one_unlit(m, Factor::one_minus_src_alpha); }
bool is_haze(const Material& m) { return one_unlit(m, Factor::one); }

bool clouds_over_sky(const Material& m) {
  if (m.refused() || !m.sky || m.drawn() != 2 || m.combine != Combine::none) return false;
  const Stage &under = m.stages[0], &over = m.stages[1];
  for (const Stage* s : {&under, &over})
    if (s->alpha_test != AlphaTest::none) return false;
  OverPart part[2];
  if (over_parts(under, part) != 1 || part[0].src != Factor::one || part[0].dst != Factor::zero)
    return false;
  return over.src == Factor::src_alpha && over.dst == Factor::one_minus_src_alpha;
}

}  // namespace ge::brush::app
