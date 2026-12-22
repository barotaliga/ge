// A material as text (material.hpp's `material_text`): one line for the material, one for each
// thing it sets, one a stage and one a layer, every number as nine significant digits. The
// lines are what tests hold, what the labs and the brush tool print, and what a comparison of
// two readers is made over, so a field added to `Material` is added here.
//
// ge:summary A material printed as fixed lines: sort, flags, sky, fog, deforms, stages, layers
// ge:keywords material material_text dump print stage layer blend text
// ge:skill brush
// ge:test tests/brush_material_test.cpp
#include <cstdio>
#include <string>

#include "brush/material.hpp"

namespace ge::brush {

namespace {

constexpr const char* kCycles[] = {
    "none", "sin", "square", "triangle", "sawtooth", "inversesawtooth", "noise"};
constexpr const char* kFactors[] = {"unset",
                                    "zero",
                                    "one",
                                    "dst_colour",
                                    "one_minus_dst_colour",
                                    "src_colour",
                                    "one_minus_src_colour",
                                    "src_alpha",
                                    "one_minus_src_alpha",
                                    "dst_alpha",
                                    "one_minus_dst_alpha",
                                    "src_alpha_saturate"};
constexpr const char* kAlphaTests[] = {"none", "above_0", "below_128", "from_128"};
constexpr const char* kColours[] = {
    "unset",  "identity_lighting", "identity", "entity",        "one_minus_entity", "exact_vertex",
    "vertex", "one_minus_vertex",  "wave",     "diffuse_light", "constant"};
constexpr const char* kAlphas[] = {
    "identity",       "as_colour", "entity", "one_minus_entity", "vertex",       "one_minus_vertex",
    "specular_light", "wave",      "portal", "constant",         "normal_z_fade"};
constexpr const char* kCoords[] = {"unset",       "lightmap", "texture",
                                   "environment", "vector",   "fire_rise_environment"};
constexpr const char* kMoves[] = {"none",    "transform", "turbulence",       "scroll", "scale",
                                  "stretch", "rotate",    "entity_translate", "swap"};
constexpr const char* kPictures[] = {"file",  "white",    "lightmap",
                                     "video", "stand_in", "dynamic_light"};
constexpr const char* kFades[] = {"none", "colour", "colour_and_alpha", "alpha"};
constexpr const char* kCombines[] = {"none", "modulate", "add"};
constexpr const char* kDeforms[] = {"none",       "wave",        "normals",
                                    "bulge",      "move",        "projection_shadow",
                                    "autosprite", "autosprite2", "text"};
constexpr const char* kCulls[] = {"front", "back", "none"};
constexpr const char* kFogPasses[] = {"none", "equal", "not_behind"};

template <class E, size_t N>
const char* name_of(E value, const char* const (&names)[N]) {
  const auto i = size_t(value);
  return i < N ? names[i] : "?";
}

struct Out {
  std::string text;
  Out& operator<<(std::string_view s) {
    text.append(s);
    return *this;
  }
  Out& operator<<(float v) {
    char buf[40];
    std::snprintf(buf, sizeof buf, "%.9g", double(v));
    text.append(buf);
    return *this;
  }
  Out& operator<<(int v) {
    text.append(std::to_string(v));
    return *this;
  }
  Out& hex(uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "0x%x", v);
    text.append(buf);
    return *this;
  }
};

void wave(Out& o, const Wave& w) {
  o << name_of(w.cycle, kCycles) << " " << w.base << " " << w.amplitude << " " << w.phase << " "
    << w.frequency;
}

void move(Out& o, const CoordMove& m) {
  o << name_of(m.kind, kMoves);
  switch (m.kind) {
    case MoveKind::none:
    case MoveKind::entity_translate:
    case MoveKind::swap:
      break;
    case MoveKind::transform:
      o << " " << m.matrix[0][0] << " " << m.matrix[0][1] << " " << m.matrix[1][0] << " "
        << m.matrix[1][1] << " " << m.translate[0] << " " << m.translate[1];
      break;
    case MoveKind::turbulence:
      o << " " << m.wave.base << " " << m.wave.amplitude << " " << m.wave.phase << " "
        << m.wave.frequency;
      break;
    case MoveKind::scroll:
      o << " " << m.scroll[0] << " " << m.scroll[1];
      break;
    case MoveKind::scale:
      o << " " << m.scale[0] << " " << m.scale[1];
      break;
    case MoveKind::stretch:
      o << " ";
      wave(o, m.wave);
      break;
    case MoveKind::rotate:
      o << " " << m.rotate_speed;
      break;
  }
}

void layer(Out& o, int index, const Layer& l) {
  o << "    layer " << index << ":";
  if (l.animated > 1) o << " animated " << l.animated << " at " << l.frames_per_second << " fps";
  const size_t shown = l.animated > 1 ? size_t(l.animated) : 1;
  for (size_t i = 0; i < shown && i < l.frames.size(); ++i) {
    const Picture& p = l.frames[i];
    o << " " << name_of(p.kind, kPictures);
    if (p.kind == PictureKind::video) o << " " << p.name;
    if (p.kind != PictureKind::file) continue;
    o << " " << p.name << (p.clamp ? " clamp" : " repeat") << (p.mipmaps ? "" : " no-mipmaps")
      << (p.picmip ? "" : " no-picmip") << (p.picmip2 ? " picmip2" : "");
  }
  o << "; coords " << name_of(l.coords, kCoords);
  if (l.coords == CoordsFrom::vector)
    for (const auto& v : l.vectors) o << " ( " << v[0] << " " << v[1] << " " << v[2] << " )";
  if (l.lightmap) o << "; the lightmap layer";
  for (const CoordMove& m : l.moves) {
    o << "; ";
    move(o, m);
  }
  o << "\n";
}

void stage(Out& o, int index, const Stage& s, bool two_layers) {
  o << "  stage " << index << (s.active ? ":" : " (no picture):");
  if (s.blended())
    o << " blend " << name_of(s.src, kFactors) << " " << name_of(s.dst, kFactors);
  else
    o << " opaque";
  o << (s.depth_write ? "; depth-write" : "; no-depth-write");
  if (s.depth == DepthTest::equal) o << "; depth-equal";
  if (!s.depth_test) o << "; no-depth-test";
  if (s.alpha_test != AlphaTest::none) o << "; alpha-test " << name_of(s.alpha_test, kAlphaTests);
  if (s.detail) o << "; detail";
  o << "; colour " << name_of(s.colour, kColours);
  if (s.colour == ColourFrom::wave) {
    o << " ";
    wave(o, s.colour_wave);
  }
  if (s.colour == ColourFrom::constant)
    o << " " << int(s.constant[0]) << " " << int(s.constant[1]) << " " << int(s.constant[2]);
  o << "; alpha " << name_of(s.alpha, kAlphas);
  if (s.alpha == AlphaFrom::wave) {
    o << " ";
    wave(o, s.alpha_wave);
  }
  if (s.alpha == AlphaFrom::constant) o << " " << int(s.constant[3]);
  if (s.alpha == AlphaFrom::normal_z_fade)
    o << " " << s.fade_alpha << " " << s.fade_low << " " << s.fade_high;
  if (s.fog_on) o << "; fog-on";
  if (s.fog_fade != FogFade::none) o << "; fog-fade " << name_of(s.fog_fade, kFades);
  o << "\n";
  layer(o, 0, s.layers[0]);
  if (two_layers) layer(o, 1, s.layers[1]);
}

void deform(Out& o, const Deform& d) {
  o << "  deform " << name_of(d.kind, kDeforms);
  switch (d.kind) {
    case DeformKind::wave:
      o << " spread " << d.spread << " ";
      wave(o, d.wave);
      if (d.along_rise != 0) o << (d.along_rise > 0 ? " up" : " down");
      break;
    case DeformKind::normals:
      o << " " << d.wave.amplitude << " " << d.wave.frequency;
      break;
    case DeformKind::bulge:
      o << " " << d.bulge_width << " " << d.bulge_height << " " << d.bulge_speed;
      break;
    case DeformKind::move:
      o << " " << d.move[0] << " " << d.move[1] << " " << d.move[2] << " ";
      wave(o, d.wave);
      break;
    case DeformKind::text:
      o << " " << d.text_slot;
      break;
    default:
      break;
  }
  o << "\n";
}

}  // namespace

