// The window's models (world_models.hpp) on the GPU: created, prepared each frame (lit, shelled,
// shadowed, glowing) and encoded.
//
// ge:summary The window's models: created, prepared each frame and drawn
// ge:keywords world-models create_models prepare_models encode_models bubbles r_bubbles_share
// ge:keywords shells hologram glow-discs
// ge:skill render shooter morph
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/classic/map_look.hpp"
#include "shooters_edge/client/module/client_module.hpp"

#include "shooters_edge/client/effects/burning.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "assets/image.hpp"
#include "assets/tga.hpp"
#include "bsp/light_probe.hpp"
#include "bsp/read.hpp"
#include "bsp/survey.hpp"
#include "core/output.hpp"
#include "morph/read.hpp"
#include "render/sprite_shapes.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/models.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"
#include "shooters_edge/classic/enhance/shells.hpp"
#include "shooters_edge/classic/figure_frames.hpp"
#include "shooters_edge/classic/flash_blend.hpp"
#include "shooters_edge/classic/own_figure.hpp"
#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/effects/power_shells.hpp"
#include "shooters_edge/client/figures/model_lamps.hpp"
#include "shooters_edge/client/figures/model_shadow.hpp"
#include "shooters_edge/client/world/item_motion.hpp"
#include "shooters_edge/client/world/world_models_internal.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_look.hpp"
#endif
#include "vfs/search.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;
namespace mo = ge::morph;
namespace br = ge::bsp;
namespace ba = ge::bsp::app;

using namespace detail::world_models;

