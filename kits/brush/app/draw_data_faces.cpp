// The classic map experiment's data, loading a scene: the animated frames, the hidden models,
// every face's vertices, the liquids' tops grouped into bodies and the teleporters' panels.
//
// ge:summary load_scene's face stages: frames, hidden models, vertices, liquid bodies, panels
// ge:keywords lab classic bsp animated-frames hidden-models trigger draw-vertex liquid-top
// ge:keywords texture-coordinates vertex-lit reflection liquid-body pool teleporter-panel
// ge:skill brush labs
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iterator>
#include <numeric>
#include <string>
#include <string_view>

#include "brush/anim.hpp"
#include "brush/app/bsp_flames.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/app/draw_data_internal.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/app/warp_grid.hpp"
#include "brush/bytes.hpp"
#include "brush/light_probe.hpp"
#include "brush/lights.hpp"
#include "brush/read.hpp"
#include "brush/srgb.hpp"
#include "brush/survey.hpp"
#include "core/libm/libm.hpp"

namespace ge::brush::app::detail::draw_data {

namespace {

// How a liquid is drawn, by the mark its map's reader set.
Kind kind_of(Liquid l) {
  switch (l) {
    case Liquid::water:
      return kWater;
    case Liquid::slime:
      return kSlime;
    case Liquid::lava:
      return kLava;
    case Liquid::teleport:
      return kTele;
    case Liquid::none:
    case Liquid::other:
      break;
  }
  return kWarp;  // another warped surface: drawn as it is
}

// Whether a level face at `level` (m) is `model`'s top: its other faces that look up are the inside
// of its bottom.
bool on_top_of(const Model& model, double level) {
  return std::fabs(level - model.maxs[2] * kUnitM) < 0.1;
}

// Whether a texture's name says a hard face, stone or metal: any name but a soft material's.
// The classic maps' faces are nearly all stone and metal under names of their own (`sfloor4_2`,
// `met5_1`, `tech01_1`), so the soft ones are the ones named.
bool hard_by_name(const std::string& name) {
  static constexpr std::array<std::string_view, 13> kSoft = {
      "ground", "dirt", "mud",  "earth", "soil",  "gravel", "sand",
      "grass",  "lawn", "leaf", "wood",  "plank", "crate"};
  std::string low = name;
  for (char& c : low) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  for (const std::string_view w : kSoft)
    if (low.find(w) != std::string::npos) return false;
  return true;
}

}  // namespace

void lay_frames(Loading& L) {
  Scene& s = L.s;
  const Map& m = L.m;
  const TextureAnims& anims = L.anims;
  const std::vector<Placed>& placed = L.placed;
  const size_t n_tex = L.n_tex;
  const std::vector<const MapPicture*>& reflections = L.reflections;
  // ── The animated textures: each cycle's main frames together (anim.hpp) ──
  // A cycle's block in `frames`: a head (its alternate cycle's first frame and count, 0 0 when it
  // has none), then its main frames, then its alternate's; a vertex names its main frames.
  std::vector<uint32_t>& anim_of = L.anim_of;
  anim_of.assign(m.textures.size(), 0);
  {
    const auto rect_of = [&](uint32_t t) {
      const Placed& p = placed[size_t(t)];
      return std::array<float, 4>{float(p.x), float(p.y), float(p.w), float(p.h)};
    };
    for (const TextureSet& set : anims.sets) {
      // A cycle of two frames or more, or one with an alternate cycle (a button's lit and spent
      // looks); an alternate cycle alone (its frames stand in for the main ones) and a random set
      // are drawn still.
      if (set.random || anims.is_alt[set.frames[0]]) continue;
      if (set.frames.size() < 2 && set.alt.empty()) continue;
      const std::vector<uint32_t>& frames = set.frames;
      const auto count = uint32_t(std::min<size_t>(frames.size(), 127));  // seven bits a count
      const auto alts = uint32_t(std::min<size_t>(set.alt.size(), 127));
      const auto first = uint32_t(s.frames.size()) + 1;
      s.frames.push_back({alts > 0 ? float(first + count) : 0.0f, float(alts), 0, 0});
      for (uint32_t k = 0; k < count; ++k) s.frames.push_back(rect_of(frames[k]));
      for (uint32_t k = 0; k < alts; ++k) s.frames.push_back(rect_of(set.alt[k]));
      for (uint32_t k = 0; k < count; ++k) {
        // Each frame starts the sequence at its own place, as the map names it.
        anim_of[size_t(frames[k])] = first | (count << 16) | (k << 24);
      }
    }
  }

  // The reflections' pictures as frames of their own (DrawVertex::kind's kKindReflectShift).
  L.reflection_frame.clear();
  for (size_t r = 0; r < reflections.size(); ++r) {
    const Placed& p = placed[n_tex + r];
    L.reflection_frame.push_back(uint32_t(s.frames.size()));
    s.frames.push_back({float(p.x), float(p.y), float(p.w), float(p.h)});
    const RunningPicture& run = reflections[r]->reflection_run;
    // How it repeats and slides (one laid by the view slides alone), then how it sways.
    s.frames.push_back({run.repeats[0], run.repeats[1], run.slide[0], run.slide[1]});
    if (!reflections[r]->reflection_runs) continue;
    s.frames.push_back({run.sway[0], run.sway[1], run.sway_hz, run.sway_from});
  }

  // ── Which models are hidden (the triggers), by the entities that name them ──
  std::vector<bool>& hidden = L.hidden;
  hidden.assign(m.models.size(), false);
  for (const Entity& e : m.entities) {
    const std::string& model = e.get("model");
    if (model.size() > 1 && model[0] == '*' && e.get("classname").rfind("trigger_", 0) == 0) {
      const size_t i = size_t(std::atoi(model.c_str() + 1));
      if (i < hidden.size()) hidden[i] = true;
    }
  }
  std::vector<int32_t>& model_of = L.model_of;
  model_of.assign(m.surfaces.size(), 0);
  for (size_t mi = 0; mi < m.models.size(); ++mi) {
    const Model& md = m.models[mi];
    for (uint32_t k = 0; k < md.surface_count && md.first_surface + k < m.surfaces.size(); ++k)
      model_of[md.first_surface + k] = int32_t(mi);
  }
}

void lay_vertices(Loading& L) {
  Scene& s = L.s;
  const Map& m = L.m;
  const TextureSource& source = L.source;
  const std::vector<Mips>& mips = *L.mips;
  const std::vector<uint32_t>& reflection_of = L.reflection_of;
  const std::vector<Placed>& placed = L.placed;
  const std::vector<uint32_t>& scale_of = L.scale_of;
  const std::vector<bool>& shines_of = L.shines_of;
  std::vector<bool> hard_of(m.textures.size());
  for (size_t t = 0; t < m.textures.size(); ++t) hard_of[t] = hard_by_name(m.textures[t].name);
  const std::vector<LmPlace>& lm_at = L.lm_at;
  const bool paged = L.paged;
  const std::vector<uint32_t>& first_block = L.first_block;
  const std::vector<LmPlace>& strips = L.strips;
  const std::vector<uint32_t>& anim_of = L.anim_of;
  const std::vector<uint32_t>& reflection_frame = L.reflection_frame;
  const std::vector<bool>& hidden = L.hidden;
  const std::vector<int32_t>& model_of = L.model_of;
  // ── The vertices, a surface's own, and the liquids' tops ──
  for (int k = 0; k < 3; ++k) s.mins[k] = 1e30, s.maxs[k] = -1e30;
  std::vector<Top>& tops = L.tops;
  std::vector<Portal>& faces = L.faces;  // the teleporters' faces, merged into panels later
  s.face_runs.assign(m.surfaces.size(), {0, 0});
  s.model_vertices.assign(m.models.size(), {UINT32_MAX, 0});
  LightProbe probe;  // made at the first teleporter's face (tele_light)
  bool probed = false;
  for (size_t si = 0; si < m.surfaces.size(); ++si) {
    const Surface& sf = m.surfaces[si];
    Kind kind = kSolid;
    // Not drawn: its model is hidden, or its game's reader says so of a plain face's picture
    // (MapPicture::hidden).
    const bool plain = sf.kind != SurfaceKind::sky && sf.kind != SurfaceKind::liquid;
    // A 46 map's teleporter field (ReadOptions::portal_fields) is drawn whatever its picture.
    const bool field = m.textures[sf.texture].portal;
    // A 46 map's flame burnt as gas (ReadOptions::flame_fires) leaves its faces undrawn.
    if (hidden[size_t(model_of[si])] || m.textures[sf.texture].fire ||
        (!field && plain && sf.texture < mips.size() && mips[sf.texture].hidden))
      kind = kHidden;
    else if (field)
      kind = kTele;
    else if (sf.kind == SurfaceKind::sky)
      kind = kSky;
    else if (sf.kind == SurfaceKind::liquid) {
      kind = kind_of(m.textures[sf.texture].liquid);
      // A warped face that is no liquid's keeps its map's see-through mark (a 38 map's
      // translucency flags on a detail brush): warped and see-through at once.
      if (const float a = m.textures[sf.texture].alpha; kind == kWarp && a >= 0 && a < 1)
        kind = a < 0.5f ? kWarpGlassThin : kWarpGlass;
    } else if (const float a = sf.texture < mips.size() && mips[sf.texture].opacity >= 0
                                   ? mips[sf.texture].opacity
                                   : m.textures[sf.texture].alpha;
               a >= 0 && a < 1)
      kind = a < 0.5f ? kGlassThin : kGlass;
    const bool glass = kind == kGlass || kind == kGlassThin;  // drawn as painted, no lightmap
    const Placed& p = placed[sf.texture];
    const bool mapped = L.by_lightmap(sf) && !glass && !field;  // a field is its own light
    const LmPlace* lp = mapped ? &lm_at[size_t(sf.lightmap)] : nullptr;
    const Lightmap* lmap = mapped ? &m.lightmaps[size_t(sf.lightmap)] : nullptr;
    // A face lit by its vertices (a 46 map's): its luxel blocks, a triangle each.
    const bool blocked = first_block[si] != UINT32_MAX && !glass && kind != kHidden;
    // Texture coordinates in texels: a family that stores whole textures is scaled by the
    // picture's size.
    const auto [texels_w, texels_h] = L.size_of(sf.texture);
    const MapPicture* pic = sf.texture < mips.size() ? &mips[sf.texture] : nullptr;
    const float st_scale[2] = {
        float(scale_of[sf.texture]) * (m.st_texels ? 1.0f : float(texels_w)) *
            (pic != nullptr ? pic->repeats[0] : 1.0f),
        float(scale_of[sf.texture]) * (m.st_texels ? 1.0f : float(texels_h)) *
            (pic != nullptr ? pic->repeats[1] : 1.0f)};
    // A plain face the light step left without a lightmap, on a version 29 or BSP2 map that has
    // lighting, gets no light at all: the light that reached it was none. Drawn black, as the
    // original game draws it (e4m4's start looks into a dark hall lit only by its flames). Quake
    // II's faces with no lightmap are its special ones, drawn lit full.
    const bool unlit = sf.lightmap < 0 && kind == kSolid && !m.light_rgb.empty() &&
                       (m.family == Family::v29 || m.family == Family::bsp2);
    // The surface's vertices: the indices are fanned over a face's own run of vertices.
    uint32_t lo = UINT32_MAX, hi = 0;
    for (uint32_t i = sf.first; i < sf.first + sf.count; ++i) {
      lo = std::min(lo, m.indices[i]);
      hi = std::max(hi, m.indices[i]);
    }
    // A teleporter's face is lit by the room it stands in: the baked light on the floor before it
    // (kTeleLit, read by the modern look's field); with none found it stays lit full.
    uint32_t tele_light = 0;
    if (kind == kTele && sf.count > 0 && !m.light_rgb.empty()) {
      if (!probed) probe = make_light_probe(m), probed = true;
      float mid[3] = {0, 0, 0};
      for (uint32_t v = lo; v <= hi; ++v)
        for (int k = 0; k < 3; ++k) mid[k] += m.vertices[v].pos[k] / float(hi - lo + 1);
      // The brightest floor along the line out of the face: the alcove a gate stands in is often
      // darker than the room it opens on.
      float best = -1;
      for (int step = 1; step <= kTeleLightSteps; ++step) {
        float at[3], rgb[3];
        for (int k = 0; k < 3; ++k)
          at[k] = mid[k] + kTeleLightOut * float(step) * m.vertices[lo].nrm[k];
        if (!light_below(probe, m, at, rgb, kTeleLightReach)) continue;
        const float sum = rgb[0] + rgb[1] + rgb[2];
        if (sum > best) best = sum, tele_light = tele_lit(rgb);
      }
    }
    if (sf.count == 0) continue;
    const uint32_t base = uint32_t(s.vertices.size());
    double box[4] = {1e30, 1e30, -1e30, -1e30}, level = 0;
    bool up = true;
    // The face's corners and triangles: the map's own, or a liquid's or a sky's cut on the grid the
    // 3D-card look places its texels by (TextureSource::warp_grid; a cut's corner made of the
    // face's first).
    std::vector<Vertex> corners(m.vertices.begin() + lo, m.vertices.begin() + hi + 1);
    std::vector<uint32_t> fan(m.indices.begin() + sf.first,
                              m.indices.begin() + sf.first + sf.count);
    for (uint32_t& i : fan) i -= lo;
    // The map vertex each corner was made from, and a blocked face's luxel a corner.
    std::vector<uint32_t> made_from(corners.size());
    std::iota(made_from.begin(), made_from.end(), lo);
    std::vector<std::array<float, 2>> luxel;
    if (blocked) {
      // No corner is shared: each triangle reads its own block.
      std::vector<Vertex> apart;
      apart.reserve(fan.size());
      made_from.clear();
      for (size_t i = 0; i < fan.size(); ++i) {
        apart.push_back(corners[fan[i]]);
        made_from.push_back(lo + fan[i]);
        const uint32_t block = first_block[si] + uint32_t(i / 3);
        const LmPlace& strip = strips[block / kStrip];
        const float x = float(strip.x + (block % kStrip) * kBlock) + (i % 3 == 1 ? 2.5f : 1.5f);
        const float y = float(strip.y) + (i % 3 == 2 ? 2.5f : 1.5f);
        luxel.push_back({x / float(s.light.width), y / float(s.light.height)});
        fan[i] = uint32_t(i);
      }
      corners = std::move(apart);
    }
    bool cut = false;
    const bool clouds =
        sf.kind == SurfaceKind::sky && (m.family == Family::v29 || m.family == Family::bsp2);
    if (source.warp_grid > 0 && (sf.kind == SurfaceKind::liquid || clouds) && kind != kHidden) {
      std::vector<WarpPoint> outline(corners.size()), points;
      for (size_t i = 0; i < corners.size(); ++i) {
        std::copy_n(corners[i].pos, 3, outline[i].pos);
        std::copy_n(corners[i].st, 2, outline[i].st);
      }
      std::vector<uint32_t> pieces;
      warp_grid(outline, float(source.warp_grid), source.warp_centre, &points, &pieces);
      if (!pieces.empty()) {
        const Vertex first = corners[0];
        corners.assign(points.size(), first);
        for (size_t i = 0; i < points.size(); ++i) {
          std::copy_n(points[i].pos, 3, corners[i].pos);
          std::copy_n(points[i].st, 2, corners[i].st);
        }
        fan = std::move(pieces);
        cut = true;
        s.warp_grid = true;
        s.warp_reach = float(source.warp_reach);
      }
    }
    // A glowing field's foot and top, up the map: it fades out toward its top (draw_data.hpp).
    float foot = 1e30f, crest = -1e30f;
    if (field)
      for (const Vertex& x : corners)
        foot = std::min(foot, x.pos[2]), crest = std::max(crest, x.pos[2]);
    for (uint32_t c = 0; c < uint32_t(corners.size()); ++c) {
      const uint32_t v = cut ? lo : made_from[c];
      const Vertex& x = corners[c];
      DrawVertex d{};
      double e[3];
      to_engine(x.pos, e);
      for (int k = 0; k < 3; ++k) d.pos[k] = float(e[k]);
      d.nrm[0] = x.nrm[0];
      d.nrm[1] = x.nrm[2];
      d.nrm[2] = x.nrm[1];
      d.st[0] = x.st[0] * st_scale[0];
      d.st[1] = x.st[1] * st_scale[1];
      if (blocked) {
        d.lm[0] = luxel[c][0];
        d.lm[1] = luxel[c][1];
      } else if (lp && lmap) {
        d.lm[0] = (float(lp->x) + 1 + x.lm[0] * float(lmap->width)) / float(s.light.width);
        d.lm[1] = (float(lp->y) + 1 + x.lm[1] * float(lmap->height)) / float(s.light.height);
      } else if (unlit) {
        d.lm[0] = d.lm[1] = -2;  // a lit Quake map's plain face with no lightmap: dark
      } else {
        d.lm[0] = d.lm[1] = -1;  // no lightmap: lit full (a liquid, the sky)
        // a liquid's face its map marks see-through: its opacity (bsp_draw.hpp's face_alpha)
        if (const float a = m.textures[sf.texture].alpha; sf.kind == SurfaceKind::liquid &&
                                                          kind != kHidden && kind != kWarpGlass &&
                                                          kind != kWarpGlassThin && a >= 0 && a < 1)
          d.lm[1] = a;
        if (field && kind == kTele) d.lm[1] = tele_below_top(x.pos[2], foot, crest);
      }
      d.rect[0] = float(p.x);
      d.rect[1] = float(p.y);
      d.rect[2] = float(p.w);
      d.rect[3] = float(p.h);
      d.kind = kind;
      d.source = v;
      d.lm2[0] = d.lm2[1] = -1;
      d.styles = 0xffffffffu;
      if (paged && (lp || blocked)) {
        d.styles = 0xffffff00u;  // one layer, always on
      } else if (lp) {
        for (uint32_t k = 0; k < sf.styles; ++k)
          d.styles &= ~(uint32_t(255 - sf.style[k]) << (8 * k));
      }
      // No lightmap: the word carries the room's light, and a 46 map's field its glow.
      if (kind == kTele)
        d.styles = tele_light | (m.textures[sf.texture].portal ? kTeleGlowMark : 0u);
      d.anim = anim_of[sf.texture] | (sf.flowing && kind != kSky ? kAnimFlowing : 0u);
      s.vertices.push_back(d);
      if (kind == kSolid && size_t(sf.texture) < hard_of.size() && hard_of[size_t(sf.texture)]) {
        s.marks.resize(s.vertices.size(), 0);
        s.marks.back() |= kKindPolished;
      }
      if (pic != nullptr && pic->reflection_blends && kind == kSolid) {
        const uint32_t r = reflection_of[sf.texture];
        const uint32_t at = r != UINT32_MAX ? reflection_frame[r] + 1 : 0;
        if (at != 0 && at <= kKindBlendFrames && size_t(v) * 4 + 3 < m.vertex_rgba.size()) {
          s.marks.resize(s.vertices.size(), 0);
          s.marks.back() |= kKindBlends | (at << kKindReflectShift) |
                            (uint32_t(m.vertex_rgba[size_t(v) * 4 + 3]) << kKindBlendShift);
        }
      } else if (shines_of[sf.texture] && kind == kSolid) {
        const uint32_t r = reflection_of[sf.texture];
        uint32_t mark = kKindFinish;
        if (r != UINT32_MAX)
          mark |= ((reflection_frame[r] + 1) << kKindReflectShift) |
                  (pic->reflection_lit ? kKindReflectLit : 0u) |
                  (pic->reflection_runs ? kKindReflectRuns : 0u);
        else
          mark |= kKindShines;
        s.marks.resize(s.vertices.size(), 0);
        s.marks.back() |= mark;
      }
      if (model_of[si] == 0) {
        for (int k = 0; k < 3; ++k)
          s.mins[k] = std::min(s.mins[k], e[k]), s.maxs[k] = std::max(s.maxs[k], e[k]);
      }
      box[0] = std::min(box[0], e[0]);
      box[1] = std::min(box[1], e[2]);
      box[2] = std::max(box[2], e[0]);
      box[3] = std::max(box[3], e[2]);
      level = e[1];
      up = up && d.nrm[1] > kLevelLiquid;
    }
    double area = 0;
    if (size_t(model_of[si]) < s.model_vertices.size()) {
      auto& run = s.model_vertices[size_t(model_of[si])];
      run[0] = std::min(run[0], base);
      run[1] = std::max(run[1], uint32_t(s.vertices.size()));
    }
    s.face_runs[si] = {uint32_t(s.indices.size()), uint32_t(fan.size())};
    for (const uint32_t i : fan) s.indices.push_back(base + i);
    for (size_t i = 0; i + 2 < fan.size(); i += 3) {
      const DrawVertex& a = s.vertices[base + fan[i]];
      const DrawVertex& b = s.vertices[base + fan[i + 1]];
      const DrawVertex& c = s.vertices[base + fan[i + 2]];
      const double ux = b.pos[0] - a.pos[0], uz = b.pos[2] - a.pos[2];
      const double vx = c.pos[0] - a.pos[0], vz = c.pos[2] - a.pos[2];
      area += 0.5 * std::fabs(ux * vz - uz * vx);
    }
    s.counts[std::min<uint32_t>(kind, kKinds - 1)] += uint32_t(fan.size()) / 3;
    if (kind == kTele && base < s.vertices.size()) {
      // A teleporter's face: its box and the way it faces, level; panels merge after the loop.
      const float* nv = s.vertices[base].nrm;
      const double hl = std::sqrt(double(nv[0]) * nv[0] + double(nv[2]) * nv[2]);
      if (hl > 0.5) {
        Portal f;
        f.normal[0] = nv[0] / hl;
        f.normal[2] = nv[2] / hl;
        f.normal[1] = 0;
        double flo[3] = {1e30, 1e30, 1e30}, fhi[3] = {-1e30, -1e30, -1e30};
        for (uint32_t v = base; v < uint32_t(s.vertices.size()); ++v)
          for (int k = 0; k < 3; ++k) {
            flo[k] = std::min(flo[k], double(s.vertices[v].pos[k]));
            fhi[k] = std::max(fhi[k], double(s.vertices[v].pos[k]));
          }
        for (int k = 0; k < 3; ++k) f.centre[k] = 0.5 * (flo[k] + fhi[k]);
        for (uint32_t v = base + 1; v < uint32_t(s.vertices.size()) && !f.round; ++v) {
          const float* nw = s.vertices[v].nrm;
          f.round = nv[0] * nw[0] + nv[1] * nw[1] + nv[2] * nw[2] < 0.99f;
        }
        f.width =
            std::abs(f.normal[2]) * (fhi[0] - flo[0]) + std::abs(f.normal[0]) * (fhi[2] - flo[2]);
        f.height = fhi[1] - flo[1];
        f.area = f.width * f.height;
        faces.push_back(f);
      }
    }
    // The world's tops, and those of a lava or a slime a map raises or drains (a model's).
    const int32_t model = model_of[si];
    const bool pool = kind == kSlime || kind == kLava || (kind == kWater && model == 0);
    if (pool && up && (model == 0 || on_top_of(m.models[size_t(model)], level))) {
      double cx = 0, cz = 0;
      for (uint32_t v = base; v < uint32_t(s.vertices.size()); ++v) {
        cx += s.vertices[v].pos[0];
        cz += s.vertices[v].pos[2];
      }
      const double nv = double(s.vertices.size() - base);
      // A top has the liquid under it and the air over it (the underside of a raised tank's
      // water faces up too, with the water over it).
      // A liquid's cell in any family (survey.hpp's `cell_at`: a 46 map's off its brushes).
      const auto liquid = [&](double dy) {
        const float f[3] = {float(cx / nv / kUnitM), float(cz / nv / kUnitM),
                            float((level + dy) / kUnitM)};
        const Cell c = cell_at(m, f);
        return c == Cell::water || c == Cell::slime || c == Cell::lava;
      };
      // Or it is painted on solid ground (a floor's lava channel whose brush players stand on), the
      // air over it all the same.
      const float bed[3] = {float(cx / nv / kUnitM), float(cz / nv / kUnitM),
                            float((level - 0.1) / kUnitM)};
      const bool painted = cell_at(m, bed) == Cell::solid;
      if (model == 0 && ((!painted && !liquid(-0.1)) || liquid(0.1))) continue;
      tops.push_back(Top{kind,
                         level,
                         {box[0], box[1], box[2], box[3]},
                         area,
                         {cx / nv, cz / nv},
                         m.textures[sf.texture].alpha,
                         model});
    }
  }
  for (auto& run : s.model_vertices)
    if (run[0] >= run[1]) run = {0, 0};
}

void group_pools(Loading& L) {
  Scene& s = L.s;
  const Map& m = L.m;
  std::vector<Top>& tops = L.tops;
  // ── The tops grouped: one kind, one level, boxes that touch ──
  // A group whose box is more than kPoolFilled times what its tops cover is split into rectangles,
  // two tops joined while their box is at most kRectFilled times theirs (an edge's rounding).
  constexpr double kPoolFilled = 1.15, kRectFilled = 1.02;
  std::vector<size_t> parent(tops.size());
  std::iota(parent.begin(), parent.end(), size_t{0});
  const auto root = [&](size_t i) {
    while (parent[i] != i) i = parent[i] = parent[parent[i]];
    return i;
  };
  for (size_t i = 0; i < tops.size(); ++i) {
    for (size_t j = i + 1; j < tops.size(); ++j) {
      const Top& a = tops[i];
      const Top& b = tops[j];
      if (a.kind != b.kind || a.model != b.model || std::fabs(a.level - b.level) > 0.02) continue;
      const double g = 0.05;
      if (a.box[0] > b.box[2] + g || b.box[0] > a.box[2] + g || a.box[1] > b.box[3] + g ||
          b.box[1] > a.box[3] + g)
        continue;
      parent[root(i)] = root(j);
    }
  }
  // Whether a surface drawn over `box` at the tops' level shows only where the tops `mem` lie:
  // where none does, the liquid going on under a cover (a bridge over it, a pillar standing in
  // it) or a wall at the level hides it. A floor open below the level (e1m6's walkway) does not.
  const auto box_of = [&](const std::vector<size_t>& mem, double box[4]) {
    box[0] = box[1] = 1e30;
    box[2] = box[3] = -1e30;
    for (const size_t i : mem) {
      for (int k = 0; k < 2; ++k) box[k] = std::min(box[k], tops[i].box[k]);
      for (int k = 2; k < 4; ++k) box[k] = std::max(box[k], tops[i].box[k]);
    }
  };
  const auto closed_over = [&](const std::vector<size_t>& mem, const double box[4]) {
    const double level = tops[mem[0]].level;
    const auto covered = [&](double x, double z) {
      for (const size_t i : mem) {
        const double* b = tops[i].box;
        if (x >= b[0] && x <= b[2] && z >= b[1] && z <= b[3]) return true;
      }
      const auto cell = [&](double dy) {
        const float f[3] = {float(x / kUnitM), float(z / kUnitM), float((level + dy) / kUnitM)};
        return cell_at(m, f);
      };
      const Cell under = cell(-0.1);
      return cell(0.05) == Cell::solid || under == Cell::water || under == Cell::slime ||
             under == Cell::lava;
    };
    double step = 0.25;
    while ((box[2] - box[0]) * (box[3] - box[1]) / (step * step) > 40000) step *= 1.5;
    const int nx = int((box[2] - box[0]) / step) + 1, nz = int((box[3] - box[1]) / step) + 1;
    for (int i = 0; i < nx; ++i)
      for (int j = 0; j < nz; ++j)
        if (!covered(std::min(box[0] + (i + 0.5) * step, box[2]),
                     std::min(box[1] + (j + 0.5) * step, box[3])))
          return false;
    return true;
  };
  // Pools of one kind and level a few metres apart (a room's water parted by pillars or a
  // walkway's piers) are one body where the surface between them is hidden: every body is one
  // of the few the renderer draws, and a pool left without one shows the rooms under it.
  {
    constexpr double kNearPools = 10;  // m
    for (bool joined = true; joined;) {
      joined = false;
      std::vector<std::vector<size_t>> members(tops.size());
      for (size_t i = 0; i < tops.size(); ++i) members[root(i)].push_back(i);
      for (size_t r = 0; r < tops.size() && !joined; ++r) {
        if (members[r].empty()) continue;
        double rb[4];
        box_of(members[r], rb);
        for (size_t q = r + 1; q < tops.size() && !joined; ++q) {
          if (members[q].empty() || tops[q].kind != tops[r].kind ||
              tops[q].model != tops[r].model || std::fabs(tops[q].level - tops[r].level) > 0.02)
            continue;
          double qb[4];
          box_of(members[q], qb);
          if (rb[0] > qb[2] + kNearPools || qb[0] > rb[2] + kNearPools ||
              rb[1] > qb[3] + kNearPools || qb[1] > rb[3] + kNearPools)
            continue;
          std::vector<size_t> both = members[r];
          both.insert(both.end(), members[q].begin(), members[q].end());
          double jb[4];
          box_of(both, jb);
          if (!closed_over(both, jb)) continue;
          parent[q] = r;
          joined = true;
        }
      }
    }
  }
  // A pool whose box its tops fill only in part (a C of lava round a walkway that lies below it:
  // e1m6's) is drawn as the rectangles its tops make, merged only while their box stays filled, so
  // no surface is drawn over the floor between them; a pool that fills its box, or whose box is
  // hidden where its tops are not, stays one.
  {
    const auto box_area = [](const double b[4]) { return (b[2] - b[0]) * (b[3] - b[1]); };
    std::vector<std::vector<size_t>> members(tops.size());
    for (size_t i = 0; i < tops.size(); ++i) members[root(i)].push_back(i);
    for (std::vector<size_t>& mem : members) {
      if (mem.size() < 2) continue;
      double box[4], filled = 0;
      box_of(mem, box);
      for (const size_t i : mem) filled += box_area(tops[i].box);
      if (box_area(box) <= kPoolFilled * filled || closed_over(mem, box)) continue;
      // Rectangles: each top its own, two merged while their joint box is no bigger than both.
      struct Rect {
        double box[4], area;
        std::vector<size_t> tops;
      };
      std::vector<Rect> rects;
      rects.reserve(mem.size());
      for (const size_t i : mem)
        rects.push_back({{tops[i].box[0], tops[i].box[1], tops[i].box[2], tops[i].box[3]},
                         box_area(tops[i].box),
                         {i}});
      for (bool merged = true; merged;) {
        merged = false;
        for (size_t a = 0; a < rects.size() && !merged; ++a)
          for (size_t c = a + 1; c < rects.size() && !merged; ++c) {
            const double j[4] = {std::min(rects[a].box[0], rects[c].box[0]),
                                 std::min(rects[a].box[1], rects[c].box[1]),
                                 std::max(rects[a].box[2], rects[c].box[2]),
                                 std::max(rects[a].box[3], rects[c].box[3])};
            if (box_area(j) > kRectFilled * (rects[a].area + rects[c].area)) continue;
            for (int k = 0; k < 4; ++k) rects[a].box[k] = j[k];
            rects[a].area += rects[c].area;
            rects[a].tops.insert(rects[a].tops.end(), rects[c].tops.begin(), rects[c].tops.end());
            rects.erase(rects.begin() + static_cast<std::ptrdiff_t>(c));
            merged = true;
          }
      }
      // Each rectangle its own group, rooted at its first top.
      for (const Rect& r : rects)
        for (const size_t i : r.tops) parent[i] = r.tops[0];
    }
  }
  std::vector<int> group(tops.size(), -1);
  for (size_t i = 0; i < tops.size(); ++i) {
    const size_t r = root(i);
    if (group[r] < 0) {
      group[r] = int(s.liquids.size());
      LiquidPatch lp;
      lp.kind = tops[i].kind;
      lp.level = tops[i].level;
      lp.model = tops[i].model;
      lp.box[0] = lp.box[1] = 1e30;
      lp.box[2] = lp.box[3] = -1e30;
      s.liquids.push_back(lp);
    }
    LiquidPatch& lp = s.liquids[size_t(group[r])];
    lp.box[0] = std::min(lp.box[0], tops[i].box[0]);
    lp.box[1] = std::min(lp.box[1], tops[i].box[1]);
    lp.box[2] = std::max(lp.box[2], tops[i].box[2]);
    lp.box[3] = std::max(lp.box[3], tops[i].box[3]);
    if (tops[i].area > lp.largest) {
      lp.largest = tops[i].area;
      lp.centre[0] = tops[i].centre[0];
      lp.centre[1] = tops[i].centre[1];
    }
    lp.area += tops[i].area;
    lp.alpha = lp.alpha < 0 ? tops[i].alpha : std::min(lp.alpha, tops[i].alpha);
  }
  s.model_pools.assign(m.models.size(), 0);
  for (const LiquidPatch& p : s.liquids)
    if (p.model > 0) s.model_pools[size_t(p.model)] = 1;
  std::sort(s.liquids.begin(), s.liquids.end(),
            [](const LiquidPatch& a, const LiquidPatch& b) { return a.area > b.area; });
  for (const LiquidPatch& p : s.liquids) fprintf(stderr, "DBGLIQ %d level %.2f box %.1f %.1f %.1f %.1f area %.1f alpha %.2f model %d\n", int(p.kind), p.level/kUnitM, p.box[0]/kUnitM,p.box[1]/kUnitM,p.box[2]/kUnitM,p.box[3]/kUnitM, p.area, p.alpha, int(p.model));
}

void merge_panels(Loading& L) {
  Scene& s = L.s;
  std::vector<Portal>& faces = L.faces;
  // ── The teleporters' panels: faces facing one way, in one plane, touching or nearly ──
  {
    struct Box {
      Portal p;
      double lo[3], hi[3];
    };
    std::vector<Box> panels;
    for (const Portal& f : faces) {
      double lo[3], hi[3];
      const double half[3] = {0.5 * f.width * std::abs(f.normal[2]), 0.5 * f.height,
                              0.5 * f.width * std::abs(f.normal[0])};
      for (int k = 0; k < 3; ++k) lo[k] = f.centre[k] - half[k], hi[k] = f.centre[k] + half[k];
      Box* into = nullptr;
      for (Box& b : panels) {
        const double facing = b.p.normal[0] * f.normal[0] + b.p.normal[2] * f.normal[2];
        const double plane = (f.centre[0] - b.p.centre[0]) * f.normal[0] +
                             (f.centre[2] - b.p.centre[2]) * f.normal[2];
        bool near = facing > 0.9 && std::abs(plane) < 0.3;
        for (int k = 0; k < 3 && near; ++k) near = lo[k] < b.hi[k] + 0.5 && hi[k] > b.lo[k] - 0.5;
        if (near) {
          into = &b;
          break;
        }
      }
      if (!into) {
        panels.push_back({f, {lo[0], lo[1], lo[2]}, {hi[0], hi[1], hi[2]}});
        continue;
      }
      for (int k = 0; k < 3; ++k) {
        into->lo[k] = std::min(into->lo[k], lo[k]);
        into->hi[k] = std::max(into->hi[k], hi[k]);
      }
      into->p.area += f.area;
      into->p.round = into->p.round || f.round;
    }
    for (Box& b : panels) {
      Portal& p = b.p;
      for (int k = 0; k < 3; ++k) p.centre[k] = 0.5 * (b.lo[k] + b.hi[k]);
      p.width =
          std::abs(p.normal[2]) * (b.hi[0] - b.lo[0]) + std::abs(p.normal[0]) * (b.hi[2] - b.lo[2]);
      p.height = b.hi[1] - b.lo[1];
      s.portals.push_back(p);
    }
    std::sort(s.portals.begin(), s.portals.end(),
              [](const Portal& a, const Portal& b) { return a.area > b.area; });
  }
}

}  // namespace ge::brush::app::detail::draw_data
