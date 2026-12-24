// The classic models as the engine draws them (classic_models.hpp).
//
// ge:summary Classic models, sprites and brush items as the engine's morph meshes and sprites
// ge:keywords classic-models morph_from_alias morph_from_brush sprite_frames_of light_under
// ge:skill render shooter morph
// ge:test tests/shooters_edge_classic_models_test.cpp
#include "shooters_edge/app/classic_models.hpp"
#include "brush/srgb.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>

#include "core/libm/libm.hpp"
#include "core/quat.hpp"
#include "morph/smooth.hpp"

namespace shooters_edge::models {

namespace gr = ge::render;
namespace mo = ge::morph;
namespace br = ge::brush;
namespace lm = ge::core::libm;

namespace {

constexpr double kPi = 3.14159265358979323846;

void colour_of(std::span<const uint8_t> palette, uint8_t index, uint8_t* rgba) {
  const size_t at = size_t(index) * 3;
  for (size_t k = 0; k < 3; k++) rgba[k] = at + k < palette.size() ? palette[at + k] : 0;
  rgba[3] = 255;
}

uint8_t mark_of(uint8_t index) {
  if (index >= kFullbrightFirst) return gr::kMarkGlow;
  if (index >= kShirtRow * 16 && index < kShirtRow * 16 + 16)
    return uint8_t(gr::kMarkTintA | (index - kShirtRow * 16));
  if (index >= kPantsRow * 16 && index < kPantsRow * 16 + 16)
    return uint8_t(gr::kMarkTintB | (index - kPantsRow * 16));
  return gr::kMarkPlain;
}

// A file's point (or direction, `scale` 1) in the engine's frame.
void to_engine_f(const float* p, float* out, double scale) {
  out[0] = float(p[0] * scale);
  out[1] = float(p[2] * scale);
  out[2] = float(p[1] * scale);
}

template <typename Item>
Groups groups_of(const std::vector<Item>& items) {
  Groups g;
  for (uint32_t i = 0; i < items.size(); i++) {
    const int group = items[i].group;
    if (group >= int(g.first.size())) {
      g.first.resize(size_t(group) + 1, i);
      g.count.resize(size_t(group) + 1, 0);
      g.ends.resize(size_t(group) + 1);
      g.first[size_t(group)] = i;
    }
    g.count[size_t(group)]++;
    if (items[i].interval > 0) {
      std::vector<float>& e = g.ends[size_t(group)];
      e.push_back((e.empty() ? 0.0f : e.back()) + items[i].interval);
    }
  }
  return g;
}

void luxel_rgb(const br::Map& map, int32_t l, double u, double v, float out[3]) {
  const br::Lightmap& lmap = map.lightmaps[size_t(l)];
  const double x = std::clamp(u * lmap.width - 0.5, 0.0, double(lmap.width) - 1);
  const double y = std::clamp(v * lmap.height - 0.5, 0.0, double(lmap.height) - 1);
  const auto x0 = uint32_t(x), y0 = uint32_t(y);
  const uint32_t x1 = std::min(x0 + 1, lmap.width - 1), y1 = std::min(y0 + 1, lmap.height - 1);
  const double fx = x - x0, fy = y - y0;
  for (size_t c = 0; c < 3; c++) {
    const auto g = [&](uint32_t a, uint32_t b) {
      const size_t at = lmap.offset + (size_t(b) * lmap.width + a) * 3 + c;
      return at < map.light_rgb.size() ? double(map.light_rgb[at]) : 128.0;
    };
    out[c] = float(((g(x0, y0) * (1 - fx) + g(x1, y0) * fx) * (1 - fy) +
                    (g(x0, y1) * (1 - fx) + g(x1, y1) * fx) * fy) /
                   128.0);
  }
}

}  // namespace

gr::TintRamps palette_ramps(std::span<const uint8_t> palette) {
  gr::TintRamps r;
  r.rgb.resize(size_t(kColourRows) * gr::kTintSteps * 3);
  for (uint32_t i = 0; i < kColourRows * gr::kTintSteps; i++) {
    // The rows from kReversedRow up are stored bright to dark: a step reads them backwards, so a
    // skin's dark folds stay dark in any colour.
    const uint32_t row = i / gr::kTintSteps, step = i % gr::kTintSteps;
    const uint32_t index =
        row < kReversedRow ? i : row * gr::kTintSteps + gr::kTintSteps - 1 - step;
    uint8_t c[4];
    colour_of(palette, uint8_t(index), c);
    for (size_t k = 0; k < 3; k++) r.rgb[size_t(i) * 3 + k] = float(ge::brush::srgb_decode(c[k]));
  }
  return r;
}

gr::MorphModel morph_from_alias(const mo::Model& model, std::span<const uint8_t> palette,
                                int skin) {
  gr::MorphModel out;
  const uint32_t n = model.vertex_count();
  for (const mo::Frame& f : model.frames) {
    std::vector<float> p(size_t(n) * 3), nr(size_t(n) * 3);
    const std::vector<float> normals = mo::frame_normals(model, f);
    for (size_t v = 0; v < n; v++) {
      to_engine_f(&f.positions[v * 3], &p[v * 3], br::kUnitM);
      to_engine_f(&normals[v * 3], &nr[v * 3], 1.0);
    }
    out.positions.push_back(std::move(p));
    out.normals.push_back(std::move(nr));
  }
  // The reflection into the engine's frame turns every front inward; the other winding turns it
  // back out.
  out.indices.reserve(model.indices.size());
  for (size_t t = 0; t + 2 < model.indices.size(); t += 3)
    out.indices.insert(out.indices.end(),
                       {model.indices[t], model.indices[t + 2], model.indices[t + 1]});
  out.uv = model.st;
  if (model.skins.empty()) {
    out.skin.width = out.skin.height = 1;
    out.skin.rgba = {128, 128, 128, 255};
    return out;
  }
  const mo::Skin& s = model.skins[size_t(std::clamp(skin, 0, int(model.skins.size()) - 1))];
  out.skin = skin_of_indices(s.indices, uint32_t(s.width), uint32_t(s.height), palette);
  return out;
}

gr::MorphSkin skin_of_indices(std::span<const uint8_t> indices, uint32_t width, uint32_t height,
                              std::span<const uint8_t> palette) {
  gr::MorphSkin out;
  out.width = width;
  out.height = height;
  out.rgba.resize(indices.size() * 4);
  out.marks.resize(indices.size());
  for (size_t i = 0; i < indices.size(); i++) {
    colour_of(palette, indices[i], &out.rgba[i * 4]);
    out.marks[i] = mark_of(indices[i]);
  }
  return out;
}

void plain_fullbrights(gr::MorphSkin& skin) {
  for (uint8_t& mark : skin.marks)
    if (mark == gr::kMarkGlow) mark = gr::kMarkPlain;
}

bool player_skin(const ge::assets::IndexedImage& picture, std::span<const uint8_t> palette,
                 gr::MorphSkin* out) {
  if (picture.width < 1 || picture.height < 1 || picture.width > kPlayerPictureWidth ||
      picture.height > kPlayerPictureHeight ||
      picture.indices.size() != size_t(picture.width) * size_t(picture.height))
    return false;
  // The picture at the top left of a field of index 0, and the field's top left cut out.
  std::vector<uint8_t> cut(size_t(kPlayerSkinWidth) * kPlayerSkinHeight, 0);
  const int w = std::min(picture.width, kPlayerSkinWidth);
  const int h = std::min(picture.height, kPlayerSkinHeight);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      cut[size_t(y) * kPlayerSkinWidth + size_t(x)] =
          picture.indices[size_t(y) * size_t(picture.width) + size_t(x)];
  *out = skin_of_indices(cut, kPlayerSkinWidth, kPlayerSkinHeight, palette);
  return true;
}

std::string skin_key(std::string_view name) {
  const size_t dot = name.rfind('.');
  const size_t slash = name.rfind('/');
  if (dot != std::string_view::npos && (slash == std::string_view::npos || dot > slash))
    name = name.substr(0, dot);
  if (name.empty() || name[0] == '.' || name.find("..") != std::string_view::npos) return {};
  std::string key(name.substr(0, kSkinNameChars));
  for (char& c : key) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return key;
}

uint32_t choose_skin(const SkinChoice& choice, std::string_view skin,
                     const std::unordered_map<std::string, uint32_t>& read) {
  if (choice.noskins == 1) return gr::kOwnSkin;
  const std::string own = skin_key(choice.all.empty() ? skin : std::string_view(choice.all));
  const auto found = read.find(own);
  if (!own.empty() && found != read.end()) return found->second;
  const auto base = read.find(skin_key(choice.base));
  return base != read.end() ? base->second : gr::kOwnSkin;
}

Side side_of(bool teamplay, std::string_view mine, std::string_view theirs) {
  return teamplay && !mine.empty() && mine == theirs ? Side::team : Side::enemy;
}

std::string_view forced_skin(const SkinChoice& choice, Side side, std::string_view own) {
  if (!choice.all.empty() || side == Side::none) return own;  // choose_skin puts allskins on
  const std::string& forced = side == Side::team ? choice.team : choice.enemy;
  return forced.empty() ? own : std::string_view(forced);
}

void forced_colours(const SkinChoice& choice, Side side, uint32_t* top, uint32_t* bottom) {
  if (side == Side::none) return;
  const int t = side == Side::team ? choice.team_top : choice.enemy_top;
  const int b = side == Side::team ? choice.team_bottom : choice.enemy_bottom;
  if (t >= 0) *top = uint32_t(std::min(t, int(kColourRows) - 1));
  if (b >= 0) *bottom = uint32_t(std::min(b, int(kColourRows) - 1));
}

Look choose_look(const SkinChoice& choice, std::string_view look,
                 const std::unordered_map<std::string, uint32_t>& figures,
                 const std::unordered_map<std::string, uint32_t>& skins) {
  const auto lower = [](std::string_view v) {
    std::string out(v);
    for (char& c : out) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
    return out;
  };
  std::string folder, skin;
  if (choice.noskins != 1 && choice.stock != 1 && !look.empty()) {
    size_t cut = look.find('/');
    if (cut == std::string_view::npos) cut = look.find('\\');
    if (cut != std::string_view::npos) {
      folder = lower(look.substr(0, cut));
      skin = lower(look.substr(cut + 1));
    } else {
      skin = lower(look.substr(1));
    }
  } else {
    folder = std::string(kDefaultFigure);
    skin = std::string(kDefaultSkin);
  }
  if (choice.stock == 2) {  // the stock figure of the player's sex
    const bool female = folder == "female" || folder == "crackhor";
    folder = std::string(female ? kFemaleFigure : kDefaultFigure);
    skin = std::string(female ? kFemaleSkin : kDefaultSkin);
  }
  if (folder.empty() || folder.find("..") != std::string::npos || !figures.contains(folder))
    folder = std::string(kDefaultFigure);
  Look out;
  const auto skin_in = [&skins](const std::string& f, const std::string& k) {
    if (k.empty() || k.find("..") != std::string::npos || k.find('/') != std::string::npos)
      return gr::kOwnSkin;
    const auto found = skins.find(f + "/" + k);
    return found == skins.end() ? gr::kOwnSkin : found->second;
  };
  out.skin = skin_in(folder, skin);
  if (out.skin == gr::kOwnSkin && folder != kDefaultFigure) {
    const uint32_t other = skin_in(std::string(kDefaultFigure), skin);
    if (other != gr::kOwnSkin) {
      folder = std::string(kDefaultFigure);
      out.skin = other;
    }
  }
  if (out.skin == gr::kOwnSkin) out.skin = skin_in(folder, std::string(kDefaultSkin));
  out.folder = figures.contains(folder) ? folder : std::string{};
  return out;
}

Look choose_figure(const SkinChoice& choice, std::string_view model, std::string_view skin,
                   const std::unordered_map<std::string, uint32_t>& figures,
                   const std::unordered_map<std::string, uint32_t>& skins,
                   const std::unordered_map<std::string, uint32_t>& first_skins) {
  Look out;
  if (choice.noskins == 1 || model.empty()) return out;
  std::string folder(model);
  for (char& c : folder) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  if (folder.find("..") != std::string::npos || folder.find('/') != std::string::npos ||
      folder.find('\\') != std::string::npos || !figures.contains(folder))
    return out;
  out.folder = folder;
  const std::string key = skin_key(choice.all.empty() ? skin : std::string_view(choice.all));
  if (!key.empty() && key.find('/') == std::string::npos) {
    const auto found = skins.find(folder + "/" + key);
    if (found != skins.end()) {
      out.skin = found->second;
      return out;
    }
  }
  const auto first = first_skins.find(folder);
  if (first != first_skins.end()) out.skin = first->second;
  return out;
}

namespace {

// A face's own light, in the lightmap's units (1: as painted): the mean of its first style's
// luxels; a face the map stores no light for is drawn at full light (255).
double face_light(const br::Map& item, const br::Surface& surf) {
  constexpr double kFull = 255.0 / 128;
  if (surf.lightmap < 0 || size_t(surf.lightmap) >= item.lightmaps.size()) return kFull;
  const br::Lightmap& l = item.lightmaps[size_t(surf.lightmap)];
  const size_t n = size_t(l.width) * l.height * 3;
  if (n == 0 || l.offset + n > item.light_rgb.size()) return kFull;
  double sum = 0;
  for (size_t i = 0; i < n; i++) sum += item.light_rgb[l.offset + i];
  return sum / double(n) / 128;
}

gr::MorphModel brush_morph(const br::Map& item, std::span<const uint8_t> palette, bool lit,
                           double* most);

}  // namespace

gr::MorphModel morph_from_brush(const br::Map& item, std::span<const uint8_t> palette) {
  return brush_morph(item, palette, false, nullptr);
}

gr::MorphModel morph_from_brush_lit(const br::Map& item, std::span<const uint8_t> palette,
                                    double* most) {
  return brush_morph(item, palette, true, most);
}

namespace {

constexpr uint32_t kSkinWidth = 512;  // an item box's skin across, texels
// The texels between two faces' rects, half of them round the sheet (a material's sampler comes
// round to its far side). An enhanced skin fills them with each face's edge
// (enhanced_brush_skin): a material is read through smaller levels, so with less room a face's
// edge takes the colour and the slope of the next one, a bright line where a lamp catches it.
constexpr uint32_t kSkinGap = 4;

// One textured face's rect of the skin: its first texel in its texture (s0, t0), its size and where
// it lies.
struct Piece {
  uint32_t surface = 0;
  int32_t s0 = 0, t0 = 0;
  uint32_t w = 0, h = 0, x = 0, y = 0;
};

// Each textured face's tiles as one rect, shelf-packed into a skin kSkinWidth wide and `height`
// tall.
std::vector<Piece> lay_pieces(const br::Map& item, uint32_t* height) {
  std::vector<Piece> pieces;
  if (item.models.empty()) return pieces;
  const br::Model& world = item.models[0];
  constexpr uint32_t kMostSide = 256;
  constexpr uint32_t kRim = kSkinGap / 2;
  uint32_t shelf_x = kRim, shelf_y = kRim, shelf_h = 0;
  for (uint32_t s = world.first_surface; s < world.first_surface + world.surface_count; s++) {
    if (s >= item.surfaces.size()) break;
    const br::Surface& surf = item.surfaces[s];
    if (surf.texture >= item.textures.size() || surf.count < 3) continue;
    const br::Texture& tex = item.textures[surf.texture];
    if (tex.indexed.empty() || tex.width == 0 || tex.height == 0) continue;
    double lo[2] = {1e30, 1e30}, hi[2] = {-1e30, -1e30};
    for (uint32_t i = surf.first; i < surf.first + surf.count; i++) {
      const br::Vertex& v = item.vertices[item.indices[i]];
      for (int k = 0; k < 2; k++) {
        const double st =
            item.st_texels ? v.st[k] : v.st[k] * double(k == 0 ? tex.width : tex.height);
        lo[k] = std::min(lo[k], st);
        hi[k] = std::max(hi[k], st);
      }
    }
    Piece p;
    p.surface = s;
    p.s0 = int32_t(std::floor(lo[0]));
    p.t0 = int32_t(std::floor(lo[1]));
    p.w = std::clamp(uint32_t(std::ceil(hi[0]) - p.s0), 1u, kMostSide);
    p.h = std::clamp(uint32_t(std::ceil(hi[1]) - p.t0), 1u, kMostSide);
    if (shelf_x + p.w + kRim > kSkinWidth) {
      shelf_y += shelf_h + kSkinGap;
      shelf_x = kRim;
      shelf_h = 0;
    }
    p.x = shelf_x;
    p.y = shelf_y;
    shelf_x += p.w + kSkinGap;
    shelf_h = std::max(shelf_h, p.h);
    pieces.push_back(p);
  }
  *height = shelf_y + shelf_h + kRim;
  return pieces;
}

gr::MorphModel brush_morph(const br::Map& item, std::span<const uint8_t> palette, bool lit,
                           double* most) {
  gr::MorphModel out;
  if (most != nullptr) *most = 1;
  std::vector<float> pos, nrm;
  if (item.models.empty()) return out;
  uint32_t skin_h = 0;
  const std::vector<Piece> pieces = lay_pieces(item, &skin_h);
  if (pieces.empty()) return out;
  // The brightest face's light: every face's texels drawn under it by their own.
  double top = 0;
  if (lit) {
    for (const Piece& p : pieces) top = std::max(top, face_light(item, item.surfaces[p.surface]));
    if (most != nullptr) *most = top;
  }
  out.skin.width = kSkinWidth;
  out.skin.height = skin_h;
  out.skin.rgba.assign(size_t(kSkinWidth) * skin_h * 4, 0);
  out.skin.marks.assign(size_t(kSkinWidth) * skin_h, gr::kMarkPlain);
  for (const Piece& p : pieces) {
    const br::Surface& surf = item.surfaces[p.surface];
    const br::Texture& tex = item.textures[surf.texture];
    // The face's light under the brightest's, as a texel's linear colour is darkened by it.
    const double dim = !lit || top <= 0 ? 1.0 : lm::pow(face_light(item, surf) / top, 2.2);
    for (uint32_t j = 0; j < p.h; j++) {
      for (uint32_t i = 0; i < p.w; i++) {
        const int32_t sx =
            ((p.s0 + int32_t(i)) % int32_t(tex.width) + int32_t(tex.width)) % int32_t(tex.width);
        const int32_t ty =
            ((p.t0 + int32_t(j)) % int32_t(tex.height) + int32_t(tex.height)) % int32_t(tex.height);
        const uint8_t index = tex.indexed[size_t(ty) * tex.width + size_t(sx)];
        const size_t at = size_t(p.y + j) * kSkinWidth + p.x + i;
        colour_of(palette, index, &out.skin.rgba[at * 4]);
        out.skin.marks[at] = index >= kFullbrightFirst ? gr::kMarkGlow : gr::kMarkPlain;
        if (dim < 1 && index < kFullbrightFirst)  // a glowing texel keeps its light
          for (size_t c = 0; c < 3; c++) {
            uint8_t& v = out.skin.rgba[at * 4 + c];
            const double e = ge::brush::srgb_encode(ge::brush::srgb_decode(v) * dim);
            v = uint8_t(std::clamp(e * 255 + 0.5, 0.0, 255.0));
          }
      }
    }
    for (uint32_t t = surf.first; t + 2 < surf.first + surf.count; t += 3) {
      const uint32_t corners[3] = {item.indices[t], item.indices[t + 2], item.indices[t + 1]};
      for (uint32_t c : corners) {
        const br::Vertex& v = item.vertices[c];
        float e[3], en[3];
        to_engine_f(v.pos, e, br::kUnitM);
        to_engine_f(v.nrm, en, 1.0);
        pos.insert(pos.end(), e, e + 3);
        nrm.insert(nrm.end(), en, en + 3);
        double st[2];
        for (int k = 0; k < 2; k++)
          st[k] = item.st_texels ? v.st[k] : v.st[k] * double(k == 0 ? tex.width : tex.height);
        out.uv.push_back(float((st[0] - p.s0 + p.x) / kSkinWidth));
        out.uv.push_back(float((st[1] - p.t0 + p.y) / skin_h));
        out.indices.push_back(uint32_t(out.indices.size()));
      }
    }
  }
  out.positions.push_back(std::move(pos));
  out.normals.push_back(std::move(nrm));
  return out;
}

}  // namespace

BrushSkin brush_skin(const br::Map& item) {
  BrushSkin out;
  uint32_t height = 0;
  for (const Piece& p : lay_pieces(item, &height)) {
    const br::Texture& tex = item.textures[item.surfaces[p.surface].texture];
    out.faces.push_back({tex.name, tex.width, tex.height, p.s0, p.t0, p.w, p.h, p.x, p.y});
  }
  if (!out.faces.empty()) out.width = kSkinWidth, out.height = height;
  return out;
}

bool enhanced_brush_skin(const BrushSkin& skin, const EnhancedTexture& read, BrushSkinMaps* out) {
  struct Got {
    uint32_t scale = 0;
    std::vector<uint8_t> colour, relief;
  };
  std::map<std::string, Got> got;
  uint32_t k = 0;
  bool relief = true;
  for (const BrushSkin::Face& f : skin.faces) {
    const auto [at, fresh] = got.try_emplace(f.texture);
    Got& g = at->second;
    if (fresh) {
      const size_t own = size_t(f.texture_w) * f.texture_h * 4;
      if (own == 0 || !read(f.texture, f.texture_w, f.texture_h, &g.colour, &g.relief))
        return false;
      while (size_t(g.scale + 1) * (g.scale + 1) * own <= g.colour.size()) g.scale++;
      if (g.scale == 0 || g.colour.size() != own * g.scale * g.scale) return false;
      relief = relief && g.relief.size() == g.colour.size();
    }
    k = std::max(k, g.scale);
  }
  if (k < 2) return false;
  const int w = int(skin.width * k), h = int(skin.height * k);
  const auto blank = [&](ge::assets::Image& img, std::array<uint8_t, 4> texel) {
    img.width = w;
    img.height = h;
    img.rgba.resize(size_t(w) * size_t(h) * 4);
    for (size_t i = 0; i < img.rgba.size(); i += 4) std::copy_n(texel.data(), 4, &img.rgba[i]);
  };
  *out = {};
  blank(out->colour, {0, 0, 0, 0});
  if (relief) {
    blank(out->normal, {128, 128, 255, 255});
    blank(out->surface, {255, 200, 0, 255});
  }
  // The gap between two rects is each one's own edge held, half and half, so neither reads the
  // other's colour at its edge. Held from half a pack's texel in: an enhanced texture's outermost
  // texels lean over to its far side, for a wall that repeats it, and a box ends there.
  const auto held = [k](int at, int n) {
    const int in = int(k / 2);
    return std::clamp(at, in, std::max(in, n - 1 - in));
  };
  const int pad = int(k * kSkinGap / 2);
  for (const BrushSkin::Face& f : skin.faces) {
    const Got& g = got.at(f.texture);
    const int tw = int(f.texture_w * g.scale), th = int(f.texture_h * g.scale);
    const auto wrapped = [](int v, int n) { return ((v % n) + n) % n; };
    const int x0 = int(f.x * k), y0 = int(f.y * k);
    for (int y = std::max(y0 - pad, 0); y < std::min(y0 + int(f.h * k) + pad, h); y++) {
      const int ty =
          wrapped((f.t0 * int(k) + held(y - y0, int(f.h * k))) * int(g.scale) / int(k), th);
      for (int x = std::max(x0 - pad, 0); x < std::min(x0 + int(f.w * k) + pad, w); x++) {
        const int tx =
            wrapped((f.s0 * int(k) + held(x - x0, int(f.w * k))) * int(g.scale) / int(k), tw);
        const size_t from = (size_t(ty) * size_t(tw) + size_t(tx)) * 4;
        const size_t to = (size_t(y) * size_t(w) + size_t(x)) * 4;
        std::copy_n(&g.colour[from], 4, &out->colour.rgba[to]);
        if (!relief) continue;
        const uint8_t* in = &g.relief[from];  // the normal's x and y, the height, the roughness
        const double nx = in[0] / 127.5 - 1, ny = in[1] / 127.5 - 1;
        out->normal.rgba[to] = in[0];
        out->normal.rgba[to + 1] = in[1];
        out->normal.rgba[to + 2] =
            uint8_t(std::lround(127.5 + 127.5 * std::sqrt(std::max(0.0, 1 - nx * nx - ny * ny))));
        out->surface.rgba[to + 1] = in[3];
      }
    }
  }
  return true;
}

std::vector<gr::SpriteFrame> sprite_frames_of(const mo::Sprite& sprite,
                                              std::span<const uint8_t> palette) {
  std::vector<gr::SpriteFrame> out;
  for (const mo::SpriteFrame& f : sprite.frames) {
    gr::SpriteFrame g;
    g.width = uint32_t(std::max(f.width, 1));
    g.height = uint32_t(std::max(f.height, 1));
    g.rgba.assign(size_t(g.width) * g.height * 4, 0);
    for (size_t i = 0; i < f.indices.size() && i < size_t(g.width) * g.height; i++) {
      if (f.indices[i] == 255) continue;  // clear
      colour_of(palette, f.indices[i], &g.rgba[i * 4]);
    }
    // The file's origin is the picture's top left against the sprite's place, units right and up.
    g.origin[0] = float(-f.origin_x);
    g.origin[1] = float(f.origin_y);
    out.push_back(std::move(g));
  }
  return out;
}

gr::SpriteFacing facing_of(mo::Facing facing) {
  switch (facing) {
    case mo::Facing::upright:
      return gr::SpriteFacing::upright;
    case mo::Facing::facing:
      return gr::SpriteFacing::parallel_upright;
    case mo::Facing::parallel:
      return gr::SpriteFacing::parallel;
    case mo::Facing::oriented:
      return gr::SpriteFacing::oriented;
    case mo::Facing::parallel_oriented:
      return gr::SpriteFacing::parallel_oriented;
  }
  return gr::SpriteFacing::parallel;
}

Groups frame_groups(const mo::Model& model) { return groups_of(model.frames); }
Groups skin_groups(const mo::Model& model) { return groups_of(model.skins); }
Groups sprite_groups(const mo::Sprite& sprite) { return groups_of(sprite.frames); }

uint32_t frame_in(const Groups& g, int group, double t) {
  if (g.first.empty()) return 0;
  if (group < 0 || group >= int(g.first.size())) group = 0;
  const auto k = size_t(group);
  const std::vector<float>& ends = g.ends[k];
  if (g.count[k] <= 1 || ends.size() != g.count[k] || ends.back() <= 0) return g.first[k];
  const double at = t - std::floor(t / ends.back()) * ends.back();
  for (uint32_t i = 0; i < ends.size(); i++) {
    if (at < ends[i]) return g.first[k] + i;
  }
  return g.first[k] + g.count[k] - 1;
}

void frames_between(const Groups& g, int group, double t, uint32_t& a, uint32_t& b, float& f) {
  a = b = frame_in(g, group, t);
  f = 0;
  if (g.first.empty()) return;
  if (group < 0 || group >= int(g.first.size())) group = 0;
  const auto k = size_t(group);
  const std::vector<float>& ends = g.ends[k];
  if (g.count[k] <= 1 || ends.size() != g.count[k] || ends.back() <= 0) return;
  const double at = t - std::floor(t / ends.back()) * ends.back();
  const uint32_t i = a - g.first[k];
  const double start = i == 0 ? 0.0 : double(ends[i - 1]);
  const double span = double(ends[i]) - start;
  b = g.first[k] + (i + 1) % g.count[k];
  f = span > 0 ? float(std::clamp((at - start) / span, 0.0, 1.0)) : 0.0f;
}

void rotation_of(const float angles[3], bool alias, float out[4]) {
  // The file turns yaw counter-clockwise from +x toward +y seen from above, which the engine's
  // frame (the file's y is its z) sees as a turn the other way about its up; pitch and roll
  // likewise reverse.
  namespace gc = ge::core;
  const double deg = kPi / 180;
  const double pitch = alias ? -angles[0] : angles[0];
  const gc::Quat about_up = gc::from_axis_angle(0, 1, 0, -angles[1] * deg);
  const gc::Quat about_side = gc::from_axis_angle(0, 0, 1, -pitch * deg);
  const gc::Quat about_ahead = gc::from_axis_angle(1, 0, 0, -angles[2] * deg);
  const gc::Quat turn = gc::multiply(gc::multiply(about_up, about_side), about_ahead);
  out[0] = float(turn.x);
  out[1] = float(turn.y);
  out[2] = float(turn.z);
  out[3] = float(turn.w);
}

LightProbe make_probe(const br::Map& map) {
  LightProbe p;
  if (map.models.empty()) return p;
  const br::Model& world = map.models[0];
  p.x0 = int32_t(std::floor(world.mins[0] / p.cell)) - 1;
  p.y0 = int32_t(std::floor(world.mins[1] / p.cell)) - 1;
  p.nx = std::max(1, int32_t(std::ceil(world.maxs[0] / p.cell)) + 1 - p.x0);
  p.ny = std::max(1, int32_t(std::ceil(world.maxs[1] / p.cell)) + 1 - p.y0);
  std::vector<std::vector<uint32_t>> cells(size_t(p.nx) * size_t(p.ny));
  std::vector<int32_t> surface_of;
  for (uint32_t s = world.first_surface; s < world.first_surface + world.surface_count; s++) {
    if (s >= map.surfaces.size()) break;
    const br::Surface& surf = map.surfaces[s];
    if (surf.lightmap < 0 || surf.kind != br::SurfaceKind::planar) continue;
    if (const float a = surf.alpha; a >= 0 && a < 1) continue;  // a window
    for (uint32_t t = surf.first; t + 2 < surf.first + surf.count; t += 3) {
      const float* a = map.vertices[map.indices[t]].pos;
      const float* b = map.vertices[map.indices[t + 1]].pos;
      const float* c = map.vertices[map.indices[t + 2]].pos;
      const double ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
      const double vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
      const double nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
      const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
      if (len <= 0 || std::abs(nz) / len < 0.2) continue;  // a wall
      const double lo[2] = {std::min({a[0], b[0], c[0]}), std::min({a[1], b[1], c[1]})};
      const double hi[2] = {std::max({a[0], b[0], c[0]}), std::max({a[1], b[1], c[1]})};
      const int32_t cx0 = std::clamp(int32_t(std::floor(lo[0] / p.cell)) - p.x0, 0, p.nx - 1);
      const int32_t cx1 = std::clamp(int32_t(std::floor(hi[0] / p.cell)) - p.x0, 0, p.nx - 1);
      const int32_t cy0 = std::clamp(int32_t(std::floor(lo[1] / p.cell)) - p.y0, 0, p.ny - 1);
      const int32_t cy1 = std::clamp(int32_t(std::floor(hi[1] / p.cell)) - p.y0, 0, p.ny - 1);
      const auto id = uint32_t(surface_of.size());
      surface_of.push_back(int32_t(t));
      p.lightmap.push_back(surf.lightmap);
      for (int32_t y = cy0; y <= cy1; y++)
        for (int32_t x = cx0; x <= cx1; x++)
          cells[size_t(y) * size_t(p.nx) + size_t(x)].push_back(id);
    }
  }
  p.start.reserve(cells.size() + 1);
  for (const auto& c : cells) {
    p.start.push_back(uint32_t(p.tris.size()));
    for (uint32_t id : c) p.tris.push_back(id);
  }
  p.start.push_back(uint32_t(p.tris.size()));
  // `tris` holds triangle ids; turn each into its first index, keeping the lightmap per id.
  std::vector<int32_t> lmap(p.tris.size());
  for (size_t i = 0; i < p.tris.size(); i++) {
    lmap[i] = p.lightmap[p.tris[i]];
    p.tris[i] = uint32_t(surface_of[p.tris[i]]);
  }
  p.lightmap = std::move(lmap);
  return p;
}

bool light_under(const LightProbe& probe, const br::Map& map, const float at[3], float rgb[3],
                 float depth, FloorUnder* floor) {
  rgb[0] = rgb[1] = rgb[2] = 1;
  if (probe.start.empty()) return false;
  const int32_t cx = int32_t(std::floor(at[0] / probe.cell)) - probe.x0;
  const int32_t cy = int32_t(std::floor(at[1] / probe.cell)) - probe.y0;
  if (cx < 0 || cy < 0 || cx >= probe.nx || cy >= probe.ny) return false;
  const size_t cell = size_t(cy) * size_t(probe.nx) + size_t(cx);
  double best = double(at[2]) - depth;
  bool hit = false;
  for (uint32_t i = probe.start[cell]; i < probe.start[cell + 1]; i++) {
    const uint32_t t = probe.tris[i];
    const br::Vertex& a = map.vertices[map.indices[t]];
    const br::Vertex& b = map.vertices[map.indices[t + 1]];
    const br::Vertex& c = map.vertices[map.indices[t + 2]];
    const double d = (double(b.pos[1]) - c.pos[1]) * (double(a.pos[0]) - c.pos[0]) +
                     (double(c.pos[0]) - b.pos[0]) * (double(a.pos[1]) - c.pos[1]);
    if (std::abs(d) < 1e-9) continue;
    const double w0 = ((double(b.pos[1]) - c.pos[1]) * (double(at[0]) - c.pos[0]) +
                       (double(c.pos[0]) - b.pos[0]) * (double(at[1]) - c.pos[1])) /
                      d;
    const double w1 = ((double(c.pos[1]) - a.pos[1]) * (double(at[0]) - c.pos[0]) +
                       (double(a.pos[0]) - c.pos[0]) * (double(at[1]) - c.pos[1])) /
                      d;
    const double w2 = 1 - w0 - w1;
    if (w0 < 0 || w1 < 0 || w2 < 0) continue;
    const double z = w0 * a.pos[2] + w1 * b.pos[2] + w2 * c.pos[2];
    if (z > at[2] + 1 || z <= best) continue;
    best = z;
    hit = true;
    if (floor != nullptr) {  // the face's upward share: its normal's z
      const double e1[3] = {double(b.pos[0]) - a.pos[0], double(b.pos[1]) - a.pos[1],
                            double(b.pos[2]) - a.pos[2]};
      const double e2[3] = {double(c.pos[0]) - a.pos[0], double(c.pos[1]) - a.pos[1],
                            double(c.pos[2]) - a.pos[2]};
      const double n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                           e1[0] * e2[1] - e1[1] * e2[0]};
      const double len = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
      floor->z = float(z);
      floor->up = len > 0 ? float(std::abs(n[2]) / len) : 1.0f;
    }
    luxel_rgb(map, probe.lightmap[i], w0 * a.lm[0] + w1 * b.lm[0] + w2 * c.lm[0],
              w0 * a.lm[1] + w1 * b.lm[1] + w2 * c.lm[1], rgb);
  }
  return hit;
}

float glow_colour(const gr::MorphSkin& skin, float rgb[3]) {
  rgb[0] = rgb[1] = rgb[2] = 0;
  const size_t n = size_t(skin.width) * skin.height;
  if (skin.marks.size() < n || skin.rgba.size() < n * 4 || n == 0) return 0;
  double sum[3] = {0, 0, 0};
  size_t glowing = 0;
  for (size_t i = 0; i < n; i++) {
    if (skin.marks[i] != gr::kMarkGlow) continue;
    for (size_t c = 0; c < 3; c++) sum[c] += float(ge::brush::srgb_decode(skin.rgba[i * 4 + c]));
    glowing++;
  }
  const double top = std::max({sum[0], sum[1], sum[2]});
  if (glowing == 0 || top <= 0) return 0;
  for (size_t c = 0; c < 3; c++) rgb[c] = float(sum[c] / top);
  return float(double(glowing) / double(n));
}

}  // namespace shooters_edge::models