namespace {

constexpr double kFlareM = 1.3, kBubbleM = 0.07, kBubbleWobbleM = 0.015;
// A map's own flares (Map::flares): drawn this far out at most (units), each this wide (m), as
// bright over its wall as a lamp's (the sprites' glow), from the light's colour (brightest channel
// 1) washed this far toward the white of its hot middle.
constexpr double kMapFlareReach = 2048, kMapFlareM = 0.9, kMapFlareGlow = 2.5, kMapFlareWhite = 0.3;

// Whether the bubble the server moves as `entity` is one of the `share` (0..1) drawn: a fixed pick
// by its number, so a bubble kept stays kept all the way up and a column thins evenly.
bool bubble_kept(int entity, double share) {
  if (share >= 1) return true;
  return double(uint32_t(entity) * 2654435761u % 1000u) < share * 1000;
}

// A material's light eased past kMaterialKnee (world_models.hpp), its colour kept.
void ease_material_light(gr::MorphDraw& g) {
  float top = 0;
  for (int c = 0; c < 3; c++) top = std::max(top, g.ambient[c] + g.shade[c]);
  if (top <= kMaterialKnee) return;
  const float past = top - kMaterialKnee;
  const float eased = kMaterialKnee + past / (1 + past / (kMaterialMost - kMaterialKnee));
  for (int c = 0; c < 3; c++) {
    g.ambient[c] *= eased / top;
    g.shade[c] *= eased / top;
  }
}

constexpr float kRelightUnits = 1;  // a move that takes the light again

// How far from a lamp toward a model its line to the model starts (units): a torch's light stands
// inside the wall it hangs on.
constexpr double kLampOffWallUnits = 16;

// Quake II's blaster bolt in the modern look (InPlace::full_lit_once): its painted colour at
// this many times the eye's white, bright enough to bloom, low enough that the tone keeps its hue.
constexpr float kBoltLevel = 1.8f;

constexpr float kHologramShellUnits = 0.5f;  // an item hologram's shell out from its faces

// A power's shell over the plain draw `plain` (power_shells.hpp): the same model, pose and
// motion, pushed out along its normals, one flat colour, see-through; its colour pulses with the
// glow.
void add_shell(WorldModels& m, const Placed& p, const PowerLook& look, const gr::MorphDraw& plain,
               double t) {
  if (m.morph_draws.size() >= gr::kMaxMorphDraws) return;
  gr::MorphDraw shell = plain;
  shell.figure = -1;
  shell.shell_push = float(kShellPushUnits * br::kUnitM) * p.scale;
  for (int c = 0; c < 3; c++) shell.shell[c] = look.shell_rgb[c];
  if (look.pulse) power_pulse(shell.shell, t);
  shell.alpha = kShellAlpha;
  shell.burn = {};
  shell.blood = {};
  m.morph_draws.push_back(shell);
}

// An item coming back (r_respawns): its light turned toward the hologram's blue by `blue`, lit
// evenly (a projection carries its own light, no shading side).
void hologram_light(gr::MorphDraw& g, float blue) {
  for (int c = 0; c < 3; c++) {
    const float own = g.ambient[c] + g.shade[c];
    const float b = ge::classic::kHologramBlue[c] * std::max(0.6f, own);
    g.ambient[c] += blue * (b - g.ambient[c]);
    g.shade[c] *= 1 - blue;
  }
  g.glow *= 1 - 0.5f * blue;
}

// Its blue shell over the plain draw, a little out from it, see-through by `holo_shell`.
void add_hologram_shell(WorldModels& m, const Placed& p, const gr::MorphDraw& plain) {
  if (m.morph_draws.size() >= gr::kMaxMorphDraws) return;
  gr::MorphDraw shell = plain;
  shell.figure = -1;
  shell.shell_push = float(kHologramShellUnits * br::kUnitM) * p.scale;
  for (int c = 0; c < 3; c++) shell.shell[c] = ge::classic::kHologramBlue[c];
  shell.alpha = p.holo_shell;
  shell.burn = {};
  shell.blood = {};
  m.morph_draws.push_back(shell);
}

// Its ground shadow (model_shadow.hpp) under the plain draw `plain`: the same model, pose and
// motion squashed onto the floor `lit` found under it, black, see-through; `quake_light` Quake's
// fixed lean (the 29 family's maps), else Quake II's along the way it faces.
void add_shadow(WorldModels& m, const Placed& p, const ModelKind& k, const WorldModels::Lit& lit,
                int mode, bool quake_light, const gr::MorphDraw& plain) {
  if (m.morph_draws.size() >= gr::kMaxMorphDraws) return;
  float radius = 0;
  if (mode >= 2 && plain.model < m.shapes.size()) {
    auto [found, fresh] = m.radius.try_emplace(plain.model, 0.0f);
    const bool body = p.fallen >= 0;  // its pool model's frames are written as it falls
    if ((fresh || body) && !m.shapes[plain.model].positions.empty()) {
      const std::vector<float>& f = m.shapes[plain.model].positions[body ? plain.now.frame_a : 0];
      float most = 0;
      for (size_t i = 0; i + 2 < f.size(); i += 3)
        most = std::max(most, f[i] * f[i] + f[i + 1] * f[i + 1] + f[i + 2] * f[i + 2]);
      found->second = std::sqrt(most);
    }
    radius = found->second * p.scale / float(br::kUnitM);
  }
  const Shadow s = shadow_of({.mode = mode,
                              .animated = k.is == ModelKind::Is::alias,
                              .see_through = p.alpha < 1,
                              .no_shadow = p.no_shadow,
                              .floor_found = lit.floor_found,
                              .floor_up = lit.floor.up,
                              .height_units = p.origin.z - lit.floor.z,
                              .radius_units = radius,
                              .yaw_deg = p.angles.y,
                              .fixed_light = quake_light});
  if (s.alpha <= 0) return;
  gr::MorphDraw shadow = plain;
  shadow.figure = -1;
  shadow.flat = true;
  shadow.cut = false;  // the own body's shadow is the whole figure's
  shadow.flat_y = float(double(lit.floor.z + kShadowLiftUnits) * br::kUnitM);
  shadow.flat_lean[0] = s.lean_x;  // the map's x is the engine's x, its y the engine's z
  shadow.flat_lean[1] = s.lean_y;
  shadow.shell[0] = shadow.shell[1] = shadow.shell[2] = 0;
  shadow.alpha = s.alpha;
  shadow.burn = {};
  shadow.blood = {};
  m.morph_draws.push_back(shadow);
}

// The shown brightness (0..1) a glow disc's added colour is matched over: a classic map's dark
// wall's, where the discs mostly fall.
constexpr double kGlowOverShown = 0.15;

// gl_flashblend: each of the moment's `lights` a glow disc turned to the eye, added to the picture
// (shooters_edge/classic/flash_blend.hpp, QuakeWorld's colours), none for the player's own
// (`self`); an eye inside one tints the screen instead (`flash_tint`).
void add_glow_discs(WorldModels& m, const gr::FrameView& view,
                    std::span<const ba::DynamicLight> lights, int self) {
  for (const ba::DynamicLight& l : lights) {
    if (l.aimed) continue;
    ge::classic::FlashIn in{.radius_units = l.radius / br::kUnitM,
                            .game = ge::classic::FlashGame::quakeworld,
                            .own = self != 0 && l.entity == self};
    for (int a = 0; a < 3; a++) {  // map units, axes as the engine's: the rule turns no axis
      in.light[a] = l.pos[a] / br::kUnitM;
      in.colour[a] = l.colour[a];
      in.eye[a] = view.eye[a] / br::kUnitM;
    }
    const ge::classic::Glow g = ge::classic::flash_glow(in);
    m.flash_tint = std::max(m.flash_tint, g.tint);
    if (!g.disc || !m.has_sprites || m.glow_disc == ModelKind::kNone ||
        m.sprite_draws.size() >= gr::kMaxSprites)
      continue;
    gr::SpriteDraw s;
    s.frame = m.glow_disc;
    s.facing = gr::SpriteFacing::parallel;
    s.blend = gr::SpriteBlend::add;
    s.outdoor = 0;
    s.smooth = true;
    // At the classic frame's own white (post.hpp's PostSettings::display: a white face's luminance
    // times the lightmaps' brightness, 2), not the sprites' 1.
    s.glow = 2;
    s.scale = float(2 * g.radius_units * br::kUnitM / kGlowDiscPx);
    // The classic renderer added the disc's colour to the colours shown; the frame here adds in
    // linear light, where the same colour over a lit wall would all but vanish. So the disc adds
    // the linear step that takes a shown colour of kGlowOverShown up by the disc's colour.
    for (int c = 0; c < 3; c++)
      s.colour[c] =
          float(std::pow(kGlowOverShown + g.colour[c], 2.2) - std::pow(kGlowOverShown, 2.2));
    for (int a = 0; a < 3; a++) s.position[a] = s.last[a] = g.centre[a] * br::kUnitM;
    m.sprite_draws.push_back(s);
  }
}

// The map's own flares under r_flares (46's billboards at its lights, one a lamp): each within
// reach whose light faces the eye, nearest first while the sprites have room, as a glow in its
// light's colour.
void add_map_flares(WorldModels& m, const gr::FrameView& view) {
  if (!m.has_sprites || m.map_flare == ModelKind::kNone) return;
  const float eye[3] = {float(view.eye[0] / br::kUnitM), float(view.eye[2] / br::kUnitM),
                        float(view.eye[1] / br::kUnitM)};
  thread_local std::vector<std::pair<double, size_t>> near;
  near.clear();
  for (size_t i = 0; i < m.lamp_flares.size(); i++) {
    const br::LampFlare& lamp = m.lamp_flares[i];
    double dist_sq = 0;
    for (size_t a = 0; a < 3; a++) {
      const double d = double(eye[a]) - double(lamp.flare.origin[a]);
      dist_sq += d * d;
    }
    if (dist_sq > kMapFlareReach * kMapFlareReach || !br::lamp_faces(lamp, eye)) continue;
    near.push_back({dist_sq, i});
  }
  std::sort(near.begin(), near.end());
  for (const auto& [dist_sq, i] : near) {
    if (m.sprite_draws.size() >= gr::kMaxSprites) break;
    const br::LampFlare& lamp = m.lamp_flares[i];
    gr::SpriteDraw s;
    s.frame = m.map_flare;
    s.facing = gr::SpriteFacing::parallel;
    s.blend = gr::SpriteBlend::add;
    s.outdoor = 0;
    s.smooth = true;
    s.glow = float(kMapFlareGlow * m.map_flares);
    s.scale = float(kMapFlareM * m.map_flares / kFlarePx);
    const float* colour = lamp.flare.colour;
    const float top = std::max({colour[0], colour[1], colour[2], 1e-3f});
    for (int c = 0; c < 3; c++)
      s.colour[c] = float(kMapFlareWhite + (1 - kMapFlareWhite) * colour[c] / top);
    float at[3];
    br::lamp_flare_at(lamp, eye, at);
    double w[3];
    to_world({at[0], at[1], at[2]}, w);
    for (int a = 0; a < 3; a++) s.position[a] = s.last[a] = float(w[a]);
    m.sprite_draws.push_back(s);
  }
}

// The signs over players' heads: each picture facing the eye at its own white whatever the room,
// sharp enough to read, hidden by the depth of what stands before it.
void add_signs(WorldModels& m, std::span<const SignDraw> signs) {
  if (!m.has_sprites || m.signs == ModelKind::kNone) return;
  for (const SignDraw& sign : signs) {
    if (m.sprite_draws.size() >= gr::kMaxSprites) return;
    gr::SpriteDraw s;
    s.frame = m.signs + uint32_t(sign.picture);
    s.facing = gr::SpriteFacing::parallel;
    s.blend = gr::SpriteBlend::over;
    s.outdoor = 0;
    s.smooth = true;
    s.glow = 1;
    s.scale = float(2 * double(sign.radius) * br::kUnitM / kSignPx);
    s.colour[3] = sign.alpha;
    double w[3];
    to_world(sign.at, w);
    for (int a = 0; a < 3; a++) s.position[a] = s.last[a] = w[a];
    m.sprite_draws.push_back(s);
  }
}

constexpr float kHungAll = 0.4f;     // the share of a hung lamp's light it takes on every side
constexpr float kHungTakes = 0.75f;  // of its wall's light: its own bulb is behind the metal

// A LAMP OF THE ROOM (hung_lamps.hpp) in the living light: lit as the ceiling or wall it hangs on
// is there, most of it on the side turned to the room. Its lightmap's light was read far under it,
// grey and even, and the lamp stood out of the room.
void hung_light(const WorldModels& m, const Placed& p, gr::MorphDraw& g) {
  double at[3], out[3];
  to_world(p.origin, at);
  for (int k = 0; k < 3; ++k) out[k] = double{p.hung_on[k]};
  float wall[3];
  if (!m.room_light || !m.room_light(at, out, wall)) return;
  for (int k = 0; k < 3; ++k) {
    g.ambient[k] = kHungTakes * kHungAll * wall[k];
    g.shade[k] = kHungTakes * (1 - kHungAll) * wall[k];
    g.shade_dir[k] = p.hung_on[k];
  }
  g.shade_back = 0;
}

}  // namespace