std::string material_text(const Material& m) {
  Out o;
  o << "material " << m.name;
  if (!m.file.empty()) o << " [" << m.file << ":" << m.line << "]";
  o << "\n";
  if (m.refused()) {
    o << "  refused: " << m.fault << "\n";
    return o.text;
  }
  o << "  sort " << m.sort << "; cull " << name_of(m.cull, kCulls) << "; passes " << m.passes
    << "; combine " << name_of(m.combine, kCombines) << "; fog-pass "
    << name_of(m.fog_pass, kFogPasses) << "\n";
  if (m.polygon_offset || m.entity_mergable || m.no_mipmaps || m.no_picmip)
    o << "  flags" << (m.polygon_offset ? " polygon-offset" : "")
      << (m.entity_mergable ? " entity-mergable" : "") << (m.no_mipmaps ? " no-mipmaps" : "")
      << (m.no_picmip ? " no-picmip" : "") << "\n";
  if (m.surface_flags != 0 || m.contents != 0) {
    o << "  surface ";
    o.hex(m.surface_flags) << "; contents ";
    o.hex(m.contents) << "\n";
  }
  if (m.sky)
    o << "  sky far " << (m.sky_outer.empty() ? "-" : m.sky_outer) << "; clouds " << m.cloud_height
      << "; near " << (m.sky_inner.empty() ? "-" : m.sky_inner) << "\n";
  if (m.fog_depth != 0 || m.fog_colour[0] != 0 || m.fog_colour[1] != 0 || m.fog_colour[2] != 0)
    o << "  fog " << m.fog_colour[0] << " " << m.fog_colour[1] << " " << m.fog_colour[2]
      << "; depth " << m.fog_depth << "\n";
  if (m.portal_range != 0) o << "  portal-range " << m.portal_range << "\n";
  if (m.clamp_time != 0) o << "  clamp-time " << m.clamp_time << "\n";
  if (m.sun.set)
    o << "  sun " << m.sun.colour[0] << " " << m.sun.colour[1] << " " << m.sun.colour[2]
      << "; intensity " << m.sun.intensity << "; degrees " << m.sun.degrees << "; elevation "
      << m.sun.elevation << "\n";
  constexpr const char* kCompress[] = {"as-set", "allow", "never"};
  if (m.no_fog || m.picmip2 || m.compress != Compress::as_set)
    o << "  flags2" << (m.no_fog ? " no-fog" : "") << (m.picmip2 ? " picmip2" : "") << " compress "
      << name_of(m.compress, kCompress) << "\n";
  const auto vars = [&o](std::string_view said, const FogVars& v) {
    if (!v.set) return;
    o << "  " << said << " " << v.colour[0] << " " << v.colour[1] << " " << v.colour[2] << "; "
      << v.value << (v.linear ? " far" : " density") << "\n";
  };
  vars("sky-fog", m.sky_fog);
  vars("map-fog", m.map_fog);
  vars("water-fog", m.water_fog);
  if (!m.sun_material.empty()) o << "  sun-material " << m.sun_material << "\n";
  if (m.light_grid_ambient != 0 || m.light_grid_directed != 0)
    o << "  light-grid ambient " << m.light_grid_ambient << "; directed " << m.light_grid_directed
      << "\n";
  for (const Deform& d : m.deforms) deform(o, d);
  for (size_t i = 0; i < m.stages.size(); ++i)
    stage(o, int(i), m.stages[i], i == 0 && m.combine != Combine::none);
  return o.text;
}

}  // namespace ge::brush
