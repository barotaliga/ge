// Another game's effects in Quake III Arena's classic picture (q3_worn_effects.hpp).
//
// ge:summary Worn weapons' specks, sprites and effect models added as the classic picture's meshes
// ge:keywords q3 q3-worn-effects specks explosion-sprite lightning-bolt effect-material
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_worn_effects_test.cpp
#include "shooters_edge/q3/client/q3_worn_effects.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>

#include "brush/map.hpp"
#include "brush/srgb.hpp"
#include "core/libm/libm.hpp"
#include "shooters_edge/app/classic_models.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/both_palettes.hpp"
#include "shooters_edge/client/speck_size.hpp"
#include "shooters_edge/client/world_fx.hpp"
#if SE_REMIX_Q2_Q3
#include "shooters_edge/q2/defs/q2_hook.hpp"
#include "shooters_edge/q3/client/q3_own_items.hpp"
#endif

namespace shooters_edge::client {
namespace {

namespace ba = ge::brush::app;
namespace ca = ge::classic::app;
namespace cc = ge::classic::content;
namespace gr = ge::render;

constexpr double kRadians = 3.14159265358979323846 / 180.0;
constexpr int kMostSkins = 8;          // of one effect model
constexpr uint32_t kMostPlaced = 96;   // the effects' models and sprites in a frame
constexpr uint32_t kMostLinks = 512;   // the grapples' cables' links in a frame
constexpr double kLongestStep = 0.25;  // s: a longer wait between frames moves no speck farther

// Whether Quake II's hook is among the models a match numbers.
bool throws_hook([[maybe_unused]] std::span<const std::string> models) {
#if SE_REMIX_Q2_Q3
  return std::ranges::find(models, ge::classic::kQ2HookFiles.hook) != models.end();
#else
  return false;
#endif
}

// How a picture of ours meets the frame.
enum class Blend : uint8_t { solid, cut, over, dots };

// `picture` as a material of ours, `name` (one no game's script holds).
int32_t own_material(const ThingsRead& r, const std::string& name, Blend blend,
                     const ge::assets::Image& picture) {
  std::string text = name + "\n{\ncull none\n{\nmap " + name + ".tga\n";
  switch (blend) {
    case Blend::solid:
      text += "rgbGen identityLighting\n";
      break;
    case Blend::cut:
      text += "alphaFunc GE128\nrgbGen identityLighting\n";
      break;
    case Blend::over:
      text += "blendFunc blend\nrgbGen identityLighting\nalphaGen entity\n";
      break;
    case Blend::dots:
      text += "blendFunc blend\nrgbGen vertex\nalphaGen vertex\n";
      break;
  }
  text += "}\n}\n";
  const ge::brush::ScriptFile script{"worn_effects.shader", text};
  const ge::brush::MaterialBook book = ge::brush::read_materials(std::span(&script, 1));
  const ba::PictureSource own = [&](std::string_view asked, ge::assets::Image* img) {
    if (!asked.starts_with(name)) return (*r.pictures)(asked, img);
    *img = picture;
    return true;
  };
  return int32_t(ba::add_entity_material(*r.scene, book, own, name));
}

// A white dot: `sharp` a flat disc, else falling straight from its middle to nothing at its rim
// (render/particles.hpp's ParticleShape: the pool draws the modern frame's so).
ge::assets::Image dot_picture(bool sharp) {
  constexpr int kSide = 32;
  constexpr float kRim = 0.9375f;
  ge::assets::Image out;
  out.width = out.height = kSide;
  out.rgba.assign(size_t(kSide) * kSide * 4, 255);
  for (int y = 0; y < kSide; ++y) {
    for (int x = 0; x < kSide; ++x) {
      const float u = (float(x) + 0.5f) / (kSide / 2.0f) - 1,
                  v = (float(y) + 0.5f) / (kSide / 2.0f) - 1;
      const float in = 1 - std::sqrt(u * u + v * v) / kRim;
      const float cover = std::clamp(sharp ? in * 4 / 0.6f : in, 0.0f, 1.0f);
      out.rgba[size_t(y * kSide + x) * 4 + 3] = uint8_t(std::lround(cover * 255));
    }
  }
  return out;
}

uint8_t byte_of(double share) { return uint8_t(std::lround(std::clamp(share, 0.0, 1.0) * 255)); }

// A flat picture on `list`: its corners from its top left on round, wound to face the eye.
void quad(std::span<ba::SceneVertex> v, std::span<uint32_t> indices, uint32_t first,
          const ba::SceneEye& eye, const float middle[3], const float left[2], const float up[2]) {
  // Each corner's place: how far to the eye's left and up of the middle.
  const float side[4] = {left[0], left[1], left[1], left[0]},
              rise[4] = {up[0], up[0], up[1], up[1]};
  constexpr float kSt[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  for (size_t c = 0; c < 4; ++c) {
    ba::SceneVertex& out = v[c];
    for (int k = 0; k < 3; ++k) {
      out.pos[k] = middle[k] + side[c] * eye.left[k] + rise[c] * eye.up[k];
      out.nrm[k] = -eye.ahead[k];
    }
    out.st[0] = kSt[c][0], out.st[1] = kSt[c][1];
    out.lm[0] = out.lm[1] = 0;
  }
  constexpr uint32_t kCorners[6] = {0, 3, 1, 3, 2, 1};
  for (size_t i = 0; i < 6; ++i) indices[i] = first + kCorners[i];
}

}  // namespace

void add_q3_specks(ca::Q3MeshList& list, const ba::SceneEye& eye,
                   std::span<const gr::Particle> specks, int32_t material, bool fades) {
  const auto n = uint32_t(std::min(specks.size(), kQ3SpeckMost));
  if (n == 0 || material < 0) return;
  ba::PlacedMesh mesh;
  mesh.material = uint32_t(material);
  const ca::Q3MeshList::Open open = list.add(mesh, n * 4, n * 6);
  for (uint32_t i = 0; i < n; ++i) {
    const gr::Particle& q = specks[i];
    constexpr auto kUnits = float(1.0 / ge::brush::kUnitM);
    const float middle[3] = {q.p[0] * kUnits, q.p[2] * kUnits, q.p[1] * kUnits};
    const float half = q.size * kUnits / 2, left[2] = {half, -half}, up[2] = {half, -half};
    const std::span<ba::SceneVertex> v = open.vertices.subspan(size_t(i) * 4, 4);
    quad(v, open.indices.subspan(size_t(i) * 6, 6), i * 4, eye, middle, left, up);
    // A shining speck's colour, on its way to its grey; one the room lights as it is painted.
    const double k = q.cool_s > 0 ? ge::core::libm::exp(-double(q.age) / double(q.cool_s)) : 1;
    const double shine = q.kelvin < 0 ? -double(q.kelvin) : 1;
    const double left_of = fades && q.life > 0 ? 1 - double(q.age) / double(q.life) : 1;
    uint8_t rgba[4];
    for (size_t c = 0; c < 3; ++c) {
      const double tint = double(q.albedo) + (double(q.tint[c]) - double(q.albedo)) * k;
      rgba[c] = byte_of(ge::brush::srgb_encode(std::clamp(tint * shine, 0.0, 1.0)));
    }
    rgba[3] = byte_of(double(q.opacity) * left_of);
    for (ba::SceneVertex& corner : v) std::copy(std::begin(rgba), std::end(rgba), corner.rgba);
  }
}

void Q3WornEffects::read_look(const ThingsRead& r, const char* name, Look& out) {
  if (Q3Thing own; name == std::string_view(ge::classic::kQ2HookFiles.cable) &&
                   q3_read_own_thing(r, "shot_links", Q3OwnPlace::shot, own)) {
    out.solid = out.faded = {-1};  // in the material it was read with
    out.skins.push_back(std::move(own));
    return;
  }
  cc::OpenedModel opened;
  std::string error;
  if (!cc::open_model(*r.files, name, opened, error)) return;
  const std::string stem = "worn_fx/" + std::string(name).substr(0, std::string(name).rfind('.'));
  if (opened.form == cc::ModelForm::sprite) {
    const BothPalettes both = read_both_palettes(*r.files);
    const std::vector<gr::SpriteFrame> frames =
        models::sprite_frames_of(opened.sprite, both.of_sprite(name, {}));
    const bool over = std::string_view(name).ends_with(".sp2");  // Quake II's is see-through
    for (size_t n = 0; n < frames.size(); ++n) {
      const gr::SpriteFrame& f = frames[n];
      ge::assets::Image img;
      img.width = int(f.width), img.height = int(f.height);
      img.rgba = f.rgba;
      Picture p;
      p.material =
          own_material(r, stem + "_" + std::to_string(n), over ? Blend::over : Blend::cut, img);
      p.left = f.origin[0], p.right = f.origin[0] - float(f.width);
      p.up = f.origin[1], p.down = f.origin[1] - float(f.height);
      out.pictures.push_back(p);
    }
    return;
  }
  if (opened.form != cc::ModelForm::morph) return;
  out.pitch_up = std::string_view(name).ends_with(".mdl");
  const size_t skins = std::clamp<size_t>(
      std::max(opened.morph.skins.size(), opened.morph.skin_paths.size()), 1, size_t(kMostSkins));
  for (size_t n = 0; n < skins; ++n) {
    Q3Thing thing;
    ge::assets::Image picture;
    if (!q3_read_any_thing(r, name, thing, int(n), {}, &picture)) break;
    const std::string skin = stem + "_" + std::to_string(n);
    out.solid.push_back(own_material(r, skin, Blend::solid, picture));
    out.faded.push_back(own_material(r, skin + "_faded", Blend::over, picture));
    out.skins.push_back(std::move(thing));
  }
}

void Q3WornEffects::read(const ThingsRead& r, const std::vector<Q3WornSet>& sets) {
  const auto wears = [&](std::string_view id) {
    return std::any_of(sets.begin(), sets.end(),
                       [&](const Q3WornSet& s) { return s.wear->id == id; });
  };
  const bool q1 = wears("q1"), q2 = wears("q2");
  any_ = q1 || q2;
  hooked_ = throws_hook(r.models);
  if (!any_ && !hooked_) return;
  Q3ThingSize largest{1, 4, 6};
  for (size_t m = 0; m < looks_.size(); ++m) {
    const std::string_view name = kEffectModels[m];
    const bool cable = hooked_ && m == size_t(EffectModel::hook_segment);
    if (!cable && (name.starts_with("progs/") ? !q1 : !q2)) continue;
    if (m == size_t(EffectModel::place_q1) || m == size_t(EffectModel::place_q2) ||
        m == size_t(EffectModel::figure_q2))
      continue;  // heads and a figure, no effect
    read_look(r, kEffectModels[m], looks_[m]);
    for (const Q3Thing& t : looks_[m].skins) largest = largest.larger(q3_size_of(t.model));
  }
  room_ = largest.times(2 * kMostPlaced);
  if (hooked_) {
    for (const Q3Thing& t : looks_[size_t(EffectModel::hook_segment)].skins)
      room_ += q3_size_of(t.model).times(2 * kMostLinks);
  }
  if (!any_) return;
  if (q1) palette_ = read_both_palettes(*r.files).first;
  sharp_ = own_material(r, "worn_fx/sharp_dot", Blend::dots, dot_picture(true));
  soft_ = own_material(r, "worn_fx/soft_dot", Blend::dots, dot_picture(false));
  room_ += {1, uint32_t(kQ3SpeckMost * 4), uint32_t(kQ3SpeckMost * 6)};
}

void Q3WornEffects::step_specks(const ThingsFrame& f, bool quake, double dt) {
  shown_.assign(f.fx->births.begin(), f.fx->births.end());
  if (quake) {
    effects::take_classic(quakes_, shown_);
  } else {
    for (gr::Particle& q : shown_) effects::unmark_classic(q);
  }
  // Those in flight, on from the last frame, and this one's where they are born.
  std::erase_if(flying_, [&](gr::Particle& q) {
    gr::step_particle(q, float(dt));
    return q.age >= q.life;
  });
  flying_.insert(flying_.end(), shown_.begin(), shown_.end());
  if (flying_.size() > kQ3SpeckMost)
    flying_.erase(flying_.begin(), flying_.end() - ptrdiff_t(kQ3SpeckMost));
  shown_.clear();
  if (quake && palette_.size() >= 768) effects::step_classic(quakes_, dt, palette_, shown_);
}

void Q3WornEffects::add_placed(const ThingsFrame& f, const Placed& p, const Look& look,
                               const ca::Q3FrameEyes& eyes, ca::Q3MeshList& list) {
  const uint8_t shown = byte_of(double(p.alpha));
  if (!look.pictures.empty()) {
    const Picture& picture =
        look.pictures[size_t(std::clamp(p.frame, 0, int(look.pictures.size()) - 1))];
    const float middle[3] = {p.origin.x, p.origin.y, p.origin.z};
    const float left[2] = {picture.left * p.scale, picture.right * p.scale};
    const float up[2] = {picture.up * p.scale, picture.down * p.scale};
    for (const ba::SceneEye* eye : {&eyes.eye, eyes.through}) {
      if (eye == nullptr || picture.material < 0) continue;
      ba::PlacedMesh mesh;
      mesh.material = uint32_t(picture.material);
      mesh.colour[3] = shown;
      mesh.shown = eye == eyes.through ? 2 : eyes.through != nullptr ? 1 : 0;
      const ca::Q3MeshList::Open open = list.add(mesh, 4, 6);
      quad(open.vertices, open.indices, 0, *eye, middle, left, up);
      for (ba::SceneVertex& v : open.vertices)
        std::fill(std::begin(v.rgba), std::end(v.rgba), uint8_t{255});
    }
    return;
  }
  if (look.skins.empty()) return;
  const auto skin = size_t(std::clamp(p.skin, 0, int(look.skins.size()) - 1));
  ca::Q3ModelOnFrame on;
  on.model = &look.skins[skin].model;
  on.look = &look.skins[skin].look;
  on.frame = p.frame;
  on.before = p.frame_from >= 0 ? p.frame_from : p.frame;
  on.back = p.frame_from >= 0 ? 1 - p.frame_f : 0;
  on.material = p.alpha < 1 ? look.faded[skin] : look.solid[skin];
  on.colour[3] = shown;
  const ge::shooter::ViewAxes turned = ge::shooter::angle_vectors(
      {look.pitch_up ? -p.angles.x : p.angles.x, p.angles.y, p.angles.z});
  on.place.origin = {p.origin.x, p.origin.y, p.origin.z};
  const ge::shooter::Vec3f axes[3] = {turned.forward * p.scale, turned.right * -p.scale,
                                      turned.up * p.scale};
  for (size_t a = 0; a < 3; ++a) on.place.axis[a] = {axes[a].x, axes[a].y, axes[a].z};
  on.lit_at = on.place.origin;
  ca::add_q3_model_by_eye(list, f.map->light_grid, *f.look, on, eyes);
}

void Q3WornEffects::add(const ThingsFrame& f, const server::Q3Wear* wear,
                        const ca::Q3FrameEyes& eyes, ca::Q3MeshList& list) {
  if (!f.classic || f.fx == nullptr) return;
  const bool quake = wear != nullptr && wear->id == "q1";
  const bool worn = any_ && (quake || (wear != nullptr && wear->id == "q2"));
  if (!worn && !hooked_) return;
  const double now = double(f.eye->seconds), dt = now - last_s_;
  last_s_ = now;
  if (dt < 0 || dt > 1) quakes_.live.clear(), flying_.clear();  // the clock was moved
  const bool casts = std::exchange(list.casts, false);
  uint32_t placed = 0, links = 0;
  for (const Placed& p : f.fx->models) {
    const int m = p.modelindex - f.fx->effect_models;
    if (m < 0 || size_t(m) >= looks_.size() || p.alpha <= 0) continue;
    if (!worn && m != int(EffectModel::hook_segment)) continue;
    const Look& look = looks_[size_t(m)];
    if (look.pictures.empty() && look.skins.empty()) continue;
    if (m == int(EffectModel::hook_segment) ? ++links > kMostLinks : ++placed > kMostPlaced)
      continue;
    add_placed(f, p, look, eyes, list);
  }
  if (worn && (f.picture == nullptr || f.picture->particles)) {
    step_specks(f, quake, std::clamp(dt, 0.0, kLongestStep));
    SpeckView sight;
    for (int k = 0; k < 3; ++k) {
      // The engine's axes: the map's across, up in the middle.
      const int from = k == 0 ? 0 : 3 - k;
      sight.eye[k] = double(eyes.eye.at[from]) * ge::brush::kUnitM;
      sight.forward[k] = double(eyes.eye.ahead[from]);
    }
    sight.focal_px = sight.width_px / 2 / std::tan(0.5 * double(f.eye->fov_x) * kRadians);
    sight.quake = true;
    size_classic_specks(shown_, sight);
    add_q3_specks(list, eyes.eye, shown_, sharp_, false);
    shown_ = flying_;
    sight.quake = false;
    size_classic_specks(shown_, sight);
    add_q3_specks(list, eyes.eye, shown_, soft_, true);
  }
  list.casts = casts;
}

}  // namespace shooters_edge::client