void create_models(ge::gpu::Device& d, ge::gpu::PipelineSet& pipelines, WorldModels& m,
                   const wgpu::BindGroupLayout& frame, ModelsRead read) {
  m.kinds = std::move(read.kinds);
  m.alias_pitch_up = read.alias_pitch_up;
  m.brush_of = std::move(read.brush_of);
  m.brushes = read.brushes;
  m.probe = std::move(read.probe);
  m.player_skins = std::move(read.player_skins);
  m.figures = std::move(read.figures);
  m.figure_carried = std::move(read.figure_carried);
  m.figure_first_skins = std::move(read.figure_first_skins);
  m.figure_kinds = std::move(read.figure_kinds);
  m.vweps = read.vweps;
  m.lamp_kinds = read.lamp_kinds;
  m.game_torch = read.game_torch;
  std::copy_n(read.map_torch, 2, m.map_torch);
  m.glow_disc = read.glow_disc;
  m.map_flare = read.map_flare;
  m.signs = read.signs;
  m.lamp_flares = std::move(read.lamp_flares);
  m.skin_files = std::move(read.skin_files);
  m.files = read.files;
  m.palette = std::move(read.palette);
  m.skin_fullbrights = read.skin_fullbrights;
  m.map_flares = read.map_flares;
  m.slots = {};
  m.figure_memo = {};  // it names the shapes about to go
  m.living_made = false;
  std::vector<LeftOut> left = take_past_room(read, m, d.limits.maxStorageBufferBindingSize);
  std::vector<gr::MorphModel>& morphs = read.morphs;
  const std::vector<gr::SpriteFrame>& frames = read.frames;
  if (!morphs.empty()) {
    m.has_morph = gr::create_morph(d, pipelines, m.morph, frame, morphs, read.ramps,
                                   m.skin_files.empty() ? 0 : uint32_t(kSkinSlots));
    m.room_in_morph = false;
    if (!m.has_morph)
      ge::core::output::status(
          "shooters_edge: the models' skins do not fit the atlas; models not drawn");
  }
  // The frames, triangles and coordinates kept for the ash and the fallen; the skins are the GPU's
  // alone.
  m.fallen = {};
  m.fallen.pool = std::move(read.fallen);
  place_fallen_pool(morphs, m.fallen.pool);
  m.talking = std::move(read.talking);
  place_talk_pool(morphs, m.talking);
  give_back(morphs, std::move(left));
  m.shapes.clear();
  m.shapes.reserve(morphs.size());
  for (gr::MorphModel& mm : morphs) {
    gr::MorphModel shape;
    shape.positions = std::move(mm.positions);
    shape.indices = std::move(mm.indices);
    shape.uv = std::move(mm.uv);
    m.shapes.push_back(std::move(shape));
  }
  for (size_t i = 0; m.fallen.pool.there() && i < size_t(kFallenPlaces) * 2; i++) {
    const size_t model = m.fallen.pool.first + i;  // empty until a body lies there
    m.shapes[model].indices.clear();
    if (model < m.morph.index_counts.size()) m.morph.index_counts[model] = 0;
  }
  for (size_t i = 0; m.talking.there() && i < m.talking.models(); i++) {
    const size_t model = m.talking.first + i;
    if (model < m.morph.index_counts.size()) m.morph.index_counts[model] = 0;
  }
  if (!frames.empty()) {
    m.has_sprites = gr::create_sprites(d, pipelines, m.sprites, frame, frames);
    if (!m.has_sprites)
      ge::core::output::status("shooters_edge: the sprites do not fit the atlas; not drawn");
  }
}

// The modern look's light on a brush item (Quake's health and ammo boxes, its exploding crates)
// never under the classic look's (InPlace::own_light_items): the item map's own light, the level
// its brightest face was built with (`own`, already at the frame's brightness and tint), is the
// least its face turned full to the light is lit by, so a box in a dark corner reads as it did at
// r_quality 0 instead of going black where the floor's light is low, and no brighter than its
// brightest face there. The shading's form is kept: both parts are raised alike.
void lift_to_own_light(gr::MorphDraw& g, const float own[3]) {
  constexpr ge::classic::ModelLight kPlain;
  constexpr float kWhole = kPlain.ambient + kPlain.shade;  // a face turned full to the light
  for (int c = 0; c < 3; c++) {
    const float lit = g.ambient[c] + g.shade[c];  // its brightest face
    if (!(own[c] > lit)) continue;
    if (lit <= 0) {
      g.ambient[c] = own[c] * kPlain.ambient / kWhole;
      g.shade[c] = own[c] * kPlain.shade / kWhole;
      continue;
    }
    g.ambient[c] *= own[c] / lit;
    g.shade[c] *= own[c] / lit;
  }
}

