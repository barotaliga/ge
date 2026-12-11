// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// A 46 map as its materials draw it (material_scene.hpp): pictures prepared, the stored light
// lifted, the surfaces grouped into runs in drawing order, and a stage's numbers on a frame.
//
// ge:summary Builds the classic picture's scene of a 46 map and a stage's numbers at a time
// ge:keywords material scene material-scene prepare_picture lift_light build_material_scene
// ge:keywords fill_stage wave_value sine_step layer_frame runs sort picmip box-filter q3
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#include "brush/app/material_scene.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <optional>
#include <tuple>
#include <unordered_map>
#include <utility>

#include "brush/patch_mesh.hpp"
#include "brush/patch_seams.hpp"
#include "core/libm/libm.hpp"

namespace ge::brush::app {
namespace {

constexpr int kSteps = 1024;            // a wave table's steps a cycle
constexpr uint32_t kNeverDrawn = 0x80;  // the 46 family's surface flag: the compiler's own faces

using Texels = std::vector<uint8_t>;  // RGBA8, rows from the top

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
      // A noise wave has no table: its base alone.
      const float glow = s.colour_wave.cycle == Cycle::noise
                             ? s.colour_wave.base
                             : wave_value(s.colour_wave, seconds) * look.light_scale;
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
std::string picture_key(std::string_view name, bool mipmaps, bool picmip, bool clamp) {
  std::string key(name);
  key += mipmaps ? "|m" : "|-";
  key += picmip ? "p" : "-";
  key += clamp ? "c" : "-";
  return key;
}

// A material cut down to the drawn stages `kept` marks, a bit a stage. A first stage that goes
// takes the two-layer join with it.
void keep_stages(Material& m, uint32_t kept) {
  std::vector<Stage> left;
  const int drawn = m.drawn();
  for (int i = 0; i < drawn; ++i) {
    if (i < 32 && (kept >> i & 1u) != 0) left.push_back(std::move(m.stages[size_t(i)]));
  }
  if ((kept & 1u) == 0) m.combine = Combine::none;
  m.stages = std::move(left);
  m.passes = int(m.stages.size());
}

struct Builder {
  const MaterialBook& book;
  const PictureSource& source;
  MaterialScene& scene;
  std::unordered_map<std::string, std::optional<assets::Image>> files;  // by name as asked
  std::unordered_map<std::string, uint32_t> prepared;                   // name and flags to a row
  std::map<std::pair<uint32_t, Lit>, uint32_t> materials;               // texture, how it is lit

  const assets::Image* file(std::string_view name) {
    const std::string key(name);
    auto it = files.find(key);
    if (it == files.end()) {
      assets::Image img;
      const bool ok = source && source(name, &img) && img.width > 0 && img.height > 0 &&
                      img.rgba.size() >= size_t(img.width) * size_t(img.height) * 4;
      it = files.emplace(key, ok ? std::optional<assets::Image>(std::move(img)) : std::nullopt)
               .first;
    }
    std::optional<assets::Image>& kept = it->second;
    if (!kept.has_value()) return nullptr;
    return &kept.value();
  }

  // A video's row: its first frame as the source gives it, clamped, with no smaller levels.
  uint32_t video(const std::string& name) {
    for (const SceneVideo& v : scene.videos)
      if (v.name == name) return v.picture;
    assets::Image first;
    if (!source || !source(name, &first)) return kWhitePicture;
    ScenePicture made = prepare_picture(first, false, false, scene.look);
    if (made.levels.empty()) return kWhitePicture;
    made.name = name;
    made.clamp = true;
    const auto row = uint32_t(scene.pictures.size());
    scene.pictures.push_back(std::move(made));
    scene.videos.push_back({name, row});
    return row;
  }

  uint32_t picture(const Picture& p) {
    switch (p.kind) {
      case PictureKind::white:
        return kWhitePicture;
      case PictureKind::video:  // its frames are the game's to hand in; white when it has none
        return video(p.name);
      case PictureKind::lightmap:
        return kRunLightmap;
      case PictureKind::stand_in:
        return kStandInPicture;
      case PictureKind::file:
        break;
    }
    std::string key = picture_key(p.name, p.mipmaps, p.picmip, p.clamp);
    if (const auto it = prepared.find(key); it != prepared.end()) return it->second;
    uint32_t row = kStandInPicture;
    if (const assets::Image* img = file(p.name)) {
      ScenePicture made = prepare_picture(*img, p.mipmaps, p.picmip, scene.look);
      made.name = p.name;
      made.clamp = p.clamp;
      made.picmip = p.picmip;
      row = uint32_t(scene.pictures.size());
      scene.pictures.push_back(std::move(made));
    } else {
      ++scene.missing_pictures;
    }
    prepared.emplace(std::move(key), row);
    return row;
  }

  // The map's texture `texture`, named `name`, lit as `lit`: a row of the scene's materials.
  // `kept`: its stages the scene draws, a bit a stage.
  uint32_t material(uint32_t texture, const std::string& name, Lit lit, uint32_t kept = ~0u) {
    const auto key = std::make_pair(texture, lit);
    if (const auto it = materials.find(key); it != materials.end()) return it->second;
    const auto row = uint32_t(scene.materials.size());
    scene.materials.push_back(made_for(name, lit, Unread::stand_in, kept));
    materials.emplace(key, row);
    return row;
  }

