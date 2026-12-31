// Quake's and Quake II's specks and blasts drawn in this game's classic picture
// (gpu_rtcw_left.hpp).
//
// ge:summary The specks' flight and dots, and the blast models by picture, for the classic picture
// ge:keywords rtcw classic-remix worn-fx specks particles explosion-sprite blast-model client
// ge:skill render classic
// ge:test tests/rtcw_left_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_left.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>

#include "bsp/map.hpp"
#include "bsp/material.hpp"
#include "bsp/srgb.hpp"
#include "morph/model.hpp"
#include "morph/read.hpp"
#include "shooters_edge/classic/app/classic_specks.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/remix/both_palettes.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_air.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_own_things.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_hook.hpp"
#endif

namespace shooters_edge::client {

namespace {

namespace ba = ge::bsp::app;
namespace br = ge::bsp;
namespace cc = ge::classic::content;
namespace g3 = ge::gen3;
namespace gr = ge::render;
namespace mo = ge::morph;

constexpr uint32_t kMostSpecks = 4096;
constexpr int kLink = static_cast<int>(EffectModel::hook_segment);  // of a grapple's cable
constexpr uint32_t kMostLinks = 512;                                // of every cable in a frame
constexpr const char* kDot = "worn/speck";

RtcwLeftSpeck look_of(const gr::Particle& p, float strength, bool quake) {
  RtcwLeftSpeck s;
  std::copy_n(p.p, 3, s.at);
  for (size_t k = 0; k < 3; ++k)
    s.rgba[k] =
        static_cast<uint8_t>(std::lround(br::srgb_encode(std::clamp(p.tint[k], 0.0f, 1.0f)) * 255));
  s.rgba[3] = static_cast<uint8_t>(std::lround(std::clamp(strength, 0.0f, 1.0f) * 255));
  s.quake = quake;
  return s;
}

// A white dot with a rim one texel soft.
ge::assets::Image dot() {
  constexpr int kSide = 16;
  constexpr double kMiddle = (kSide - 1) / 2.0;
  ge::assets::Image out;
  out.width = out.height = kSide;
  out.rgba.assign(size_t{4} * kSide * kSide, 255);
  for (int y = 0; y < kSide; ++y)
    for (int x = 0; x < kSide; ++x) {
      const double off = std::sqrt((x - kMiddle) * (x - kMiddle) + (y - kMiddle) * (y - kMiddle));
      const double in = std::clamp(kMiddle - off, 0.0, 1.0);
      out.rgba[(size_t(y) * kSide + size_t(x)) * 4 + 3] = static_cast<uint8_t>(in * 255);
    }
  return out;
}

// The rows of `name` over `picture`, `lit` by the room or shown as painted, its strength the
// drawing's.
br::MaterialBook see_through(const std::string& name, std::string_view colour, bool both_sides) {
  std::string script = name + "\n{\nnofog\nnopicmip\n";
  if (both_sides) script += "cull none\n";
  script += "{\nmap " + name + "_picture.tga\nblendfunc blend\nrgbgen " + std::string(colour);
  script += "\nalphagen " + std::string(colour == "vertex" ? "vertex" : "entity") + "\n}\n}\n";
  br::MaterialOptions options;
  options.rules = br::MaterialRules::rtcw_single;
  return br::read_materials(std::array{br::ScriptFile{"scripts/left.shader", script}}, {}, options);
}

ba::PictureSource painted(ge::assets::Image image) {
  return [image = std::move(image)](std::string_view, ge::assets::Image* out) {
    *out = image;
    return true;
  };
}

// `m` in one piece, wearing `image` under `name`; a solid shape shows its near side alone, or a
// fading one would show itself twice.
void dress(const ThingsRead& r, mo::Model&& m, const std::string& name, ge::assets::Image image,
           bool lit, bool both_sides, RtcwWornModel& out) {
  mo::Surface whole;
  whole.name = "left";
  whole.materials = {name};
  whole.vertex_count = m.vertex_count();
  whole.index_count = static_cast<uint32_t>(m.indices.size());
  m.surfaces = {whole};
  out.lod.levels = {std::move(m)};
  out.look =
      g3::model_look(*r.scene, see_through(name, lit ? "lightingdiffuse" : "entity", both_sides),
                     painted(std::move(image)), out.lod, nullptr);
}

std::string left_name(int kind, int picture) {
  return "worn/left_" + std::to_string(kind) + "_" + std::to_string(picture);
}

}  // namespace

void RtcwLeftSpecks::clear() {
  ramped_.live.clear();
  flying_.clear();
  shown_.clear();
}

void RtcwLeftSpecks::step(std::span<const gr::Particle> births, int32_t now_ms) {
  constexpr float kMostStep = 0.1f;
  const float dt = std::clamp(static_cast<float>(now_ms - was_ms_) / 1000, 0.0f, kMostStep);
  if (now_ms < was_ms_) clear();
  was_ms_ = now_ms;
  shown_.clear();
  scratch_.assign(births.begin(), births.end());
  if (quake_.size() >= 768) {
    effects::take_classic(ramped_, scratch_);
    flying_.insert(flying_.end(), scratch_.begin(), scratch_.end());
    scratch_.clear();
    effects::step_classic(ramped_, dt, quake_, scratch_);
    for (const gr::Particle& p : scratch_) shown_.push_back(look_of(p, 1, true));
  } else {
    for (gr::Particle& p : scratch_) effects::unmark_classic(p);
    flying_.insert(flying_.end(), scratch_.begin(), scratch_.end());
  }
  for (const gr::Particle& p : flying_)
    shown_.push_back(look_of(p, p.opacity * (1 - p.age / std::max(p.life, 1e-3f)), false));
  for (gr::Particle& p : flying_) {
    for (size_t k = 0; k < 3; ++k) {
      p.p[k] += p.v[k] * dt;
      p.v[k] += p.accel[k] * dt;
    }
    p.v[1] -= static_cast<float>(gr::kGravity) * p.fall * dt;
    p.age += dt;
  }
  std::erase_if(flying_, [](const gr::Particle& p) { return p.age >= p.life; });
}

void RtcwLeftDrawn::read_model(const ThingsRead& r, int kind) {
  constexpr size_t kMostSkins = 8;
  const std::string name = kEffectModels[kind];
  std::vector<uint8_t> store;
  std::string why;
  mo::Model m;
  const std::span<const uint8_t> bytes = cc::find_file(*r.files, name, store);
  if (bytes.empty() || !mo::read_model(bytes, name, &m, &why) || m.frames.empty()) return;
  rtcw_worn_smooth(m);
  // The puff and the cable take the room's light.
  const bool lit = kind == static_cast<int>(EffectModel::q2_fx) + 2 || kind == kLink;
  for (size_t skin = 0; skin < std::min(m.skin_paths.size(), kMostSkins); ++skin) {
    ge::assets::Image image;
    if (!rtcw_worn_picture(*r.files, name, m, image, skin)) continue;
    const int at = static_cast<int>(skin);
    dress(r, mo::Model(m), left_name(kind, at), std::move(image), lit, false, models_[{kind, at}]);
  }
}

// Each of its pictures is a square of its own, its front along the first axis.
void RtcwLeftDrawn::read_sprite(const ThingsRead& r, int kind) {
  const std::string name = kEffectModels[kind];
  std::vector<uint8_t> store, colours;
  std::string why;
  mo::Sprite sprite;
  const std::span<const uint8_t> bytes = cc::find_file(*r.files, name, store);
  if (bytes.empty() || !mo::read_sprite(bytes, name, &sprite, &why)) return;
  const std::span<const uint8_t> palette = cc::game_palette(*r.files, colours, cc::q1_profile());
  for (size_t n = 0; n < sprite.frames.size(); ++n) {
    const mo::SpriteFrame& f = sprite.frames[n];
    ge::assets::Image image;
    if (!f.picture.empty()) {
      auto clear = rtcw_worn_clear_picture(*r.files, f.picture);
      if (clear) image = std::move(*clear);
    } else if (palette.size() >= 768 && f.indices.size() >= size_t(f.width) * size_t(f.height)) {
      constexpr uint8_t kOpen = 255;
      image.width = f.width, image.height = f.height;
      for (const uint8_t c : std::span(f.indices).first(size_t(f.width) * size_t(f.height))) {
        const uint8_t* rgb = &palette[size_t{c} * 3];
        image.rgba.insert(image.rgba.end(),
                          {rgb[0], rgb[1], rgb[2], uint8_t(c == kOpen ? 0 : 255)});
      }
      rtcw_worn_powers(image);
    }
    if (image.rgba.empty()) continue;
    // The picture's left edge lies `origin_x` right of the middle, its top `origin_y` over it.
    const auto left = static_cast<float>(-f.origin_x), top = static_cast<float>(f.origin_y);
    const float right = left - static_cast<float>(f.width);
    const float low = top - static_cast<float>(f.height);
    mo::Model m;
    mo::Frame& square = m.frames.emplace_back();
    square.positions = {0, left, top, 0, right, top, 0, right, low, 0, left, low};
    square.min = {0, right, low}, square.max = {0, left, top};
    square.radius = static_cast<float>(std::max(f.width, f.height));
    constexpr float kAhead[3] = {1, 0, 0};
    square.packed_normals.assign(4, mo::pack_normal(kAhead));
    m.st = {0, 0, 1, 0, 1, 1, 0, 1};
    m.indices = {0, 1, 2, 0, 2, 3};
    const int at = static_cast<int>(n);
    dress(r, std::move(m), left_name(kind, at), std::move(image), false, true, models_[{kind, at}]);
  }
}

void RtcwLeftDrawn::read(const ThingsRead& r) {
  models_.clear();
  specks_.clear();
  dot_ = g3::kNoMaterial;
#if SE_BUILT_Q2
  if (std::ranges::find(r.models, ge::classic::kQ2HookFiles.hook) != r.models.end())
    if (!rtcw_read_own_shot(r, "shot_links", models_[{kLink, 0}])) read_model(r, kLink);
#endif
  BothPalettes both = read_both_palettes(*r.files);
  if (both.first.empty()) return;
  specks_.colours(std::move(both.first));
  dot_ = ba::add_entity_material(*r.scene, see_through(kDot, "vertex", true), painted(dot()), kDot);
  constexpr int kSecond = static_cast<int>(EffectModel::q2_fx);
  read_sprite(r, static_cast<int>(EffectModel::explosion));
  for (int n = 0; n < 4; ++n)
    read_model(r, kSecond + n);  // the ball, the flare, the puff, the flash
  read_sprite(r, kSecond + 6);   // the great ball's burst
}

ba::MeshRoom RtcwLeftDrawn::room() const {
  ba::MeshRoom room{1, kMostSpecks * 4, kMostSpecks * 6, 0};
  const auto link = models_.find({kLink, 0});
  if (link == models_.end() || !link->second.has()) return room;
  const mo::Model& m = link->second.lod.levels[0];
  room.meshes += kMostLinks;
  room.vertices += kMostLinks * m.vertex_count();
  room.indices += kMostLinks * static_cast<uint32_t>(m.indices.size());
  return room;
}

void RtcwLeftDrawn::step(const FxFrame& fx, int listed, int32_t now_ms, const RtcwGlowEye& eye,
                         bool classic) {
  standing_.clear();
  lights_.clear();
  // A cable's links alone are drawn here in the enhanced look too.
  const bool all = classic && dot_ != g3::kNoMaterial;
  if (all)
    specks_.step(fx.births, now_ms);
  else
    specks_.clear();
  uint32_t links = 0;
  for (const Placed& p : fx.models) {
    const int kind = p.modelindex - listed;
    if (kind < 0 || (!all && kind != kLink)) continue;
    if (kind == kLink && ++links > kMostLinks) continue;
    const bool sprite = kind != kLink && models_.contains({kind, p.frame}) &&
                        models_.at({kind, p.frame}).lod.levels[0].frames.size() == 1;
    const auto found = models_.find({kind, sprite ? p.frame : p.skin});
    if (found == models_.end() || !found->second.has()) continue;
    RtcwLeftModel& m = standing_.emplace_back();
    m.model = &found->second;
    m.at.entity = p.entity;
    const float at[3] = {p.origin.x, p.origin.y, p.origin.z};
    std::ranges::copy(at, std::begin(m.at.origin));
    if (sprite) {
      m.at.axes = eye.axes;
      for (size_t i = 0; i < 3; ++i) m.at.axes[0][i] = -m.at.axes[0][i];
    } else {
      const float angles[3] = {p.angles.x, p.angles.y, p.angles.z};
      m.at.axes = g3::figure_axes(angles);
      m.at.frame = p.frame, m.at.before = p.frame_from;
      m.at.back = std::clamp(1 - static_cast<float>(p.frame_f), 0.0f, 1.0f);
    }
    for (auto& axis : m.at.axes)
      for (float& a : axis) a *= p.scale;
    m.colour[3] = static_cast<uint8_t>(std::lround(std::clamp(p.alpha, 0.0f, 1.0f) * 255));
  }
  if (!all) return;
  constexpr size_t kMapAxis[3] = {0, 2, 1};
  for (const effects::Light& l : fx.lights) {
    ba::MovingLight& light = lights_.emplace_back();
    for (size_t k = 0; k < 3; ++k) {
      light.origin[k] = static_cast<float>(l.pos[kMapAxis[k]] / br::kUnitM);
      light.colour[k] = std::clamp(static_cast<float>(l.colour[k]), 0.0f, 1.0f);
    }
    light.radius = static_cast<float>(l.radius / br::kUnitM);
  }
}

void RtcwLeftDrawn::add(g3::MeshList& list, const RtcwGlowEye& eye) const {
  const std::span<const RtcwLeftSpeck> shown =
      specks_.shown().first(std::min<size_t>(specks_.shown().size(), kMostSpecks));
  if (dot_ == g3::kNoMaterial || shown.empty()) return;
  ba::PlacedMesh mesh;
  mesh.material = dot_;
  const auto count = static_cast<uint32_t>(shown.size());
  const g3::MeshList::Open open = list.add(mesh, count * 4, count * 6);
  for (size_t n = 0; n < shown.size(); ++n) {
    constexpr float kSides[4][2] = {{1, 1}, {1, -1}, {-1, -1}, {-1, 1}};  // left, up
    const RtcwLeftSpeck& s = shown[n];
    const auto unit = static_cast<float>(br::kUnitM);
    const float at[3] = {s.at[0] / unit, s.at[2] / unit, s.at[1] / unit};
    float ahead = 0;
    for (size_t i = 0; i < 3; ++i) ahead += (at[i] - eye.at[i]) * eye.axes[0][i];
    const double depth = std::max(ahead, 0.0f);
    const double share = s.quake ? ge::classic::quake_gl_dot_scale(depth)
                                 : ge::classic::classic_speck_scale(false, depth, 0, 0);
    const auto half = static_cast<float>(share * ge::classic::kThrownSpeckUnits / 2);
    float corners[4][3];
    for (size_t c = 0; c < 4; ++c)
      for (size_t i = 0; i < 3; ++i)
        corners[c][i] =
            at[i] + half * (kSides[c][0] * eye.axes[1][i] + kSides[c][1] * eye.axes[2][i]);
    put_rtcw_flat(open, n * 4, corners, eye);
    for (size_t v = 0; v < 4; ++v) std::copy_n(s.rgba, 4, open.vertices[n * 4 + v].rgba);
  }
}

}  // namespace shooters_edge::client