void prepare_models(ge::gpu::Device& d, WorldModels& m, const br::Map& map,
                    std::span<const Placed> placed, const gr::FrameView& view, double brightness,
                    double minlight, bool smooth, const InPlace& in_place,
                    std::span<const ge::bsp::app::DynamicLight> dynamic, double dynamic_strength,
                    const Burning* burning,
                    std::span<const std::pair<int, gr::MorphBlood>> bloodied,
                    const effects::LightWay* way) {
  list_worn_pictures(m, placed);
  const bool bare_flames = in_place.flames;
  m.quiet_guns = in_place.guns;
  const ge::classic::ModelLight& by = ge::classic::map_look(map).models;  // its map's rule
  m.morph_draws.clear();
  m.sprite_draws.clear();
  m.near.clear();
  m.slots.frame++;
  // The lamps a model is shaded by (model_lamps.hpp): every light the map placed, once a frame.
  if (way != nullptr) {
    if (!way->placed.empty())
      lamps_of(way->placed, m.lamps);
    else
      lamps_of(way->lamps, m.lamps);
  }
  for (size_t i = 0; i < placed.size(); i++) {
    const Placed& p = placed[i];
    if (size_t(p.modelindex) >= m.kinds.size()) continue;
    if (m.kinds[size_t(p.modelindex)].is == ModelKind::Is::none) continue;
    double w[3];
    to_world(p.origin, w);
    const double dx = w[0] - view.eye[0], dy = w[1] - view.eye[1], dz = w[2] - view.eye[2];
    m.near.push_back({dx * dx + dy * dy + dz * dz, i});
  }
  // The nearest first, so a crowded map drops the far ones.
  std::sort(m.near.begin(), m.near.end());
  const double t = view.time_s;
  Placed cycled;
  for (const auto& [dist, i] : m.near) {
    const Placed& p = placed[i].q2_anim > 0 ? (cycled = q2_cycled(placed[i], t)) : placed[i];
    Worn worn;
    const ModelKind& k = drawn_kind(m, p, &worn);
    double w[3];
    to_world(p.origin, w);
    // Unsynced copies each start their loop at their own moment.
    const double at = k.synced ? t : t + double(uint32_t(p.entity) * 2654435761u % 1000) * 1e-3;
    if (k.is == ModelKind::Is::sprite) {
      if (!m.has_sprites || m.sprite_draws.size() >= gr::kMaxSprites) continue;
      // Only a share of the bubbles the game blows is drawn, in either look (r_bubbles_share).
      if (k.effect == "bubbles" && !bubble_kept(p.entity, in_place.bubbles_share)) continue;
      if (k.effect == "explosion" && in_place.explosions) continue;
      const bool flare = k.made != ModelKind::kNone && k.effect == "flare" && in_place.flares;
      const bool bubble = k.made != ModelKind::kNone && k.effect == "bubbles" && in_place.bubbles;
      if (k.effect == "glow" && k.made != ModelKind::kNone) {
        // Another game's shot drawn as its glow: its picture facing the eye, added over the scene,
        // turned as its material turns it.
        gr::SpriteDraw s;
        s.frame = k.made;
        s.facing = gr::SpriteFacing::parallel_oriented;
        s.roll = float(std::fmod(double(k.glow_spin) * t, 360.0) * 3.14159265358979 / 180);
        s.blend = gr::SpriteBlend::add;
        s.scale = k.glow_scale;
        s.glow = 1;
        s.outdoor = 0;
        s.smooth = true;
        for (int a = 0; a < 3; a++) s.position[a] = s.last[a] = w[a];
        m.sprite_draws.push_back(s);
        continue;
      }
      if (flare || bubble) {
        gr::SpriteDraw s;
        s.frame = k.made;
        s.facing = gr::SpriteFacing::parallel;
        s.outdoor = 0;
        s.smooth = true;
        if (flare) {
          s.blend = gr::SpriteBlend::add;
          s.scale = float(kFlareM / kFlarePx);
          s.glow = 2.5f;  // a lamp outshines the wall it hangs on
          s.colour[0] = 1.0f, s.colour[1] = 0.74f, s.colour[2] = 0.42f;  // the globe's warm flame
          for (int a = 0; a < 3; a++) s.position[a] = s.last[a] = w[a];
          m.sprite_draws.push_back(s);
          continue;
        }
        s.blend = gr::SpriteBlend::over;
        s.glow = 0.7f;  // its rim catches the room's light
        // Each its own phase, so a column of bubbles never wobbles as one.
        const double ph = double(uint32_t(p.entity) * 2654435761u % 6283) * 1e-3;
        double c[3] = {w[0], w[1], w[2]};
        c[0] += kBubbleWobbleM * std::sin(t * 2 * 3.14159265358979 * 2.7 + ph);
        c[2] += kBubbleWobbleM * std::cos(t * 2 * 3.14159265358979 * 2.3 + ph * 1.3);
        s.scale = float(kBubbleM / kBubblePx);
        for (int a = 0; a < 3; a++) s.position[a] = s.last[a] = c[a];
        m.sprite_draws.push_back(s);
        continue;
      }
      gr::SpriteDraw s;
      s.frame = k.first + models::frame_in(k.frames, p.frame, at);
      for (int c = 0; c < 3; c++) s.position[c] = s.last[c] = w[c];
      s.facing = k.facing;
      const float ang[3] = {p.angles.x, p.angles.y, p.angles.z};
      models::rotation_of(ang, false, s.rotation);
      s.roll = float(p.angles.z * 3.14159265358979323846 / 180);
      s.scale = float(br::kUnitM);
      s.glow = 1;  // a sprite lights itself
      s.outdoor = 0;
      s.smooth = smooth;
      if (by.sprites_fade && p.alpha < 1) {
        s.blend = gr::SpriteBlend::over;
        s.colour[3] = p.alpha;
      }
      // Under filtered pictures its frames are drawn between (r_lerpmodels, as a model's are):
      // the frame it is leaving, and the new one faded in over it as the game's step goes by.
      // Added light shares itself out between the two; a crisp look steps as it always did.
      if (smooth && p.lerp && p.frame_from >= 0 && p.frame_from != p.frame && p.frame_f < 1 &&
          m.sprite_draws.size() + 1 < gr::kMaxSprites) {
        const float f = std::clamp(p.frame_f, 0.0f, 1.0f);
        gr::SpriteDraw leaving = s;
        leaving.frame = k.first + models::frame_in(k.frames, p.frame_from, at);
        if (s.blend == gr::SpriteBlend::add) {
          for (int c = 0; c < 3; c++) leaving.colour[c] *= 1 - f, s.colour[c] *= f;
        } else {
          s.blend = gr::SpriteBlend::over;
          s.colour[3] *= f;
        }
        m.sprite_draws.push_back(leaving);
      }
      m.sprite_draws.push_back(s);
      continue;
    }
    if (!m.has_morph || m.morph_draws.size() >= gr::kMaxMorphDraws) continue;
    gr::MorphDraw g;
    g.model = bare_flames && k.bare != ModelKind::kNone ? k.bare : k.first;
    uint32_t frame_a = 0, frame_b = 0;
    float blend = 0;
    if (k.is == ModelKind::Is::alias) {
      g.model += models::frame_in(k.skins, p.skin, at);
      frames_of(k, p, at, frame_a, frame_b, blend);
      if (m.quiet_guns) without_flash(k, frame_a, frame_b);
    }
    for (int c = 0; c < 3; c++) g.now.position[c] = w[c];
#if SE_BUILT_Q2
    if (p.bobs && !in_place.items_still)
      g.now.position[1] += float(ge::classic::q2_bob_units(t) * br::kUnitM);
#endif
    float ang[3];
    drawn_angles(k, p, t, ang);
    if (in_place.roll_hack && p.entity > 0 && p.entity <= sh::kMaxClients &&
        p.entity != in_place.self)
      ang[2] = -ang[2];  // cl_rollhack: another player's lean the other way
    models::rotation_of(ang, k.is == ModelKind::Is::alias && m.alias_pitch_up, g.now.rotation);
    g.now.frame_a = frame_a;
    g.now.frame_b = frame_b;
    g.now.blend = blend;
    g.now.scale = p.scale;
    if (!k.held_at.empty()) hold_in_place(k.held_at, g.now);
    const auto last = m.last_pose.find(p.entity);
    // A fallen body: its own mesh in the pool, in the skin of the figure it was.
    const FallenMesh* fallen = p.fallen >= 0 ? &m.fallen.pool.mesh[size_t(p.fallen)] : nullptr;
    if (fallen != nullptr) {
      g.model = m.fallen.pool.skin(p.fallen);
      g.now = fallen->now;
      g.last = fallen->last;
    } else {
      g.last = last == m.last_pose.end() || p.warp.shown < 1 ? g.now : last->second;
    }
    const TalkMesh* const face = p.talks >= 0 ? &m.talking.mesh[size_t(p.talks)] : nullptr;
    if (face != nullptr) {  // in the skin of the figure it is, posed already
      g.model = m.talking.first + uint32_t(p.talks);
      g.now.frame_a = g.now.frame_b = face->now;
      g.last.frame_a = g.last.frame_b = face->last;
      g.now.blend = g.last.blend = 0;
    }
    if (p.rides >= 0) ride_hand(m.talking, p, g.now);
    g.warp = p.warp;
    g.alpha = p.alpha;
    g.cut = p.cut;
    g.cut_y = p.cut_y;
    if (burning != nullptr) g.burn = burn_skin_of(*burning, p.entity);
    for (const auto& [entity, blood] : bloodied)
      if (entity == p.entity) g.blood = blood;
    if (fallen != nullptr) {
      FallenLook& look = m.fallen.looks[size_t(p.fallen)];
      if (p.entity < kFallenEntity)
        look.blood = g.blood, look.burn = g.burn;
      else  // nobody's any more: as it last was
        g.blood = look.blood, g.burn = look.burn;
      m.last_pose.erase(p.entity);
    } else {
      m.last_pose[p.entity] = g.now;
    }
    g.tint[0] = p.top;
    g.tint[1] = p.bottom;
    models::forced_colours(m.skin_choice, p.side, &g.tint[0], &g.tint[1]);
    g.skin = worn.model;
    g.material = in_place.relief;
    const bool by_material = k.worn_material && in_place.relief;
    if (k.worn_texels_m > 0 && worn.model == k.worn && in_place.view_px > 0 && !by_material) {
      const double off = std::hypot(w[0] - view.eye[0], w[1] - view.eye[1], w[2] - view.eye[2]);
      const double px_m = in_place.view_px / (2 * std::tan(view.fov_y / 2) * std::max(off, 0.1));
      const auto step = uint32_t(ge::classic::own_picture_step(k.worn_texels_m, px_m));
      g.skin += step > k.worn_halved ? step : 0;
    }
    // Your own body in your eyes (v_body): a Quake figure without the gun it holds, in its skin.
    if (p.cut && p.cut_y > kShadowAlone && k.unarmed != ModelKind::kNone && g.model >= k.first) {
      if (g.skin == gr::kOwnSkin) g.skin = g.model;
      g.model = k.unarmed + (g.model - k.first);
    }
    if (fallen != nullptr && g.skin == gr::kOwnSkin) g.skin = m.fallen.looks[size_t(p.fallen)].rest;
    if (face != nullptr && g.skin == gr::kOwnSkin) g.skin = face->rest;
    if (worn.file != Worn::kNoFile) g.slot = worn_slot(d, m, worn.file);
    if (k.figure || !k.carried.empty()) {  // Quake II's skins wear their own colours
      g.tint[0] = models::kShirtRow;
      g.tint[1] = models::kPantsRow;
    }
    // The light on the floor under it, taken again when it has moved.
    auto [found, fresh] = m.lit.try_emplace(p.entity);
    WorldModels::Lit& lit = found->second;
    const float dm = std::abs(lit.at.x - p.origin.x) + std::abs(lit.at.y - p.origin.y) +
                     std::abs(lit.at.z - p.origin.z);
    if (fresh || dm > kRelightUnits) {
      const float above[3] = {p.origin.x, p.origin.y, p.origin.z + 8};
      lit.floor_found = models::light_under(m.probe, map, above, lit.rgb, by.reach, &lit.floor);
      if (!lit.floor_found) lit.rgb[0] = lit.rgb[1] = lit.rgb[2] = 1;
      lit.at = p.origin;
    }
    // The frame's dynamic lights at its middle (a figure's chest, an item's top), added as they
    // are to the floor under it.
    double dyn[3], toward[3];
    const double mid[3] = {w[0], w[1] + 16 * br::kUnitM, w[2]};
    effects::dynamic_light_at(dynamic, mid, dynamic_strength, dyn, toward, p.entity, way);
    // A player's figure under r_fullbrightskins.
    const bool a_player = (k.player || k.figure) && p.entity > 0 && p.entity <= sh::kMaxClients;
    const double fullbright = a_player ? std::clamp(m.fullbright, 0.0, 1.0) : 0;
    double floor_lum = 0, dyn_lum = 0;
    // Quake II's render bits: full light, its dynamic lights left out; or a tenth at least.
    double raw_rgb[3] = {lit.rgb[0], lit.rgb[1], lit.rgb[2]};
    // In another figure's shadow from the map's lamps (the modern look; bent across a pool).
    if (way != nullptr && !way->lamps.empty()) {
      const double hidden = effects::lamps_hidden(*way, mid);
      for (double& c : raw_rgb) c *= 1 - hidden;
    }
    if (in_place.grey_light) {  // r_colored_lights 0: the floor's light grey
      const double y = std::max({raw_rgb[0], raw_rgb[1], raw_rgb[2]});
      raw_rgb[0] = raw_rgb[1] = raw_rgb[2] = y;
    }
    if (p.infra_red) {
      raw_rgb[0] = 1;
      raw_rgb[1] = raw_rgb[2] = 0;
      dyn[0] = dyn[1] = dyn[2] = 0;
    } else if (p.full_bright) {
      raw_rgb[0] = raw_rgb[1] = raw_rgb[2] = 1;
      dyn[0] = dyn[1] = dyn[2] = 0;
    } else if (p.min_light) {
      const double r = raw_rgb[0] + dyn[0], g2 = raw_rgb[1] + dyn[1], b = raw_rgb[2] + dyn[2];
      const double len = std::sqrt(r * r + g2 * g2 + b * b);
      if (len < 0.1)
        for (int c = 0; c < 3; c++)
          raw_rgb[c] = len <= 0 ? 0.1 : (raw_rgb[c] + dyn[c]) * 0.1 / len - dyn[c];
    }
    for (int c = 0; c < 3; c++) {
      // The world's own soft floor (bsp_draw's r_minlight), so a thing in a dark corner reads
      // as the walls round it do.
      const double raw = raw_rgb[c];
      const double floor = p.infra_red ? raw : std::sqrt(raw * raw + minlight * minlight);
      const float l = float((floor + dyn[c]) * brightness * in_place.light);
      // The tint on its light, not its glow.
      g.ambient[c] = by.ambient * l * p.colormod[c];
      g.shade[c] = in_place.flat ? 0.0f : by.shade * l * p.colormod[c];
      if (fullbright > 0) {
        // r_fullbrightskins: lifted toward full light (a lightmap's 1, a wall as painted, at this
        // brightness, or its own light where that is more) with its shading gone; never darker.
        const float full = std::max(float(brightness) * p.colormod[c], g.ambient[c] + g.shade[c]);
        g.ambient[c] += float(fullbright) * (full - g.ambient[c]);
        g.shade[c] *= float(1 - fullbright);
      }
      floor_lum += floor;
      dyn_lum += dyn[c];
    }
    // From above and a little toward the eye, so a face turned to the player is never black;
    // turned toward the dynamic lights by their share of the light.
    const double len = std::sqrt(dist) + 1e-9;
    // Or from the light its map's game fixed.
    double sd[3] = {-0.3 * (w[0] - view.eye[0]) / len, 0.9, -0.3 * (w[2] - view.eye[2]) / len};
    if (by.fixed_way)
      for (int c = 0; c < 3; c++) sd[c] = by.way[c];
    g.shade_back = by.back;
    const double sd_len = std::sqrt(sd[0] * sd[0] + sd[1] * sd[1] + sd[2] * sd[2]);
    const double share = dyn_lum / (dyn_lum + floor_lum + 1e-9);
    for (int c = 0; c < 3; c++) sd[c] = (1 - share) * sd[c] / sd_len + share * toward[c];
    const double sl = std::sqrt(sd[0] * sd[0] + sd[1] * sd[1] + sd[2] * sd[2]) + 1e-9;
    for (int c = 0; c < 3; c++) g.shade_dir[c] = float(sd[c] / sl);
    // The modern look: lit from the way the map's lamps that throw its shadow really are, so the
    // side turned away from them keeps only the room's bounce (model_lamps.hpp).
    if (way != nullptr && !m.lamps.empty() && !p.infra_red && !p.full_bright && !in_place.flat &&
        !in_place.soft_light && fullbright == 0) {
      // A torch's light stands in the wall it hangs on: the line starts kLampOffWallUnits out.
      const auto clear = [&map](const double lamp[3], const double model[3]) {
        double from[3] = {lamp[0] / br::kUnitM, lamp[2] / br::kUnitM, lamp[1] / br::kUnitM};
        const double to[3] = {model[0] / br::kUnitM, model[2] / br::kUnitM, model[1] / br::kUnitM};
        const double run[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
        const double span = std::sqrt(run[0] * run[0] + run[1] * run[1] + run[2] * run[2]);
        const double off = std::min(kLampOffWallUnits, span / 2) / std::max(span, 1e-9);
        for (int c = 0; c < 3; c++) from[c] += run[c] * off;
        return br::line_clear(map, from, to);
      };
      const double floor_light = (lit.rgb[0] + lit.rgb[1] + lit.rgb[2]) / 3;
      const LampsOnModel on = lamps_on_model(m.lamps, mid, floor_light, clear);
      if (on.share > 0) {
        float l[3];
        for (int c = 0; c < 3; c++) l[c] = g.ambient[c] / by.ambient;
        const ModelShade shade = shade_by_lamps(on, l, by.ambient, by.shade, g.shade_dir);
        for (int c = 0; c < 3; c++) {
          g.ambient[c] = shade.ambient[c];
          g.shade[c] = shade.shade[c];
          g.shade_dir[c] = shade.dir[c];
        }
        // Its parts shadow each other from the lamps' way (render/morph's tile, drawn before the
        // models by encode_morph).
        g.self_shadow = shade.self_shadow;
      }
    }
    if (!in_place.own_light_items && !in_place.soft_light && k.least_light > 0 && !p.infra_red &&
        !p.full_bright && fullbright == 0) {
      float own[3];
      for (int c = 0; c < 3; c++)
        own[c] = float(k.least_light * brightness * in_place.light * p.colormod[c]);
      lift_to_own_light(g, own);
    }
    if (in_place.soft_light && !p.infra_red && fullbright == 0) {
      // The software renderers' model light, in their light levels (128 shows a texel as painted):
      // the floor's grey level as ambient and as shade, a dynamic light added to the ambient
      // (Quake) or to both (Quake II), the ambient held to 128 and the sum to 192, never below 5.
      // A texel shows at `level / 128` of its painted value; that is linear light at the power
      // 2.2, which the shader's straight line from the dark side to the lit one runs between.
      // Quake's light is grey, off the floor under it. Quake II's renderer reads it down the tree
      // from the model's own origin (`light_point`: a face on the crossed plane answers even
      // where it is not under the model) and keeps a luxel's brightest channel, a tie between the
      // top two taking the third (its loader's test is strict); a luxel's byte is its level.
      double floor_level = (raw_rgb[0] + raw_rgb[1] + raw_rgb[2]) / 3 * 128;
      if (by.soft_by_tree) {
        float lux[3];
        const float origin[3] = {p.origin.x, p.origin.y, p.origin.z};
        br::light_point(map, origin, lux);
        const float lr = lux[0], lg = lux[1], lb = lux[2];
        double top = (lr > lg && lr > lb) ? lr : (lg > lr && lg > lb) ? lg : lb;
        if (p.full_bright) top = 1;
        if (p.min_light) top = std::max(top, 0.1);
        floor_level = top * 255;
      }
      const double add = (dyn[0] + dyn[1] + dyn[2]) / 3 * 128;
      double amb = std::min(floor_level + add, 128.0);
      double shade = by.soft_by_tree ? floor_level + add : floor_level;
      if (amb + shade > 192) shade = 192 - amb;
      amb = std::max(amb, 5.0);
      shade = std::max(shade, 0.0);
      const double dark = std::pow(amb / 128, 2.2), lit_side = std::pow((amb + shade) / 128, 2.2);
      for (int c = 0; c < 3; c++) {
        const double gain = brightness * in_place.light * p.colormod[c];
        g.ambient[c] = float(dark * gain);
        g.shade[c] = float((lit_side - dark) * gain);
      }
      g.shade_dir[0] = 1;  // the map's +x, the same for every model and every eye
      g.shade_dir[1] = g.shade_dir[2] = 0;
      g.shade_back = 0;
    }
    // A brush item in the classic look: its own map's light, as the games drew it (a model of
    // its own file takes no dynamic light, and its faces keep the light they were built with).
    if (in_place.own_light_items && k.is == ModelKind::Is::brush && k.own_lit != ModelKind::kNone &&
        !p.infra_red && !p.full_bright && fullbright == 0) {
      g.model = k.own_lit;
      const double level =
          in_place.soft_light ? std::pow(double(k.own_level), 2.2) : double(k.own_level);
      for (int c = 0; c < 3; c++) {
        g.ambient[c] = float(level * brightness * in_place.light * p.colormod[c]);
        g.shade[c] = 0;
      }
      g.shade_back = 0;
      g.self_shadow = 0;
    }
    if (by_material && !p.full_bright && fullbright == 0) ease_material_light(g);
    g.outdoor = 0;
    // Quake II's software renderer has no glowing texels on a model (its colour map keeps no
    // fullbright colours), so its skins' marks stay as lit as the rest of the skin. A figure or an
    // item of our own (its texels sized) was painted to glow, and does in every look.
    const bool ours = k.worn_texels_m > 0;
    g.glow = !by.soft_glow && in_place.soft_light && !p.infra_red && fullbright == 0 && !ours
                 ? 0.0f
                 : p.glow;
    if (in_place.full_lit_once && p.bolt) {  // its painted colour, hot but not washed out
      g.glow = 0;
      for (int c = 0; c < 3; c++) g.ambient[c] = kBoltLevel * p.colormod[c], g.shade[c] = 0;
    }
    g.smooth = smooth;
    g.light_in_white = true;
    PowerIn power_in{.q2 = by.powers_told,
                     .player = p.entity > 0 && p.entity <= sh::kMaxClients,
                     .effects = static_cast<uint32_t>(p.effects),
                     .model_flags = k.flags,
                     .shell = p.shell,
                     .pulse = p.pulse};
    for (int c = 0; c < 3; c++) power_in.shell_rgb[c] = p.shell_rgb[c];
    PowerLook power = power_look(power_in, in_place.power_shells, in_place.item_pulse);
    if (p.turns_as_q2 && k.q2_glows) power.pulse = true;  // lent to other rules, in every look
    if (power.pulse && !power.shell) power_pulse(g.ambient, t);  // an item's glow
    if (p.holo_blue > 0) hologram_light(g, p.holo_blue);
    // The living light: the figure it is lit and shades as. What shines by itself (a flame, a bolt,
    // a hologram, full light) keeps its own.
    const bool shines = p.infra_red || p.full_bright || (in_place.full_lit_once && p.bolt) ||
                        p.holo_blue > 0 || fullbright > 0 || k.effect.starts_with("fire");
    if (m.in_living.world != nullptr) {
      g.self_shadow = 0;
      if (!shines && !p.hung && g.alpha >= 1 && g.model < m.shapes.size()) {
        float lo[3], hi[3];
        pose_box(m.shapes[g.model], g.now, lo, hi);
        // One in pieces is lit where his trunk is: the middle of them all is out in the room.
        const bool torn = p.fallen >= 0 && m.fallen.bodies.bodies[size_t(p.fallen)].burst;
        double trunk[3];
        if (torn) {
          const ge::core::Vec3 mass = fallen_middle(m.fallen.bodies.bodies[size_t(p.fallen)]);
          trunk[0] = mass.x, trunk[1] = mass.y + 0.1, trunk[2] = mass.z;
        }
        g.figure = living_figure(m.in_living, p.entity, lo, hi, torn ? trunk : nullptr);
      } else if (p.hung) {
        hung_light(m, p, g);
      }
    }
    if (!p.shell_only) m.morph_draws.push_back(g);
    // What is inside a torn body, in the light of the rest of it.
    if (fallen != nullptr && !fallen->stump_index.empty() && !p.shell_only &&
        m.morph_draws.size() < gr::kMaxMorphDraws) {
      gr::MorphDraw inner = g;
      inner.model = m.fallen.pool.stump(p.fallen);
      inner.now.frame_a = inner.now.frame_b = g.now.frame_a - 1;
      inner.last.frame_a = inner.last.frame_b = g.last.frame_a > 0 ? g.last.frame_a - 1 : 0;
      inner.skin = m.fallen.pool.flesh;
      inner.slot = gr::kNoSlot;
      inner.material = false;
      inner.blood = {};
      inner.glow = 0;
      m.morph_draws.push_back(inner);
    }
    // And the teeth, lashes and eye balls of a face a film moves.
    if (face != nullptr && face->hung && !p.shell_only &&
        m.morph_draws.size() < gr::kMaxMorphDraws) {
      gr::MorphDraw inner = g;
      inner.model = m.talking.inside(p.talks);
      inner.skin = gr::kOwnSkin;
      inner.slot = gr::kNoSlot;
      inner.material = false;
      inner.blood = {};
      inner.glow = 0;
      m.morph_draws.push_back(inner);
    }
    if (in_place.shadows > 0 && !p.shell_only)
      add_shadow(m, p, k, lit, in_place.shadows, by.fixed_shadow, g);
    if (power.shell) add_shell(m, p, power, g, t);
    if (p.holo_shell > 0) add_hologram_shell(m, p, g);
    // The weapon in a copied-in figure's hand: the same place, light and frame, its own picture.
    if (k.held != ModelKind::kNone && k.held < m.figure_kinds.size() && !p.cut &&
        fallen == nullptr && m.morph_draws.size() < gr::kMaxMorphDraws) {
      const ModelKind& h = m.figure_kinds[k.held];
      gr::MorphDraw hw = g;
      hw.model = h.first;
      frames_of(h, p, at, hw.now.frame_a, hw.now.frame_b, hw.now.blend);
      hw.skin = gr::kOwnSkin;
      hw.slot = gr::kNoSlot;
      const int held_entity = p.entity + kCarriedEntity;
      const auto held_last = m.last_pose.find(held_entity);
      hw.last = held_last == m.last_pose.end() || p.warp.shown < 1 ? hw.now : held_last->second;
      m.last_pose[held_entity] = hw.now;
      m.morph_draws.push_back(hw);
      if (power.shell) add_shell(m, p, power, hw, t);
    }
  }
  m.flash_tint = 0;
  if (in_place.flash_blend) add_glow_discs(m, view, dynamic, in_place.self);
  if (in_place.flares) add_map_flares(m, view);
  if (m.has_morph) gr::prepare_morph(d, m.morph, m.morph_draws, view);
  add_signs(m, in_place.signs);
  if (m.has_sprites) gr::prepare_sprites(d, m.sprites, m.sprite_draws, view);
}

void encode_models(const WorldModels& m, const ge::gpu::PipelineSet& pipelines,
                   gr::FrameRecorder& rec, wgpu::CommandEncoder& e, const gr::FrameTargets& targets,
                   const wgpu::BindGroup& frame) {
  if (!m.has_morph) return;
  if (m.in_living.world == nullptr || !m.living_made) {
    gr::encode_morph(m.morph, pipelines, rec, e, targets, frame);
    return;
  }
  if (m.morph.drawn == 0) return;
  wgpu::RenderPassEncoder pass = gr::open_over_pass(rec, e, targets, "morph");
  gr::draw_morph_living(m.living, m.morph, m.in_living.world->relight, pipelines, rec, pass, frame);
  pass.End();
}

void draw_mirrored_models(const WorldModels& m, const ge::gpu::PipelineSet& pipelines,
                          gr::FrameRecorder& rec, wgpu::CommandEncoder& e,
                          const gr::FrameTargets& targets, const gr::FrameGroup& frame,
                          std::string_view name, int part, int parts, bool shadows) {
  const bool living = m.in_living.world != nullptr && m.living_made;
  if (shadows && m.has_morph && !living)
    gr::encode_morph_shadows(m.morph, pipelines, rec, e, frame);
  wgpu::RenderPassColorAttachment colours[2]{};
  colours[0].view = targets.hdr_view;
  colours[1].view = targets.motion_view;
  colours[0].storeOp = wgpu::StoreOp::Store;
  colours[1].storeOp = wgpu::StoreOp::Discard;  // the pane's own motion is written over the world's
  for (auto& c : colours) {
    c.loadOp = wgpu::LoadOp::Clear;
    c.clearValue = {0, 0, 0, 0};
  }
  wgpu::RenderPassDepthStencilAttachment depth{};
  depth.view = targets.depth_view;
  depth.depthLoadOp = wgpu::LoadOp::Clear;
  depth.depthStoreOp = wgpu::StoreOp::Store;
  depth.depthClearValue = 0;
  wgpu::RenderPassDescriptor desc{};
  desc.colorAttachmentCount = 2;
  desc.colorAttachments = colours;
  desc.depthStencilAttachment = &depth;
  wgpu::RenderPassEncoder pass = rec.render_part(e, desc, name, part, parts);
  if (m.has_morph && m.morph.drawn > 0) {
    if (living)
      gr::draw_morph_living(m.living, m.morph, m.in_living.world->relight, pipelines, rec, pass,
                            frame);
    else
      gr::draw_morph(m.morph, pipelines, rec, pass, frame);
  }
  if (m.has_sprites && m.sprites.blended > 0)
    gr::draw_sprites(m.sprites, pipelines, rec, pass, frame);
  pass.End();
}

void add_living_models(ge::gpu::Device& d, ge::gpu::PipelineSet& pipelines, WorldModels& m,
                       const ba::BspDraw& bsp, const wgpu::BindGroupLayout& frame) {
  if (!m.has_morph || m.living_made || !bsp.living || !bsp.living->made) return;
  gr::create_morph_living(d, pipelines, m.living, m.morph, frame, bsp.living->relight);
  m.living_made = true;
}

void light_models_living(ge::gpu::Device& d, WorldModels& m, ba::BspDraw& bsp,
                         const gr::FrameUniforms* seen) {
  if (m.in_living.world == nullptr) return;
  ba::prepare_bsp_living(d, bsp, m.in_living.guests.lights, m.in_living.figures, seen);
}

void prepare_models_living(ge::gpu::Device& d, WorldModels& m, const ba::BspDraw& bsp) {
  if (m.in_living.world != nullptr && m.has_morph && m.living_made)
    gr::prepare_morph_shades(d, m.living, m.morph, bsp.living->relight);
}

void encode_models_living(const WorldModels& m, const ge::gpu::PipelineSet& pipelines,
                          gr::FrameRecorder& rec, wgpu::CommandEncoder& e,
                          const wgpu::BindGroup& frame) {
  if (m.in_living.world == nullptr || !m.has_morph || !m.living_made) return;
  gr::encode_morph_shades(m.living, m.morph, m.in_living.world->relight, pipelines, rec, e, frame);
}

void encode_model_sprites(const WorldModels& m, const ge::gpu::PipelineSet& pipelines,
                          gr::FrameRecorder& rec, wgpu::CommandEncoder& e,
                          const gr::FrameTargets& targets, const wgpu::BindGroup& frame) {
  if (m.has_sprites) gr::encode_sprites(m.sprites, pipelines, rec, e, targets, frame);
}

bool draw_model_sprites(const WorldModels& m, const ge::gpu::PipelineSet& pipelines,
                        gr::OverPass& over, const wgpu::BindGroup& frame) {
  if (!m.has_sprites) return true;
  if (m.sprites.cutouts > 0) return false;
  if (m.sprites.blended > 0) gr::draw_sprites(m.sprites, pipelines, over.rec, over.open(), frame);
  return true;
}

void drawn_angles(const ModelKind& k, const Placed& p, double t, float ang[3]) {
  ang[0] = p.angles.x, ang[1] = p.angles.y, ang[2] = p.angles.z;
  const bool turns = p.turns || (p.turns_as_q2 && k.q2_turns);
  if (k.spin || turns) ang[1] = item_turn(t);
  if (turns) ang[0] = ang[2] = 0;  // yaw only
#if SE_BUILT_Q2
  if (p.spinning && !turns) {  // upside down, its own yaw turned on 500 degrees a second
    ang[0] = 0;
    ang[2] = 180;
    ang[1] = float(std::fmod(t * ge::classic::kSqSpinDegPerS + p.angles.y, 360.0));
  }
#endif
}

}  // namespace shooters_edge::client