  // The material `name` is drawn by, lit as `lit` when no script defines it, with its pictures.
  SceneMaterial made_for(const std::string& name, Lit lit, Unread unread = Unread::stand_in,
                         uint32_t kept = ~0u) {
    SceneMaterial made;
    const Material* scripted = book.find(name);
    const Material* part = scripted != nullptr && scripted->refused() && unread == Unread::part_read
                               ? book.find_part_read(name)
                               : nullptr;
    if (part != nullptr || (scripted != nullptr && !scripted->refused())) {
      made.material = part != nullptr ? *part : *scripted;
      ++scene.scripted;
    } else {
      std::optional<Material> plain;
      if (scripted == nullptr && !name.empty()) {
        MaterialFiles has;
        has.has_picture = [this](std::string_view n) { return file(n) != nullptr; };
        MaterialOptions joined;
        joined.merge_add = false;
        plain = plain_material(name, lit, true, has, joined);
      }
      if (plain)
        ++scene.plain;
      else
        ++scene.stand_ins;
      made.material = plain ? std::move(*plain) : default_material();
    }
    if (kept != ~0u) keep_stages(made.material, kept);
    const int drawn = made.material.drawn();
    made.pictures.resize(size_t(drawn));
    for (int s = 0; s < drawn; ++s) {
      const Stage& stage = made.material.stages[size_t(s)];
      for (size_t l = 0; l < 2; ++l) {
        for (const Picture& p : stage.layers[l].frames) {
          made.pictures[size_t(s)][l].push_back(picture(p));
        }
      }
    }
    if (made.material.sky && !made.material.sky_outer.empty()) {
      // The box's pictures in face order: toward +x the "rt" side, −x "lf", +y "bk", −y "ft".
      constexpr int kSide[6] = {0, 2, 1, 3, 4, 5};
      for (size_t face = 0; face < 6; ++face) {
        Picture side;
        side.name = sky_side(made.material.sky_outer, kSide[face]);
        side.clamp = true;
        made.sky_pictures[face] = picture(side);
      }
      made.sky_box = made.sky_pictures[0] != kStandInPicture;
    }
    return made;
  }
};

ScenePicture flat_picture(uint32_t side, uint8_t value) {
  ScenePicture p;
  p.width = p.height = side;
  p.levels.emplace_back(size_t(side) * side * 4, value);
  return p;
}

// The picture drawn for a missing one: dark grey with a white rim, its levels made as any
// picture's.
ScenePicture stand_in_picture(const MaterialLook& look) {
  assets::Image img;
  img.width = img.height = 16;
  img.rgba.assign(size_t{16} * 16 * 4, 32);
  for (size_t y = 0; y < 16; ++y) {
    for (size_t x = 0; x < 16; ++x) {
      if (x == 0 || y == 0 || x == 15 || y == 15) {
        std::memset(&img.rgba[(y * 16 + x) * 4], 255, 4);
      }
    }
  }
  return prepare_picture(img, true, false, look);
}

// The fog picture: every texel white, its alpha the fog's cover at the texel's middle.
ScenePicture fog_picture() {
  constexpr uint32_t kWide = 256, kTall = 32;
  ScenePicture p;
  p.width = kWide;
  p.height = kTall;
  p.clamp = true;
  Texels texels(size_t(kWide) * kTall * 4, 255);
  for (uint32_t y = 0; y < kTall; ++y) {
    for (uint32_t x = 0; x < kWide; ++x) {
      const float cover =
          fog_factor((float(x) + 0.5f) / float(kWide), (float(y) + 0.5f) / float(kTall));
      texels[(size_t(y) * kWide + x) * 4 + 3] = uint8_t(255.0f * cover);
    }
  }
  p.levels.push_back(std::move(texels));
  return p;
}

// A material's deforms a vertex shader applies, at `seconds`: the first three words count,
// whatever they are.
void fill_deforms(const Material& m, float seconds, StageRecord* r) {
  for (size_t i = 0; i < m.deforms.size() && i < 3; ++i) {
    const Deform& d = m.deforms[i];
    StageDeform& to = r->deforms[i];
    switch (d.kind) {
      case DeformKind::wave:
        to.kind = 1;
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

// A sprite surface's faces: every four of its vertices, in their order, with the six corners
// its triangles name in the file's own order.
void sprite_faces(const Map& map, const Surface& s, std::vector<SceneQuad>* out) {
  if (s.count == 0) return;
  uint32_t low = ~0u, high = 0;
  for (uint32_t i = 0; i < s.count; ++i) {
    low = std::min(low, map.indices[s.first + i]);
    high = std::max(high, map.indices[s.first + i]);
  }
  const uint32_t faces = (high - low + 1) / 4;
  for (uint32_t f = 0; f < faces; ++f) {
    SceneQuad quad;
    quad.vertex = low + f * 4;
    for (uint32_t k = 0; k < 6 && f * 6 + k < s.count; ++k) {
      // A triangle turned round when read has its last two corners swapped back.
      const uint32_t in_triangle = k % 3;
      const uint32_t at = !s.turned || in_triangle == 0 ? k : k + 3 - 2 * in_triangle;
      const uint32_t corner = map.indices[s.first + f * 6 + at] - quad.vertex;
      quad.order[k] = uint8_t(std::min(corner, 255u));
    }
    out->push_back(quad);
  }
}

// The vector square to `a` and `b`, right-handed, in the numbers' own width.
template <typename T>
void square_to(const T a[3], const T b[3], T out[3]) {
  for (int k = 0; k < 3; ++k) {
    const int next = (k + 1) % 3, last = (k + 2) % 3;
    out[k] = a[next] * b[last] - a[last] * b[next];
  }
}

// How far `arrow` reaches from its start.
template <typename T>
T reach_of(const T arrow[3]) {
  T squares = 0;
  for (int k = 0; k < 3; ++k) squares += arrow[k] * arrow[k];
  return std::sqrt(squares);
}

// The plane of a portal surface: a flat face's own normal through its first vertex, or the plane
// through the first triangle the file names (a turned triangle's last two corners swapped back).
ScenePortal portal_of(const Map& map, const Surface& s) {
  ScenePortal portal;
  portal.count = s.count;
  const uint32_t* corner = &map.indices[s.first];
  const float* on = map.vertices[*std::min_element(corner, corner + s.count)].pos;
  std::copy_n(s.normal, 3, portal.plane);
  if (std::all_of(s.normal, s.normal + 3, [](float n) { return n == 0; })) {
    // No stored normal: the plane of the first triangle as the file winds it.
    on = map.vertices[corner[0]].pos;
    double edge[2][3], normal[3];
    for (int e = 0; e < 2; ++e) {
      const float* to = map.vertices[corner[(e == 0) == s.turned ? 1 : 2]].pos;
      for (int k = 0; k < 3; ++k) edge[e][k] = double(to[k]) - on[k];
    }
    square_to(edge[0], edge[1], normal);
    // Brought to a reach of one (a triangle with no area keeps its zeros).
    const double reach = reach_of(normal);
    for (int k = 0; k < 3; ++k) portal.plane[k] = float(reach > 0 ? normal[k] / reach : normal[k]);
  }
  portal.plane[3] = on[0] * portal.plane[0] + on[1] * portal.plane[1] + on[2] * portal.plane[2];
  double sum[3] = {};
  for (uint32_t i = 0; i < s.count; ++i) {
    for (int k = 0; k < 3; ++k) sum[k] += map.vertices[corner[i]].pos[k];
  }
  for (int k = 0; k < 3; ++k) portal.middle[k] = float(sum[k] / s.count);
  return portal;
}

// Every patch's grid colours, blended from its control points' lifted colours as the grids were
// cut and, where the map's grids hold the lines that close a seam, as those lines were put in.
void patch_colours(const Map& map, std::vector<SceneVertex>* vertices) {
  std::vector<PatchMesh> meshes(map.patch_grids.size());
  std::vector<uint8_t> control;
  bool closed = false;
  for (size_t p = 0; p < meshes.size(); ++p) {
    const PatchGrid& g = map.patch_grids[p];
    const size_t points = size_t(g.width) * g.height;
    if (size_t(g.first_vertex) + points > vertices->size()) continue;
    control.resize(points * 4);
    for (size_t i = 0; i < points; ++i) {
      std::memcpy(&control[i * 4], (*vertices)[g.first_vertex + i].rgba, 4);
    }
    // The error the grid was cut with shows in nothing the map keeps; try the default's.
    const std::span<const Vertex> pts(&map.vertices[g.first_vertex], points);
    if (!build_patch_mesh(pts, control, g.width, g.height, 4.0f, &meshes[p])) meshes[p] = {};
    closed = closed || meshes[p].cols != g.cols || meshes[p].rows != g.rows;
  }
  if (closed) close_patch_seams(meshes, map.patch_grids);
  for (size_t p = 0; p < meshes.size(); ++p) {
    const PatchGrid& g = map.patch_grids[p];
    const PatchMesh& mesh = meshes[p];
    const size_t points = size_t(g.cols) * g.rows;
    if (mesh.cols != g.cols || mesh.rows != g.rows || mesh.rgba.size() != points * 4 ||
        size_t(g.mesh_vertex) + points > vertices->size()) {
      continue;
    }
    for (size_t i = 0; i < points; ++i) {
      std::memcpy((*vertices)[g.mesh_vertex + i].rgba, &mesh.rgba[i * 4], 4);
    }
  }
}

}  // namespace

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
  while (w > want_w || h > want_h) halve(texels, w, h);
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

namespace {

// A sight line in a face's own axes: across, up and out (out is the face's side of the box).
// A box face's frame as signed axes (1 x, 2 y, 3 z; minus: the other way): the way out through
// the face, then the ways its two coordinates grow.
constexpr int8_t kFaceFrame[6][3] = {{1, -2, 3},  {-1, 2, 3},  {2, 1, 3},
                                     {-2, -1, 3}, {3, -2, -1}, {-3, -2, 1}};
const int8_t* frame_of(int face) { return kFaceFrame[face < 0 || face > 5 ? 5 : face]; }
float along(const float v[3], int8_t axis) { return axis > 0 ? v[axis - 1] : -v[-axis - 1]; }

// `v` in a face's frame: across it both ways, then out through it.
void into_face(int face, const float v[3], float local[3]) {
  const int8_t* frame = frame_of(face);
  local[0] = along(v, frame[1]);
  local[1] = along(v, frame[2]);
  local[2] = along(v, frame[0]);
}

struct Corner {
  float at[3];
};

// `poly` cut to the half space where `side` is not negative. A polygon that reaches no more
// than a tenth of a unit across is left whole or dropped whole.
template <typename Side>
void keep_inside(std::vector<Corner>& poly, std::vector<Corner>& spare, Side side) {
  constexpr float kOn = 0.1f;
  bool inside = false, outside = false;
  for (const Corner& c : poly) {
    const float d = side(c.at);
    inside = inside || d > kOn;
    outside = outside || d < -kOn;
  }
  if (!outside) return;
  if (!inside) {
    poly.clear();
    return;
  }
  spare.clear();
  for (size_t i = 0; i < poly.size(); ++i) {
    const Corner& a = poly[i];
    const Corner& b = poly[(i + 1) % poly.size()];
    const float da = side(a.at), db = side(b.at);
    if (da >= -kOn) spare.push_back(a);
    if ((da > kOn && db < -kOn) || (da < -kOn && db > kOn)) {
      const float part = da / (da - db);
      Corner cut;
      for (int k = 0; k < 3; ++k) cut.at[k] = a.at[k] + part * (b.at[k] - a.at[k]);
      spare.push_back(cut);
    }
  }
  poly.swap(spare);
}

}  // namespace

void sky_direction(int face, float s, float t, float out[3]) {
  const int8_t* frame = frame_of(face);
  const float parts[3] = {1, s, t};
  for (int k = 0; k < 3; ++k) {
    const int8_t axis = frame[k];
    out[axis > 0 ? axis - 1 : -axis - 1] = axis > 0 ? parts[k] : -parts[k];
  }
}

// What of one face a sky's triangles cover: across and up, each as a share of the way out.
struct Covered {
  float least[2] = {9999, 9999}, most[2] = {-9999, -9999};

  void take(const std::vector<Corner>& poly) {
    for (const Corner& c : poly) {
      if (c.at[2] < 0.001f) continue;
      for (int k = 0; k < 2; ++k) {
        const float share = c.at[k] / c.at[2];
        least[k] = std::min(least[k], share);
        most[k] = std::max(most[k], share);
      }
    }
  }

  // The cover in quarters of a face, a quarter at least each way; not drawn when it has none.
  SkyFace in_quarters() const {
    SkyFace face;
    face.drawn = true;
    for (int k = 0; k < 2; ++k) {
      const float from = std::floor(least[k] * 4), to = std::ceil(most[k] * 4);
      if (from >= to) face.drawn = false;
      face.lo[k] = std::clamp(int(from), -4, 4);
      face.hi[k] = std::clamp(int(to), -4, 4);
    }
    return face.drawn ? face : SkyFace{};
  }
};

void sky_faces(const MaterialScene& scene, const SceneRun& run, const float eye[3],
               SkyFace out[6]) {
  // A face's pyramid: no further across or up than out, either way.
  struct Wall {
    int axis;
    float way;
  };
  static constexpr Wall kPyramid[] = {{0, -1}, {0, 1}, {1, -1}, {1, 1}};
  Covered covered[6];
  std::vector<Corner> poly, spare;
  const uint32_t end = run.first + run.count;
  for (uint32_t first = run.first; first + 2 < end; first += 3) {
    float seen[3][3];  // the triangle's corners from the eye
    for (uint32_t corner = 0; corner < 3; ++corner) {
      const float* at = scene.vertices[scene.indices[first + corner]].pos;
      for (int k = 0; k < 3; ++k) seen[corner][k] = at[k] - eye[k];
    }
    for (int face = 0; face < 6; ++face) {
      poly.resize(3);
      for (size_t corner = 0; corner < 3; ++corner) into_face(face, seen[corner], poly[corner].at);
      for (const Wall& wall : kPyramid)
        keep_inside(poly, spare, [&](const float* v) { return v[2] + wall.way * v[wall.axis]; });
      covered[face].take(poly);
    }
  }
  for (int face = 0; face < 6; ++face) out[face] = covered[face].in_quarters();
}

void cloud_coords(const float dir[3], float cloud_height, float out[2]) {
  // Where the sight line leaves a ball `cloud_height` higher than the world's, the eye standing
  // on the world; then that point seen from the world's middle.
  constexpr float kWorld = 4096;
  const float x2 = dir[0] * dir[0], y2 = dir[1] * dir[1], z2 = dir[2] * dir[2];
  const float h = cloud_height, h2 = cloud_height * cloud_height;
  const float under = z2 * kWorld * kWorld + 2 * x2 * kWorld * h + x2 * h2 + 2 * y2 * kWorld * h +
                      y2 * h2 + 2 * z2 * kWorld * h + z2 * h2;
  const float reach =
      (1.0f / (2 * (x2 + y2 + z2))) * (-2 * dir[2] * kWorld + 2 * float(std::sqrt(under)));
  float v[3] = {dir[0] * reach, dir[1] * reach, dir[2] * reach + kWorld};
  const float len = float(std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]));
  if (len > 0) {
    v[0] /= len;
    v[1] /= len;
  }
  out[0] = float(core::libm::acos(double(std::clamp(v[0], -1.0f, 1.0f))));
  out[1] = float(core::libm::acos(double(std::clamp(v[1], -1.0f, 1.0f))));
}

float fog_factor(float across, float down) {
  // Under the fog's surface by a share of the sight line; half a texel in before any fog shows.
  const float under = std::clamp((down - 1.0f / 32.0f) / (30.0f / 32.0f), 0.0f, 1.0f);
  const float depth = std::max(across - 1.0f / 512.0f, 0.0f) * under;
  // Cover grows as the square root of the depth, in 256 steps, and is whole at an eighth across.
  const int step = int(std::min(depth * 8.0f, 1.0f) * 255.0f);
  return float(std::sqrt(double(float(step) / 255.0f)));
}

namespace {
float dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
}  // namespace

StageFog fog_on_frame(const SceneFog& fog, const float eye[3], const float forward[3],
                      const ScenePlace* place) {
  const ScenePlace world;
  const ScenePlace& at = place != nullptr ? *place : world;
  const float from_eye[3] = {at.origin[0] - eye[0], at.origin[1] - eye[1], at.origin[2] - eye[2]};
  StageFog f;
  // Both measures are the map's, written for a vertex in the model's own space.
  for (int k = 0; k < 3; ++k) f.distance[k] = dot3(at.axis[k], forward) * fog.scale;
  // Half a texel in: the eye's own plane reads the picture's first texel, no fog.
  f.distance[3] = dot3(from_eye, forward) * fog.scale + 1.0f / 512.0f;
  if (fog.has_surface) {
    for (int k = 0; k < 3; ++k) f.depth[k] = dot3(at.axis[k], fog.surface);
    f.depth[3] = fog.surface[3] + dot3(at.origin, fog.surface);
    f.eye_depth = dot3(eye, fog.surface) + fog.surface[3];
  }
  f.outside = f.eye_depth < 0 ? 1 : 0;
  return f;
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

void sprite_quad(const MaterialScene& scene, const SceneQuad& quad, int sprites,
                 const float forward[3], const float left[3], const float up[3],
                 SceneVertex out[4]) {
  if (size_t(quad.vertex) + 4 > scene.vertices.size()) return;
  const SceneVertex* in = &scene.vertices[quad.vertex];
  std::memcpy(out, in, 4 * sizeof(SceneVertex));
  if (sprites == 1) {
    // A square about the face's middle, as wide as the face's first corner is far from it.
    float mid[3], reach = 0;
    for (int k = 0; k < 3; ++k) {
      mid[k] = 0.25f * (in[0].pos[k] + in[1].pos[k] + in[2].pos[k] + in[3].pos[k]);
      reach += (in[0].pos[k] - mid[k]) * (in[0].pos[k] - mid[k]);
    }
    const float half = std::sqrt(reach) * 0.707f;
    constexpr float kLeft[4] = {1, -1, -1, 1}, kUp[4] = {1, 1, -1, -1};
    constexpr float kS[4] = {0, 1, 1, 0}, kT[4] = {0, 0, 1, 1};
    for (int c = 0; c < 4; ++c) {
      for (int k = 0; k < 3; ++k) {
        out[c].pos[k] = mid[k] + half * (kLeft[c] * left[k] + kUp[c] * up[k]);
        out[c].nrm[k] = -forward[k];
      }
      out[c].st[0] = out[c].lm[0] = kS[c];
      out[c].st[1] = out[c].lm[1] = kT[c];
      std::memcpy(out[c].rgba, in[0].rgba, 4);
    }
    return;
  }
  if (sprites != 2) return;
  // The face's two shortest edges are its ends; the line through their middles is its axis.
  constexpr int kEdge[6][2] = {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}};
  int ends[2] = {0, 0};
  float shortest[2] = {999999.0f, 999999.0f};
  for (int e = 0; e < 6; ++e) {
    float sq = 0;
    for (int k = 0; k < 3; ++k) {
      const float d = in[kEdge[e][0]].pos[k] - in[kEdge[e][1]].pos[k];
      sq += d * d;
    }
    if (sq < shortest[0]) {
      ends[1] = ends[0];
      shortest[1] = shortest[0];
      ends[0] = e;
      shortest[0] = sq;
    } else if (sq < shortest[1]) {
      ends[1] = e;
      shortest[1] = sq;
    }
  }
  float mid[2][3];
  for (int j = 0; j < 2; ++j) {
    for (int k = 0; k < 3; ++k) {
      mid[j][k] = 0.5f * (in[kEdge[ends[j]][0]].pos[k] + in[kEdge[ends[j]][1]].pos[k]);
    }
  }
  const float axis[3] = {mid[1][0] - mid[0][0], mid[1][1] - mid[0][1], mid[1][2] - mid[0][2]};
  float across[3];
  square_to(axis, forward, across);
  if (const float reach = reach_of(across); reach > 0) {
    for (float& part : across) part /= reach;
  }
  for (int j = 0; j < 2; ++j) {
    const int a = kEdge[ends[j]][0], b = kEdge[ends[j]][1];
    // Which way the end runs in the face's own corner order says which way it opens.
    bool runs = false;
    for (int k = 0; k < 5; ++k) runs = runs || (quad.order[k] == a && quad.order[k + 1] == b);
    const float half = 0.5f * std::sqrt(shortest[j]) * (runs ? -1.0f : 1.0f);
    for (int k = 0; k < 3; ++k) {
      out[a].pos[k] = mid[j][k] + half * across[k];
      out[b].pos[k] = mid[j][k] - half * across[k];
    }
  }
}

bool patch_columns(const MaterialScene& scene, const ScenePatch& patch, const float eye[3],
                   const float ahead[3], std::vector<uint16_t>* out) {
  out->clear();
  if (patch.cols < 2 || size_t(patch.fine) + patch.cols > scene.patch_fine.size()) return true;
  float away = 0;
  for (int k = 0; k < 3; ++k) away += (patch.centre[k] - eye[k]) * ahead[k];
  const float clear = std::max(std::fabs(away) - patch.radius, 1.0f);
  const float budget = scene.look.patch_detail < 0 ? 0.0f : scene.look.patch_detail / clear;
  const float* level = &scene.patch_fine[patch.fine];
  for (uint16_t c = 0; c < patch.cols; ++c) {
    if (c == 0 || c + 1 == patch.cols || level[c] <= budget) out->push_back(c);
  }
  return out->size() == patch.cols;
}

RunDrawn run_drawn(const MaterialScene& scene, const SceneRun& run, const SceneSight* sight,
                   const float eye[3], const float ahead[3], std::vector<uint32_t>* out,
                   uint32_t* faces_out, bool patches_whole) {
  const size_t mark = out->size();
  // A material that moves its vertices draws outside its surfaces' boxes.
  const bool boxed = sight != nullptr && scene.materials[run.material].material.deforms.empty();
  const auto in_sight = [&](const SceneFace& face) {
    if (sight == nullptr) return true;
    if (!sight->seen.empty() &&
        (face.surface >= sight->seen.size() || !sight->seen[face.surface])) {
      return false;
    }
    for (int p = 0; boxed && p < sight->plane_count; ++p) {
      const float* plane = sight->planes[p];
      // The box's corner farthest along the plane's normal.
      float reach = -plane[3];
      for (int k = 0; k < 3; ++k) reach += plane[k] * (plane[k] > 0 ? face.hi[k] : face.lo[k]);
      if (reach < 0) return false;
    }
    return true;
  };
  std::vector<uint16_t> kept;
  uint32_t copied = run.first;  // the run's triangles before this are settled
  uint32_t left_out = 0;
  bool as_stored = true;
  const auto settle = [&](uint32_t upto) {
    out->insert(out->end(), scene.indices.begin() + copied, scene.indices.begin() + upto);
  };
  for (uint32_t f = 0; f < run.face_count; ++f) {
    const SceneFace& face = scene.faces[run.first_face + f];
    const bool seen = in_sight(face);
    const ScenePatch* patch =
        seen && !patches_whole && face.patch >= 0 ? &scene.patches[size_t(face.patch)] : nullptr;
    if (seen && (patch == nullptr || patch_columns(scene, *patch, eye, ahead, &kept))) continue;
    settle(face.first);
    if (patch != nullptr) patch_mesh_indices(kept, patch->cols, patch->rows, patch->vertex, out);
    left_out += seen ? 0 : 1;
    copied = face.first + face.count;
    as_stored = false;
  }
  if (faces_out != nullptr) *faces_out += left_out;
  if (as_stored) return RunDrawn::whole;
  settle(run.first + run.count);
  if (out->size() == mark) return RunDrawn::none;
  return RunDrawn::listed;
}

StageRecord fill_stage(const Material& m, int stage, float seconds, const MaterialLook& look,
                       const StageFog* fog, const StageEntity* entity) {
  StageRecord r;
  if (stage < 0 || size_t(stage) >= m.stages.size()) return r;
  seconds = material_seconds(m, seconds);
  const Stage& s = m.stages[size_t(stage)];
  fill_colour(s, seconds, look, entity, &r);
  fill_deforms(m, seconds, &r);
  if (fog != nullptr) {
    r.fog = *fog;
    r.fog.fade = uint32_t(s.fog_fade);
  }
  r.alpha_test = uint32_t(s.alpha_test);
  r.range = m.portal_range;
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

bool build_material_scene(const Map& map, const MaterialBook& book, const PictureSource& pictures,
                          const MaterialLook& look, MaterialScene* out, std::string* why,
                          std::span<const uint32_t> only) {
  *out = {};
  if (map.family != Family::v46) {
    if (why != nullptr) {
      *why = std::string("a ") + family_name(map.family) +
             " map has no materials; next: draw it with brush/app/bsp_draw.hpp";
    }
    return false;
  }
  MaterialScene& scene = *out;
  scene.look = look;

  ScenePicture white = flat_picture(8, 255);
  scene.pictures.push_back(std::move(white));
  scene.pictures.push_back(stand_in_picture(look));
  scene.pictures.push_back(fog_picture());
  scene.first_lightmap = uint32_t(scene.pictures.size());
  for (const Lightmap& page : map.lightmaps) {
    ScenePicture p;
    p.width = page.width;
    p.height = page.height;
    p.clamp = true;
    Texels texels(size_t(page.width) * page.height * 4, 255);
    for (size_t i = 0; i < size_t(page.width) * page.height; ++i) {
      lift_light(&map.light_rgb[page.offset + i * 3], look.light_bits, &texels[i * 4]);
    }
    p.levels.push_back(std::move(texels));
    scene.pictures.push_back(std::move(p));
  }

  const bool coloured = map.vertex_rgba.size() == map.vertices.size() * 4;
  scene.vertices.resize(map.vertices.size());
  for (size_t i = 0; i < map.vertices.size(); ++i) {
    const Vertex& v = map.vertices[i];
    SceneVertex& to = scene.vertices[i];
    std::memcpy(to.pos, v.pos, sizeof to.pos);
    std::memcpy(to.st, v.st, sizeof to.st);
    std::memcpy(to.lm, v.lm, sizeof to.lm);
    std::memcpy(to.nrm, v.nrm, sizeof to.nrm);
    std::memset(to.rgba, 255, 4);
    if (coloured) {
      lift_light(&map.vertex_rgba[i * 4], look.light_bits, to.rgba);
      to.rgba[3] = map.vertex_rgba[i * 4 + 3];
    }
  }
  if (coloured) patch_colours(map, &scene.vertices);

  // Every surface's model, then the runs: surfaces of one texture, page, fog and model.
  std::vector<int32_t> model_of(map.surfaces.size(), -1);
  for (size_t m = 0; m < map.models.size(); ++m) {
    const Model& model = map.models[m];
    for (uint32_t s = 0; s < model.surface_count; ++s) {
      model_of[model.first_surface + s] = int32_t(m);
    }
  }
  Builder b{book, pictures, scene, {}, {}, {}};
  struct Key {
    float sort;
    uint32_t first_use;  // of the texture and page pair, among all the map's surfaces
    uint32_t model;
    int32_t fog;
    uint32_t material;
    int32_t lightmap;
    bool operator<(const Key& o) const {
      return std::tie(sort, first_use, model, fog) < std::tie(o.sort, o.first_use, o.model, o.fog);
    }
  };
  std::map<std::pair<uint32_t, int32_t>, uint32_t> first_use;
  std::map<Key, std::vector<uint32_t>> grouped;
  for (size_t i = 0; i < map.surfaces.size(); ++i) {
    const Surface& s = map.surfaces[i];
    if (model_of[i] < 0 || s.count == 0) continue;
    if ((map.textures[s.texture].flags & kNeverDrawn) != 0) {
      ++scene.hidden_surfaces;
      continue;
    }
    // A surface with no stage kept is still drawn where it lies in fog: the fog's own pass.
    const uint32_t kept = s.texture < only.size() ? only[s.texture] : ~0u;
    if (kept == 0 && s.fog < 0) continue;
    // A mesh is lit by its vertices whatever page its face names; a face or a patch by its
    // page, or with none as a thing that moves is: by the light grid.
    const bool mesh = s.kind == SurfaceKind::mesh;
    const int32_t page = !mesh && s.lightmap >= 0 ? s.lightmap : -1;
    const Lit lit = mesh ? Lit::by_vertex : page >= 0 ? Lit::by_lightmap : Lit::by_light_grid;
    const uint32_t use =
        first_use.emplace(std::make_pair(s.texture, mesh ? -3 : page), uint32_t(first_use.size()))
            .first->second;
    const uint32_t material = b.material(s.texture, map.textures[s.texture].name, lit, kept);
    if (kept == 0 && scene.materials[material].material.fog_pass == FogPass::none) continue;
    const Key key{
        scene.materials[material].material.sort, use, uint32_t(model_of[i]), s.fog, material, page};
    grouped[key].push_back(uint32_t(i));
  }
  scene.indices.reserve(map.indices.size());
  float last_sort = 0;
  uint32_t last_use = ~0u, order = 0;
  for (const auto& [key, surfaces] : grouped) {
    SceneRun run;
    if (!scene.runs.empty() && (key.sort != last_sort || key.first_use != last_use)) ++order;
    if (scene.order_sorts.size() <= order) scene.order_sorts.resize(size_t(order) + 1, key.sort);
    last_sort = key.sort;
    last_use = key.first_use;
    run.order = order;
    run.material = key.material;
    run.lightmap = key.lightmap;
    run.fog = key.fog;
    run.model = key.model;
    run.first = uint32_t(scene.indices.size());
    // The first sprite deform among the three that count shapes the run's faces.
    const Material& drawn_by = scene.materials[run.material].material;
    for (size_t d = 0; d < drawn_by.deforms.size() && d < 3 && run.sprites == 0; ++d) {
      const DeformKind kind = drawn_by.deforms[d].kind;
      run.sprites = kind == DeformKind::autosprite ? 1 : kind == DeformKind::autosprite2 ? 2 : 0;
    }
    run.first_quad = uint32_t(scene.quads.size());
    run.first_face = uint32_t(scene.faces.size());
    for (const uint32_t i : surfaces) {
      const Surface& s = map.surfaces[i];
      SceneFace face{uint32_t(scene.indices.size()), s.count, i};
      for (int k = 0; k < 3; ++k) face.lo[k] = 1e30f, face.hi[k] = -1e30f;
      for (uint32_t n = 0; n < s.count; ++n) {
        const float* at = map.vertices[map.indices[s.first + n]].pos;
        for (int k = 0; k < 3; ++k) {
          face.lo[k] = std::min(face.lo[k], at[k]);
          face.hi[k] = std::max(face.hi[k], at[k]);
        }
      }
      if (s.patch >= 0 && size_t(s.patch) < map.patch_grids.size() && run.sprites == 0) {
        const PatchGrid& g = map.patch_grids[size_t(s.patch)];
        ScenePatch patch{g.mesh_vertex, g.cols, g.rows, uint32_t(scene.patch_fine.size())};
        std::copy_n(g.lod_centre, 3, patch.centre);
        patch.radius = g.lod_radius;
        if (size_t(g.fine) + g.cols <= map.patch_fine.size()) {
          scene.patch_fine.insert(scene.patch_fine.end(), map.patch_fine.begin() + g.fine,
                                  map.patch_fine.begin() + g.fine + g.cols);
          face.patch = int32_t(scene.patches.size());
          scene.patches.push_back(patch);
        }
      }
      scene.faces.push_back(face);
      scene.indices.insert(scene.indices.end(), map.indices.begin() + s.first,
                           map.indices.begin() + s.first + s.count);
      if (run.sprites != 0) sprite_faces(map, s, &scene.quads);
      if (drawn_by.sort == sort_class::kPortal && run.model == 0 && s.count >= 3) {
        ScenePortal portal = portal_of(map, s);
        portal.first = uint32_t(scene.indices.size()) - s.count;
        portal.surface = i;
        portal.range = drawn_by.portal_range;
        scene.portals.push_back(portal);
      }
    }
    run.quad_count = uint32_t(scene.quads.size()) - run.first_quad;
    run.face_count = uint32_t(scene.faces.size()) - run.first_face;
    run.count = uint32_t(scene.indices.size()) - run.first;
    scene.runs.push_back(run);
  }
  for (const Fog& from : map.fogs) {
    SceneFog fog;
    float depth = 0;
    if (const Material* m = book.find(from.material); m != nullptr && !m->refused()) {
      for (int k = 0; k < 3; ++k) {
        fog.colour[k] = float(uint8_t(int(m->fog_colour[k] * look.light_scale * 255.0f)));
      }
      depth = m->fog_depth;
    }
    fog.scale = 1.0f / (std::max(depth, 1.0f) * 8.0f);
    if (from.plane >= 0 && size_t(from.plane) < map.planes.size()) {
      // The fog lies behind its surface's plane: depth under it counts up from there.
      const Plane& top = map.planes[size_t(from.plane)];
      fog.has_surface = true;
      for (int k = 0; k < 3; ++k) fog.surface[k] = -top.n[k];
      fog.surface[3] = top.d;
    }
    scene.fogs.push_back(fog);
  }
  if (!map.models.empty()) {
    std::memcpy(scene.mins, map.models[0].mins, sizeof scene.mins);
    std::memcpy(scene.maxs, map.models[0].maxs, sizeof scene.maxs);
  }
  return true;
}

int32_t fog_around(std::span<const Fog> fogs, const float middle[3], float radius) {
  for (size_t f = 0; f < fogs.size(); ++f) {
    const Fog& fog = fogs[f];
    bool apart = false;
    for (int a = 0; a < 3 && !apart; ++a) {
      apart = middle[a] - radius >= fog.maxs[a] || middle[a] + radius <= fog.mins[a];
    }
    if (!apart) return int32_t(f);
  }
  return -1;
}

uint32_t add_entity_material(MaterialScene& scene, const MaterialBook& book,
                             const PictureSource& pictures, std::string_view name, Unread unread) {
  // A name asked for both ways is two rows: a newline, which no name holds, tells them apart.
  const std::string key = material_key(name) + (unread == Unread::part_read ? "\n" : "");
  for (const auto& [known, row] : scene.entity_materials) {
    if (known == key) return row;
  }
  // The pictures the scene holds already are found again by what was asked of them.
  Builder b{book, pictures, scene, {}, {}, {}};
  for (size_t i = 0; i < scene.pictures.size(); ++i) {
    const ScenePicture& p = scene.pictures[i];
    if (!p.name.empty()) {
      b.prepared.emplace(picture_key(p.name, p.mipmaps, p.picmip, p.clamp), uint32_t(i));
    }
  }
  // The build's counts stay the map's own.
  const uint32_t counts[4] = {scene.missing_pictures, scene.scripted, scene.plain, scene.stand_ins};
  const auto row = uint32_t(scene.materials.size());
  scene.materials.push_back(b.made_for(std::string(name), Lit::by_light_grid, unread));
  scene.missing_pictures = counts[0];
  scene.scripted = counts[1];
  scene.plain = counts[2];
  scene.stand_ins = counts[3];
  scene.entity_materials.emplace_back(key, row);
  return row;
}

uint32_t orders_up_to(const MaterialScene& scene, float sort) {
  uint32_t count = 0;
  for (const float of : scene.order_sorts) count += of <= sort ? 1 : 0;
  return count;
}

}  // namespace ge::brush::app
