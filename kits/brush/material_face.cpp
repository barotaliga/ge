// A material read as one face (material_face.hpp).
//
// ge:summary A material's stages read as one picture, its cut, its light and its glow
// ge:keywords material face material-face base-stage blend-class cutout window glow hidden
// ge:skill brush
// ge:test tests/brush_material_face_test.cpp
#include "brush/material_face.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <utility>

namespace ge::brush {
namespace {

constexpr uint32_t kNotDrawn = 0x80;                     // the surface flag
constexpr uint32_t kLiquidContents = 0x8 | 0x10 | 0x20;  // lava, slime, water

// What a stage does to the frame under it.
enum class Lays : uint8_t { over, multiplied, by_alpha, by_clear, added };

Lays lays(const Stage& s) {
  if (!s.blended() || (s.src == Factor::one && s.dst == Factor::zero)) return Lays::over;
  if (s.dst == Factor::one || (s.src == Factor::one && s.dst == Factor::one_minus_src_colour))
    return Lays::added;
  if (s.src == Factor::src_alpha && s.dst == Factor::one_minus_src_alpha) return Lays::by_alpha;
  if (s.src == Factor::one_minus_src_alpha && s.dst == Factor::src_alpha) return Lays::by_clear;
  if (s.src == Factor::dst_colour || s.dst == Factor::src_colour) return Lays::multiplied;
  return Lays::by_alpha;
}

// Blended over what is under it, by its alpha or by how clear that is.
bool blends(Lays how) { return how == Lays::by_alpha || how == Lays::by_clear; }

// How a picture laid by a stage joins the face's pictures under it.
FaceJoin join_of(Lays how) {
  switch (how) {
    case Lays::multiplied:
      return FaceJoin::multiplied;
    case Lays::by_alpha:
      return FaceJoin::by_alpha;
    case Lays::by_clear:
      return FaceJoin::by_clear;
    case Lays::added:
      return FaceJoin::added;
    case Lays::over:
      break;
  }
  return FaceJoin::over;
}

// A colour that changes with the clock or with who wears it.
bool colour_varies(const Stage& s) {
  return s.colour == ColourFrom::wave || s.colour == ColourFrom::entity ||
         s.colour == ColourFrom::one_minus_entity;
}

// A stage's brightness holds, or only trembles about whole (a screen's glass).
bool all_but_steady(const Stage& s) {
  if (s.colour != ColourFrom::wave) return !colour_varies(s);
  constexpr float kTremble = 0.1f;
  return std::fabs(s.colour_wave.base - 1) <= kTremble &&
         std::fabs(s.colour_wave.amplitude) <= kTremble;
}

// A stage that multiplies its picture into the light under it and adds that light again by the
// material's highlight (MaterialFace::shine).
bool shines(const Stage& s) {
  return s.alpha == AlphaFrom::specular_light && s.src == Factor::dst_colour &&
         s.dst == Factor::src_alpha;
}

// The layer's own picture file, laid by the surface's coordinates; null for any other layer.
const Picture* own_picture(const Layer& layer) {
  if (layer.lightmap || layer.frames.empty()) return nullptr;
  if (layer.coords == CoordsFrom::environment || layer.coords == CoordsFrom::lightmap)
    return nullptr;
  const Picture& p = layer.frames[0];
  return p.kind == PictureKind::file && !p.name.empty() ? &p : nullptr;
}

const Picture* own_picture(const Stage& stage) {
  for (const Layer& layer : stage.layers)
    if (const Picture* p = own_picture(layer)) return p;
  return nullptr;
}

// Its own picture's coordinates change with the clock.
bool moves(const Stage& stage) {
  for (const Layer& layer : stage.layers) {
    if (own_picture(layer) == nullptr) continue;
    return std::any_of(layer.moves.begin(), layer.moves.end(), [](const CoordMove& move) {
      return move.kind != MoveKind::scale && move.kind != MoveKind::none;
    });
  }
  return false;
}

// Its own picture turns or swells about its middle (a fan, a floor's ring, a gear over a fire).
bool turns(const Stage& stage) {
  for (const Layer& layer : stage.layers) {
    if (own_picture(layer) == nullptr) continue;
    return std::any_of(layer.moves.begin(), layer.moves.end(), [](const CoordMove& move) {
      return (move.kind == MoveKind::rotate && move.rotate_speed != 0) ||
             (move.kind == MoveKind::stretch && move.wave.amplitude != 0 &&
              move.wave.frequency != 0);
    });
  }
  return false;
}

bool by_vertices(const Stage& stage) {
  return stage.colour == ColourFrom::vertex || stage.colour == ColourFrom::exact_vertex;
}

// A stage blended by its picture's alpha alone. One coloured by the vertices takes their alpha
// too without its script saying so; the maps' models carry a full one there.
bool lies_whole(const Stage& stage) {
  return stage.alpha == AlphaFrom::identity || stage.alpha == AlphaFrom::as_colour ||
         (stage.alpha == AlphaFrom::vertex && by_vertices(stage));
}

// The layer's picture file laid by the view's reflection; null for any other layer.
const Picture* reflected_picture(const Layer& layer) {
  if (layer.lightmap || layer.frames.empty() || layer.coords != CoordsFrom::environment)
    return nullptr;
  const Picture& p = layer.frames[0];
  return p.kind == PictureKind::file && !p.name.empty() ? &p : nullptr;
}

const Layer* reflected_layer(const Stage& stage) {
  for (const Layer& layer : stage.layers)
    if (reflected_picture(layer) != nullptr) return &layer;
  return nullptr;
}

// How many times a layer's picture repeats, by its script's scales.
void scale_by(const Layer& layer, float repeats[2]) {
  for (const CoordMove& move : layer.moves) {
    if (move.kind != MoveKind::scale) continue;
    for (int k = 0; k < 2; ++k) repeats[k] *= move.scale[k] != 0 ? move.scale[k] : 1;
  }
}

bool has_lightmap(const Stage& stage) {
  for (const Layer& layer : stage.layers) {
    if (layer.lightmap) return true;
    if (!layer.frames.empty() && layer.frames[0].kind == PictureKind::lightmap) return true;
  }
  return false;
}

// One layer's texel `in` laid on the texel `to` made so far (the first sets it, alpha and all).
void lay(const FaceLayer& layer, bool first, const uint8_t* in, uint8_t* to) {
  if (first || layer.join == FaceJoin::over) {
    for (int k = 0; k < 3; ++k) to[k] = in[k];
    if (first) to[3] = in[3];
  } else if (layer.join == FaceJoin::by_alpha) {
    for (int k = 0; k < 3; ++k)
      to[k] = uint8_t((int(in[k]) * in[3] + int(to[k]) * (255 - in[3]) + 127) / 255);
  } else if (layer.join == FaceJoin::by_clear) {
    for (int k = 0; k < 3; ++k)
      to[k] = uint8_t((int(in[k]) * (255 - in[3]) + int(to[k]) * in[3] + 127) / 255);
  } else if (layer.join == FaceJoin::multiplied) {
    for (int k = 0; k < 3; ++k) to[k] = uint8_t((int(to[k]) * in[k] + 127) / 255);
  } else {
    for (int k = 0; k < 3; ++k) to[k] = uint8_t(std::min(255, int(to[k]) + int(in[k])));
  }
}

// What is left of a reflection, `to`, under one more layer laid over it: what the layer lets
// through where it is blended, its picture's share where it is multiplied.
void lay_over_reflection(const FaceLayer& layer, const uint8_t* in, uint8_t* to) {
  if (layer.join == FaceJoin::multiplied) return lay(layer, false, in, to);
  const int through = layer.join == FaceJoin::by_clear   ? in[3]
                      : layer.join == FaceJoin::by_alpha ? 255 - in[3]
                                                         : 0;
  for (int k = 0; k < 3; ++k) to[k] = uint8_t((int(to[k]) * through + 127) / 255);
}

bool keeps(AlphaTest test, uint8_t alpha) {
  switch (test) {
    case AlphaTest::above_0:
      return alpha > 0;
    case AlphaTest::below_128:
      return alpha < 128;
    case AlphaTest::from_128:
      return alpha >= 128;
    case AlphaTest::none:
      break;
  }
  return true;
}

constexpr int kReflectionMax = 512;  // a repeated reflection's side, at most, in texels

// `from` repeated `repeats` times across and down (under 1, that part of it magnified), read
// between its texels.
assets::Image repeated(const assets::Image& from, const float repeats[2]) {
  assets::Image out;
  const auto side = [](int size, float times) {
    return std::max(size, std::min(kReflectionMax, int(std::ceil(float(size) * times))));
  };
  out.width = side(from.width, repeats[0]);
  out.height = side(from.height, repeats[1]);
  out.rgba.resize(size_t(out.width) * size_t(out.height) * 4);
  const auto turned = [](int at, int size) { return ((at % size) + size) % size; };
  for (int y = 0; y < out.height; ++y) {
    const float v = (float(y) + 0.5f) / float(out.height) * repeats[1] * float(from.height) - 0.5f;
    const int y0 = int(std::floor(v));
    for (int x = 0; x < out.width; ++x) {
      const float u = (float(x) + 0.5f) / float(out.width) * repeats[0] * float(from.width) - 0.5f;
      const int x0 = int(std::floor(u));
      const float fx = u - float(x0), fy = v - float(y0);
      const auto texel = [&](int dx, int dy) {
        return &from.rgba[(size_t(turned(y0 + dy, from.height)) * size_t(from.width) +
                           size_t(turned(x0 + dx, from.width))) *
                          4];
      };
      const uint8_t *a = texel(0, 0), *b = texel(1, 0), *c = texel(0, 1), *d = texel(1, 1);
      uint8_t* to = &out.rgba[(size_t(y) * size_t(out.width) + size_t(x)) * 4];
      for (int k = 0; k < 4; ++k) {
        const float top = float(a[k]) + (float(b[k]) - float(a[k])) * fx;
        const float low = float(c[k]) + (float(d[k]) - float(c[k])) * fx;
        to[k] = uint8_t(std::clamp(top + (low - top) * fy + 0.5f, 0.0f, 255.0f));
      }
    }
  }
  return out;
}

// How a stage's picture moves over its surface; none for one that is still, turns or swells, or
// moves too slowly to be told from still.
std::optional<RunningPicture> running(const Layer& layer) {
  RunningPicture r;
  for (const CoordMove& move : layer.moves) {
    switch (move.kind) {
      case MoveKind::scale:
        for (int k = 0; k < 2; ++k) {
          const float by = move.scale[k] != 0 ? move.scale[k] : 1;
          r.repeats[k] *= by;
          r.slide[k] *= by;
          r.sway[k] *= by;
        }
        break;
      case MoveKind::scroll:
        for (int k = 0; k < 2; ++k) r.slide[k] += move.scroll[k];
        break;
      case MoveKind::turbulence:
        for (int k = 0; k < 2; ++k) r.sway[k] += move.wave.amplitude;
        r.sway_hz = move.wave.frequency;
        r.sway_from = move.wave.phase;
        break;
      default:
        break;
    }
  }
  constexpr float kPace = 0.02f;  // its widths a second: less is a stain, not a movement
  constexpr float kTurn = 6.2831853f;
  float pace = 0;
  for (int k = 0; k < 2; ++k)
    pace = std::max({pace, std::fabs(r.slide[k]), std::fabs(r.sway[k] * r.sway_hz) * kTurn});
  return pace >= kPace ? std::optional(r) : std::nullopt;
}

// How much of a stage's reflection shows, by the factor its colour is taken by: the alpha an
// opaque `under` left in the frame counts, no other's.
ReflectionShare share_of(const Stage& stage, const Stage& under) {
  if (lays(under) != Lays::over || !lies_whole(under)) return ReflectionShare::whole;
  if (stage.src == Factor::one_minus_dst_alpha) return ReflectionShare::by_clear;
  return stage.src == Factor::dst_alpha ? ReflectionShare::by_solid : ReflectionShare::whole;
}

// The reflection's part at a texel whose first picture has this alpha.
uint8_t part_of(ReflectionShare share, uint8_t alpha) {
  if (share == ReflectionShare::whole) return 255;
  return share == ReflectionShare::by_clear ? uint8_t(255 - alpha) : alpha;
}

// A picture read whole: its size and its bytes agree.
bool read_whole(const FacePictures& pictures, std::string_view name, assets::Image* out) {
  return pictures(name, out) && out->width > 0 && out->height > 0 &&
         out->rgba.size() == size_t(out->width) * size_t(out->height) * 4;
}

// Every texel the average of them all, over `part`.
void make_even(std::vector<uint8_t>& rgba, uint64_t part) {
  uint64_t sum[4] = {};
  for (size_t i = 0; i < rgba.size(); ++i) sum[i % 4] += rgba[i];
  const uint64_t texels = std::max<size_t>(1, rgba.size() / 4);
  for (size_t i = 0; i < rgba.size(); ++i) rgba[i] = uint8_t(sum[i % 4] / (part * texels));
}

// The colour of what lies over a reflection, `rest`'s average over its own brightness, in steps:
// what the reflection's picture is tinted by, since a texel keeps only how bright `rest` is.
// All ones where that is all but grey.
std::array<float, 3> hue_over(const std::vector<uint8_t>& rest) {
  double sum[3] = {};
  for (size_t i = 0; i + 3 < rest.size(); i += 4)
    for (size_t k = 0; k < 3; ++k) sum[k] += rest[i + k];
  const double bright = (sum[0] * 77 + sum[1] * 150 + sum[2] * 29) / 256;
  std::array<float, 3> hue = {1, 1, 1};
  if (bright <= 0) return hue;
  constexpr double kSteps = 16;  // coarse, so materials of one colour share one picture
  for (size_t k = 0; k < 3; ++k) hue[k] = float(std::round(sum[k] / bright * kSteps) / kSteps);
  return hue;
}

// The texel a repeating picture of `size` texels shows at `along` (1 a whole picture).
int wrapped(double along, int size) {
  const double part = along - std::floor(along);
  return std::min(size - 1, int(part * double(size)));
}

}  // namespace

bool played_over(const Material& m, const MaterialFace& face) {
  if (face.kind != FaceKind::hidden || m.refused() || m.sky || m.drawn() == 0) return false;
  return (m.surface_flags & kNotDrawn) == 0 && (m.contents & kLiquidContents) == 0;
}

bool looked_through(const Material& m) {
  return !m.refused() && m.sort == sort_class::kPortal && (m.surface_flags & kNotDrawn) == 0;
}

uint32_t stages_played_over(const Material& m, const MaterialFace& face) {
  if (played_over(m, face) || looked_through(m) || face.light_under) return ~0u;
  return face.kind == FaceKind::hidden || m.refused() ? 0 : face.light_stages;
}

const Sun* map_sun(const Map& map, const MaterialBook& book) {
  if (map.family != Family::v46) return nullptr;
  for (const Texture& t : map.textures) {
    const Material* m = book.find(t.name);
    if (m != nullptr && !m->refused() && m->sky && m->sun.set) return &m->sun;
  }
  return nullptr;
}

std::vector<uint32_t> textures_played_over(const Map& map, const MaterialBook& book,
                                           const MaterialFiles& files, bool skies) {
  std::vector<uint32_t> out(map.textures.size(), 0);
  if (map.family != Family::v46) return out;
  for (size_t i = 0; i < map.textures.size(); ++i) {
    const Texture& t = map.textures[i];
    const Material* m = (t.flags & kNotDrawn) == 0 ? book.find(t.name) : nullptr;
    if (m == nullptr || m->refused()) continue;
    out[i] = m->sky ? (skies ? ~0u : 0) : stages_played_over(*m, material_face(*m, files));
  }
  return out;
}

MaterialFace material_face(const Material& m, const MaterialFiles& files, bool fades) {
  MaterialFace f;
  f.both_sides = m.cull == Cull::none;
  const int drawn = m.drawn();
  const auto stage_at = [&m](int i) -> const Stage& { return m.stages[size_t(i)]; };
  if (m.sky) {
    f.light = FaceLight::full;
    // The far box's top where the files hold it; a box that is not there leaves the clouds.
    if (const std::string top = m.sky_outer.empty() ? std::string() : sky_side(m.sky_outer, 4);
        !top.empty() && (!files.has_picture || files.has_picture(top))) {
      f.picture = top;
      return f;
    }
    // The cloud layers as their stages blend them, sized by the first.
    std::vector<FaceLayer> clouds;
    for (int i = 0; i < drawn; ++i) {
      const Picture* p = own_picture(stage_at(i));
      if (p == nullptr) continue;
      FaceLayer cloud;
      cloud.picture = p->name;
      if (!clouds.empty()) cloud.join = join_of(lays(stage_at(i)));
      clouds.push_back(std::move(cloud));
    }
    if (!clouds.empty()) f.picture = clouds.front().picture;
    if (clouds.size() > 1) f.layers = std::move(clouds);
    return f;
  }
  if ((m.surface_flags & kNotDrawn) != 0 || drawn == 0) {
    f.kind = FaceKind::hidden;
    return f;
  }
  bool lit_by_map = false;
  for (int i = 0; i < drawn; ++i) lit_by_map = lit_by_map || has_lightmap(stage_at(i));
  if ((m.contents & kLiquidContents) != 0) {
    f.light = FaceLight::full;
    for (int i = 0; i < drawn && f.picture.empty(); ++i)
      if (const Picture* p = own_picture(stage_at(i))) f.picture = p->name;
    if (f.picture.empty()) f.kind = FaceKind::hidden;
    return f;
  }
  // The stage that paints the surface: `covered` once anything opaque lies under a stage.
  int base = -1;
  bool covered = false;
  bool lit_before = false;  // a picture's light added before the stage that paints
  for (int i = 0; i < drawn && base < 0; ++i) {
    const Stage& stage = stage_at(i);
    const Lays how = lays(stage);
    const Picture* p = own_picture(stage);
    lit_before = lit_before || (p != nullptr && how == Lays::added && !covered);
    // A picture multiplied into the frame with nothing of the surface under it only tints what
    // is behind (a fog's drifting cloud): it paints no surface.
    const bool tints = how == Lays::multiplied && !covered;
    if (p != nullptr && how != Lays::added && !tints) {
      if (blends(how) && !covered) {
        if (m.polygon_offset) break;  // a decal over another surface: left out
        f.kind = FaceKind::window;
      } else if (stage.alpha_test != AlphaTest::none) {
        f.kind = FaceKind::cutout;
        f.cut = stage.alpha_test;
      }
      f.picture = p->name;
      base = i;
    }
    covered = covered || how == Lays::over;
  }
  if (base < 0) {
    f.kind = FaceKind::hidden;
    return f;
  }
  f.light_under = lit_before && (f.kind == FaceKind::cutout || f.kind == FaceKind::window);
  if (!lit_by_map) {
    // A picture that runs under one lit by its vertices, showing in its holes: a head of stone
    // with a fire inside. One still picture holds neither the running nor the fire's own light.
    bool runs = false;
    for (int i = base; i < drawn; ++i) {
      const Stage& stage = stage_at(i);
      if (own_picture(stage) == nullptr) continue;
      if (runs && blends(lays(stage)) && lies_whole(stage) && by_vertices(stage))
        f.light_under = true;
      runs = runs || moves(stage);
    }
  }
  // The pictures later stages lay over the base or multiply into it, while they hold still in
  // colour and alpha; the face takes the size of the first layer whose coordinates do not move.
  const auto layer_from = [](const Layer& layer, FaceJoin join) {
    FaceLayer made;
    made.join = join;
    made.picture = own_picture(layer)->name;
    scale_by(layer, made.repeats);
    return made;
  };
  const auto layer_of = [&layer_from](const Stage& stage, FaceJoin join) {
    for (const Layer& layer : stage.layers)
      if (own_picture(layer) != nullptr) return layer_from(layer, join);
    return FaceLayer{};
  };
  int sized_by = moves(stage_at(base)) ? -1 : base;
  std::vector<FaceLayer> layers{layer_of(stage_at(base), FaceJoin::over)};
  layers[0].shines = shines(stage_at(base));
  // A first stage of two pictures: the second multiplied into the first, or added (a glow).
  if (const Layer& second = stage_at(base).layers[1];
      own_picture(stage_at(base).layers[0]) != nullptr && own_picture(second) != nullptr) {
    if (m.combine == Combine::modulate)
      layers.push_back(layer_from(second, FaceJoin::multiplied));
    else if (m.combine == Combine::add && second.moves.empty())
      f.glow = own_picture(second)->name;
  }
  const auto reflects = [&f](const Layer& layer) {
    f.reflection = reflected_picture(layer)->name;
    scale_by(layer, f.reflection_repeats);
    // what it slides by, in widths of the picture as it is seen repeated
    for (const CoordMove& move : layer.moves)
      if (move.kind == MoveKind::scroll)
        for (int k = 0; k < 2; ++k) f.run.slide[k] += move.scroll[k] / f.reflection_repeats[k];
  };
  // The metal: the material's first stage is the view's reflection, whole, and the pictures are
  // laid over it (a steel door's paint). The reflection then lies under every one of them.
  bool metal = base > 0 && lays(stage_at(0)) == Lays::over && !stage_at(0).detail &&
               !colour_varies(stage_at(0)) && reflected_layer(stage_at(0)) != nullptr;
  for (int i = 1; i < drawn && metal; ++i) {
    const Stage& stage = stage_at(i);
    const Lays how = lays(stage);
    if (how == Lays::added || stage.detail) continue;
    metal = how == Lays::multiplied || (blends(how) && lies_whole(stage));
    f.reflection_lit = f.reflection_lit || has_lightmap(stage);
  }
  if (metal) {
    reflects(*reflected_layer(stage_at(0)));
  } else {
    f.reflection_lit = false;
  }
  // The base's own blend counts where the reflection is under it, or where it covers by how
  // clear its alpha is; a lone picture is otherwise the face's as it stands.
  if (const Lays how = lays(stage_at(base)); metal || how == Lays::by_clear)
    layers[0].join = join_of(how);
  // The reflection: the first added stage laid by the view's reflection, kept when every stage
  // after it that is not more light multiplies it or is blended over it.
  int reflect_at = metal ? 0 : -1;
  // It may be the base's own second picture (two stages read as one).
  if (const Layer& second = stage_at(base).layers[1];
      !metal && m.combine == Combine::add && reflected_picture(second) != nullptr &&
      own_picture(stage_at(base).layers[0]) != nullptr && !colour_varies(stage_at(base))) {
    reflect_at = base;
    reflects(second);
  }
  for (int i = base + 1; i < drawn && reflect_at < 0; ++i) {
    const Stage& stage = stage_at(i);
    if (lays(stage) != Lays::added || stage.detail || colour_varies(stage)) continue;
    if (const Layer* layer = reflected_layer(stage)) {
      reflect_at = i;
      reflects(*layer);
      f.reflection_share = share_of(stage, stage_at(base));
    }
  }
  bool multiplied_after = metal;
  for (int i = reflect_at + 1; !metal && reflect_at >= 0 && i < drawn; ++i) {
    const Stage& stage = stage_at(i);
    const Lays how = lays(stage);
    if (how == Lays::added || stage.detail) continue;
    if (how != Lays::multiplied && !(blends(how) && lies_whole(stage))) {
      multiplied_after = false;
      break;
    }
    multiplied_after = true;
    f.reflection_lit = f.reflection_lit || has_lightmap(stage);
  }
  if (!multiplied_after) {
    f.reflection.clear();
    f.reflection_lit = false;
    f.reflection_share = ReflectionShare::whole;
    f.run = {};
    reflect_at = -1;
  }
  // The running picture: the base, or a stage that adds to it, under one that is blended over
  // it. A face carries one picture apart from its own; a reflection it already has is kept.
  const auto runs_at = [&](int i) -> std::optional<RunningPicture> {
    const Stage& stage = stage_at(i);
    const Layer& layer = stage.layers[0];
    if (!lit_by_map || f.kind == FaceKind::window || stage.detail || colour_varies(stage) ||
        own_picture(layer) == nullptr || (i != base && lays(stage) != Lays::added))
      return std::nullopt;
    bool blended = false;
    for (int k = i + 1; k < drawn; ++k) {
      const Lays how = lays(stage_at(k));
      if (how == Lays::added || stage_at(k).detail) continue;
      if (how == Lays::over || (blends(how) && !lies_whole(stage_at(k)))) return std::nullopt;
      blended =
          blended || (blends(how) && !moves(stage_at(k)) && own_picture(stage_at(k)) != nullptr);
    }
    return blended ? running(layer) : std::nullopt;
  };
  for (int i = base; i < drawn && reflect_at < 0; ++i) {
    const std::optional<RunningPicture> run = runs_at(i);
    if (!run) continue;
    reflect_at = i;
    f.reflection_runs = true;
    f.run = *run;
    f.reflection = own_picture(stage_at(i).layers[0])->name;
    for (int k = i + 1; k < drawn; ++k)
      f.reflection_lit = f.reflection_lit || has_lightmap(stage_at(k));
    layers[0].runs = i == base;
  }
  for (int i = base + 1; i < drawn; ++i) {
    const Stage& stage = stage_at(i);
    const Lays how = lays(stage);
    if (f.reflection_runs && i > reflect_at && how == Lays::added && !stage.detail &&
        all_but_steady(stage)) {
      // the glass over a screen's noise: the noise is what the face carries apart
      if (const Layer* glass = reflected_layer(stage)) {
        FaceLayer sheen;
        sheen.picture = reflected_picture(*glass)->name;
        sheen.join = FaceJoin::added;
        sheen.even = true;
        layers.push_back(sheen);
        continue;
      }
    }
    if (const Layer* shade = reflected_layer(stage); shade != nullptr && how == Lays::multiplied &&
                                                     !stage.detail && !has_lightmap(stage) &&
                                                     all_but_steady(stage)) {
      // a shade the view's reflection lays over the finished face (a banner's folds)
      FaceLayer even;
      even.picture = reflected_picture(*shade)->name;
      even.join = FaceJoin::multiplied;
      even.even = true;
      even.over_reflection = reflect_at >= 0 && i > reflect_at;
      layers.push_back(even);
      continue;
    }
    if (stage.detail || own_picture(stage) == nullptr) continue;
    if (!blends(how) && how != Lays::multiplied) continue;
    if (colour_varies(stage)) continue;
    if (fades && how == Lays::by_alpha && stage.alpha == AlphaFrom::vertex) {
      // By the corners' alpha: the face's second picture, where it is still and has the room.
      const bool room = f.blend.picture.empty() && reflect_at < 0 && f.kind == FaceKind::solid;
      if (room && !moves(stage)) f.blend = layer_of(stage, FaceJoin::by_alpha);
      continue;
    }
    if (blends(how) && !lies_whole(stage)) continue;
    layers.push_back(layer_of(stage, join_of(how)));
    if (how == Lays::multiplied && !f.blend.picture.empty())
      f.blend_shade.push_back(layers.back().picture);
    layers.back().shines = shines(stage) && !layers.front().shines;
    layers.back().over_reflection = reflect_at >= 0 && i > reflect_at;
    if (sized_by < 0 && !moves(stage)) {
      sized_by = i;
      f.picture = layers.back().picture;
    }
  }
  layers[0].over_reflection = metal;
  for (const FaceLayer& layer : layers) f.shine = f.shine || layer.shines;
  // Every layer's repeats are counted across the sizing one, whose own the face keeps.
  for (const FaceLayer& layer : layers)
    if (layer.picture == f.picture)
      for (int k = 0; k < 2; ++k) f.repeats[k] = layer.repeats[k];
  for (FaceLayer& layer : layers) {
    for (int k = 0; k < 2; ++k) layer.repeats[k] /= f.repeats[k];
    constexpr float kSpread = 0.5f;  // of a repeat across the face's picture: wider is a shade
    if (layer.join == FaceJoin::multiplied && !layer.shines && !layer.over_reflection)
      layer.even = std::fabs(layer.repeats[0]) < kSpread && std::fabs(layer.repeats[1]) < kSpread;
  }
  for (int k = 0; k < 2; ++k) {
    f.run.repeats[k] /= f.repeats[k];
    f.blend.repeats[k] /= f.repeats[k];
  }
  if (layers.size() > 1 || layers[0].join != FaceJoin::over) {
    f.layers = std::move(layers);
  }
  // Without a lightmap a picture its script colours by the vertices keeps their light.
  bool coloured = !m.scripted;
  for (int i = base; i < drawn; ++i)
    coloured = coloured || (by_vertices(stage_at(i)) && lays(stage_at(i)) != Lays::added);
  if (lit_by_map)
    f.light = coloured ? FaceLight::map : FaceLight::map_or_full;
  else if (by_vertices(stage_at(base)))
    f.light = FaceLight::vertices;
  else
    f.light = FaceLight::full;
  // A reflection coloured by the vertices is dimmed by them as the picture over it is.
  if (!f.reflection.empty() && f.light == FaceLight::vertices && by_vertices(stage_at(reflect_at)))
    f.reflection_lit = true;
  // The later stages that add light; the first still picture among them is the face's glow,
  // unless the first stage's own second picture already is. Those with nothing but more light
  // after them are light on the finished surface (`light_stages`): one a later stage covers or
  // multiplies is part of the surface's own colour, and cannot be drawn apart from it.
  const bool glows_already = !f.glow.empty();
  int finished = base;  // the last stage that paints or tints the surface
  for (int i = base + 1; i < drawn; ++i)
    if (lays(stage_at(i)) != Lays::added && !stage_at(i).detail) finished = i;
  for (int i = base + 1; i < drawn; ++i) {
    const Stage& stage = stage_at(i);
    if (lays(stage) != Lays::added || stage.detail) continue;
    if (i > finished && i < 32) f.light_stages |= 1u << i;
    for (const Layer& layer : stage.layers) {
      const Picture* p = own_picture(layer);
      if (p == nullptr || !layer.moves.empty() || !f.glow.empty()) continue;
      f.glow = p->name;
      f.glow_played = i > finished && i < 32;
    }
  }
  if (glows_already) f.glow_played = false;
  for (int i = 0; i <= finished; ++i)
    f.light_under = f.light_under || (!stage_at(i).detail && turns(stage_at(i)));
  return f;
}

MapPicture face_picture(std::string_view name, const MaterialFace& face,
                        const FacePictures& pictures) {
  MapPicture out;
  out.both_sides = face.both_sides;
  out.name = std::string(name);
  out.light = face.light;
  for (size_t k = 0; k < 2; ++k) out.repeats[k] = face.repeats[k];
  if (face.kind == FaceKind::hidden) {
    out.hidden = true;
    return out;
  }
  assets::Image img;
  if (face.picture.empty() || !read_whole(pictures, face.picture, &img)) return out;
  const size_t texels = size_t(img.width) * size_t(img.height);
  // The shine's brightness: the face's pictures with the shining one taken as grey by its alpha
  // (the highlight's share it lets through), its light's share.
  std::vector<uint8_t> rest;
  const bool reflects = !face.reflection.empty();
  if ((face.shine || reflects) && face.glow.empty()) rest.assign(texels * 4, 255);
  if (!face.layers.empty()) {
    // The layers laid in order into a picture of the sizing one's size; the first gives the alpha.
    // One that joins what is under it by more than covering lies over a dark ground.
    std::vector<uint8_t> made(texels * 4, 255);
    bool first = true;
    for (const FaceLayer& layer : face.layers) {
      assets::Image from;
      if (!read_whole(pictures, layer.picture, &from)) continue;
      // Half of a glass's: the running picture is added to it as light, and a whole average drowns
      // a dark one's noise. All of a shade's, which multiplies.
      if (layer.even) make_even(from.rgba, layer.join == FaceJoin::multiplied ? 1 : 2);
      for (int y = 0; y < img.height; ++y) {
        const int fy =
            wrapped((double(y) + 0.5) / img.height * double(layer.repeats[1]), from.height);
        for (int x = 0; x < img.width; ++x) {
          const int fx =
              wrapped((double(x) + 0.5) / img.width * double(layer.repeats[0]), from.width);
          const uint8_t* in = &from.rgba[(size_t(fy) * size_t(from.width) + size_t(fx)) * 4];
          const size_t at = (size_t(y) * size_t(img.width) + size_t(x)) * 4;
          // the reflection's: only the layers over it; the shine's: all but its own
          if (reflects && !rest.empty() && first && face.reflection_share != ReflectionShare::whole)
            for (size_t k = 0; k < 3; ++k) rest[at + k] = part_of(face.reflection_share, in[3]);
          if (reflects && !rest.empty() && layer.over_reflection)
            lay_over_reflection(layer, in, &rest[at]);
          // the shining picture lends only its alpha, which is how much of the highlight shows
          const uint8_t mask[4] = {in[3], in[3], in[3], 255};
          if (!reflects && !rest.empty()) lay(layer, first, layer.shines ? mask : in, &rest[at]);
          if (layer.runs) {
            for (int k = 0; k < 3; ++k) made[at + size_t(k)] = 0;
          } else if (first && layer.join != FaceJoin::over) {
            for (int k = 0; k < 3; ++k) made[at + size_t(k)] = 0;
            made[at + 3] = layer.join == FaceJoin::by_clear ? uint8_t(255 - in[3]) : in[3];
            lay(layer, false, in, &made[at]);
          } else {
            lay(layer, first, in, &made[at]);
          }
        }
      }
      first = false;
    }
    if (!first) img.rgba = std::move(made);
  } else if (reflects && !rest.empty()) {
    // one picture under the reflection: what its alpha gives of it
    for (size_t i = 0; i < texels * 4; ++i)
      if (i % 4 != 3) rest[i] = part_of(face.reflection_share, img.rgba[i | 3]);
  } else if (face.shine && !rest.empty()) {
    // its only picture is the shining one: its alpha alone
    for (size_t i = 0; i < texels; ++i)
      rest[i * 4] = rest[i * 4 + 1] = rest[i * 4 + 2] = img.rgba[i * 4 + 3];
  }
  if (face.kind == FaceKind::window) {
    // A picture whose alpha is nearly all clear or solid is a grate: cut by it. Else a pane.
    size_t sharp = 0;
    uint64_t sum = 0;
    for (size_t i = 0; i < texels; ++i) {
      const uint8_t a = img.rgba[i * 4 + 3];
      sharp += a < 16 || a > 239 ? 1 : 0;
      sum += a;
    }
    const bool whole = sum >= uint64_t(texels) * 250;
    const bool grate = !whole && sharp * 10 >= texels * 9;
    if (whole) {
      for (size_t i = 0; i < texels; ++i) img.rgba[i * 4 + 3] = 255;
    } else if (grate) {
      for (size_t i = 0; i < texels; ++i)
        img.rgba[i * 4 + 3] = img.rgba[i * 4 + 3] >= 128 ? 255 : 0;
    } else {
      out.opacity = std::clamp(float(double(sum) / double(texels) / 255.0), 0.2f, 0.9f);
      for (size_t i = 0; i < texels; ++i) img.rgba[i * 4 + 3] = 255;
    }
  } else {
    for (size_t i = 0; i < texels; ++i) {
      uint8_t& a = img.rgba[i * 4 + 3];
      a = face.kind == FaceKind::cutout && !keeps(face.cut, a) ? 0 : 255;
    }
  }
  assets::Image lit;
  if (!face.glow.empty() && read_whole(pictures, face.glow, &lit)) {
    // The added picture read at each texel's place, its colour added and its brightest part kept.
    out.glow.assign(texels, 0);
    for (int y = 0; y < img.height; ++y) {
      const int from_y = int(int64_t(y) * lit.height / img.height);
      for (int x = 0; x < img.width; ++x) {
        const int from_x = int(int64_t(x) * lit.width / img.width);
        const uint8_t* add = &lit.rgba[(size_t(from_y) * size_t(lit.width) + size_t(from_x)) * 4];
        uint8_t* to = &img.rgba[(size_t(y) * size_t(img.width) + size_t(x)) * 4];
        for (int k = 0; k < 3; ++k) to[k] = uint8_t(std::min(255, int(to[k]) + int(add[k])));
        out.glow[size_t(y) * size_t(img.width) + size_t(x)] = std::max({add[0], add[1], add[2]});
      }
    }
  }
  if (assets::Image over;
      !face.blend.picture.empty() && read_whole(pictures, face.blend.picture, &over)) {
    out.reflection_name = face.blend.picture + " blends";
    for (const std::string& over_it : face.blend_shade) {
      assets::Image shade;
      if (!read_whole(pictures, over_it, &shade)) continue;
      make_even(shade.rgba, 1);
      for (size_t i = 0; i < over.rgba.size(); ++i)
        if (i % 4 != 3) over.rgba[i] = uint8_t((int(over.rgba[i]) * shade.rgba[i % 4] + 127) / 255);
      out.reflection_name += " under " + over_it;
    }
    for (size_t k = 0; k < 2; ++k) {
      out.reflection_run.repeats[k] = face.blend.repeats[k];
      out.reflection_name += " " + std::to_string(face.blend.repeats[k]);
    }
    out.reflection_width = uint32_t(over.width);
    out.reflection_height = uint32_t(over.height);
    out.reflection = std::move(over.rgba);
    out.reflection_blends = true;
  }
  if (!rest.empty() && reflects) {
    assets::Image env;
    if (read_whole(pictures, face.reflection, &env) && env.width > 0 && env.height > 0) {
      out.reflection_name = face.reflection;
      if (const float* times = face.reflection_repeats; times[0] != 1 || times[1] != 1) {
        env = repeated(env, times);
        out.reflection_name += " x" + std::to_string(times[0]) + " x" + std::to_string(times[1]);
      }
      if (const std::array<float, 3> hue = hue_over(rest); hue != std::array<float, 3>{1, 1, 1}) {
        for (size_t i = 0; i < env.rgba.size(); ++i)
          if (i % 4 != 3) env.rgba[i] = uint8_t(std::min(255.0f, float(env.rgba[i]) * hue[i % 4]));
        out.reflection_name += " in";
        for (const float v : hue) out.reflection_name += " " + std::to_string(v);
      }
      out.reflection_width = uint32_t(env.width);
      out.reflection_height = uint32_t(env.height);
      out.reflection = std::move(env.rgba);
      out.reflection_lit = face.reflection_lit;
      out.reflection_runs = face.reflection_runs;
      out.reflection_run = face.run;
      if (!face.reflection_runs && (face.run.slide[0] != 0 || face.run.slide[1] != 0)) {
        out.reflection_name += " slides " + std::to_string(face.run.slide[0]) + " " +
                               std::to_string(face.run.slide[1]);
      }
      if (face.reflection_runs) {
        // faces that move one picture alike share it
        const RunningPicture& r = face.run;
        out.reflection_name += " runs";
        for (float v : {r.repeats[0], r.repeats[1], r.slide[0], r.slide[1], r.sway[0], r.sway[1],
                        r.sway_hz, r.sway_from})
          out.reflection_name += " " + std::to_string(v);
      }
    } else if (!face.shine) {
      rest.clear();
    }
  }
  if (!rest.empty()) {
    out.shine.assign(texels, 0);
    for (size_t i = 0; i < texels; ++i)
      out.shine[i] = uint8_t(
          (int(rest[i * 4]) * 77 + int(rest[i * 4 + 1]) * 150 + int(rest[i * 4 + 2]) * 29 + 128) >>
          8);
  }
  out.rgba_width = uint32_t(img.width);
  out.rgba_height = uint32_t(img.height);
  out.rgba = std::move(img.rgba);
  const size_t dot = face.picture.find_last_of('.');
  const size_t slash = face.picture.find_last_of('/');
  out.base = dot != std::string::npos && (slash == std::string::npos || dot > slash)
                 ? face.picture.substr(0, dot)
                 : face.picture;
  if (face.layers.empty() && face.glow.empty()) out.file = out.base;
  return out;
}

std::vector<MapPicture> material_pictures(const Map& map, const MaterialBook& book,
                                          const FacePictures& pictures) {
  return material_pictures(map, book, pictures, false);
}

std::vector<MapPicture> material_pictures(const Map& map, const MaterialBook& book,
                                          const FacePictures& pictures, bool light_played) {
  return material_pictures(map, book, pictures, light_played, {});
}

namespace {

// What a texture of a 46 map is drawn as: hidden by the map's own mark, nothing (no material,
// or a refused one), or a face.
enum class Pick : uint8_t { marked, none, face };

Pick pick_face(const Map& map, const MaterialBook& book, const Texture& t, const MaterialFiles& has,
               bool light_played, bool fades, MaterialFace* face) {
  // The map's own mark: a face the compiler kept for the game alone (a clip, a hint).
  if (map.family == Family::v46 && (t.flags & kNotDrawn) != 0) return Pick::marked;
  const Material* scripted = book.find(t.name);
  std::optional<Material> plain;
  if (scripted == nullptr) plain = plain_material(t.name, Lit::by_lightmap, true, has);
  const Material* m = scripted != nullptr && !scripted->refused() ? scripted
                      : plain                                     ? &*plain
                                                                  : nullptr;
  if (m == nullptr) return Pick::none;  // refused, or no picture of the name: the scene's check
  *face = material_face(*m, has, fades);
  if (light_played && face->glow_played) face->glow.clear();
  if (light_played && (looked_through(*m) || face->light_under)) face->kind = FaceKind::hidden;
  return Pick::face;
}

// Whether some corner of the faces that wear each texture of a 46 map stores an alpha that is
// not whole.
std::vector<bool> textures_fading(const Map& map) {
  std::vector<bool> out(map.textures.size(), false);
  if (map.vertex_rgba.size() < map.vertices.size() * 4) return out;
  for (const Surface& s : map.surfaces) {
    if (s.texture >= out.size()) continue;
    for (uint32_t i = s.first; i < s.first + s.count && !out[s.texture]; ++i)
      out[s.texture] = map.vertex_rgba[size_t(map.indices[i]) * 4 + 3] < 255;
  }
  return out;
}

// Whether each texture is on a door, a lift or another model of the map's own: the stages played
// over a frame are the still world's alone, so a pane there stays one.
std::vector<bool> textures_on_movers(const Map& map) {
  std::vector<bool> out(map.textures.size(), false);
  for (size_t m = 1; m < map.models.size(); ++m) {
    const Model& model = map.models[m];
    for (uint32_t s = model.first_surface; s < model.first_surface + model.surface_count; ++s)
      if (s < map.surfaces.size() && map.surfaces[s].texture < out.size())
        out[map.surfaces[s].texture] = true;
  }
  return out;
}

// The pictures the faces of `map` will ask for, found by asking as if every picture were there
// (one that is not may make a face ask for others: those are read when asked), each name once.
std::vector<std::string> pictures_asked(const Map& map, const MaterialBook& book, bool light_played,
                                        const std::vector<bool>& fades) {
  std::vector<std::string> names;
  std::map<std::string, bool, std::less<>> seen;
  const auto ask = [&](std::string_view name) {
    if (name.empty() || seen.find(name) != seen.end()) return;
    seen.emplace(std::string(name), true);
    names.emplace_back(name);
  };
  MaterialFiles every;
  every.has_picture = [&ask](std::string_view name) {
    ask(name);
    return true;
  };
  for (size_t i = 0; i < map.textures.size(); ++i) {
    MaterialFace face;
    if (pick_face(map, book, map.textures[i], every, light_played, fades[i], &face) != Pick::face)
      continue;
    ask(face.picture);
    ask(face.blend.picture);
    for (const std::string& name : face.blend_shade) ask(name);
    for (const FaceLayer& layer : face.layers) ask(layer.picture);
    ask(face.glow);
    ask(face.reflection);
  }
  return names;
}

}  // namespace

std::vector<MapPicture> material_pictures(const Map& map, const MaterialBook& book,
                                          const FacePictures& pictures, bool light_played,
                                          const FacePictureBatch& batch) {
  // A picture is asked for once: the plain materials ask whether theirs is there before it is
  // read. With a batch, the pictures the faces will ask for are read first, side by side.
  std::map<std::string, std::optional<assets::Image>, std::less<>> read;
  const std::vector<bool> fades = textures_fading(map);
  if (batch) {
    std::vector<std::string> names = pictures_asked(map, book, light_played, fades);
    std::vector<std::optional<assets::Image>> got = batch(names);
    for (size_t i = 0; i < names.size() && i < got.size(); ++i)
      read.emplace(std::move(names[i]), std::move(got[i]));
  }
  const FacePictures once = [&](std::string_view name, assets::Image* out) {
    auto it = read.find(name);
    if (it == read.end()) {
      assets::Image img;
      std::optional<assets::Image> got;
      if (pictures(name, &img)) got = std::move(img);
      it = read.emplace(std::string(name), std::move(got)).first;
    }
    if (!it->second) return false;
    *out = *it->second;
    return true;
  };
  const std::vector<bool> moving = textures_on_movers(map);
  MaterialFiles has;
  has.has_picture = [&read, &once](std::string_view name) {
    const auto it = read.find(name);
    if (it != read.end()) return it->second.has_value();
    assets::Image unused;
    return once(name, &unused);
  };
  std::vector<MapPicture> out;
  out.reserve(map.textures.size());
  for (size_t i = 0; i < map.textures.size(); ++i) {
    const Texture& t = map.textures[i];
    MaterialFace face;
    const Pick pick = pick_face(map, book, t, has, light_played, fades[i], &face);
    if (pick == Pick::face) {
      out.push_back(face_picture(t.name, face, once));
      MapPicture& made = out.back();
      if (light_played && made.opacity >= 0 && !moving[i]) {
        // Its stages show it by each texel's alpha and its own light: no pane of one opacity.
        made.hidden = made.pane = true;
        made.opacity = -1;
      }
      continue;
    }
    MapPicture entry;
    entry.name = t.name;
    entry.hidden = pick == Pick::marked;
    out.push_back(std::move(entry));
  }
  return out;
}

}  // namespace ge::brush
