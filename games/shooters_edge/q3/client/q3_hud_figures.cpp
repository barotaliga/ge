// ge:summary Quake III Arena's HUD figures: the mesh, painted stages, the eye's view, the cache
// ge:keywords q3 hud figure q3_hud_figure q3_figure_mesh q3_figure_view turned-model cpu-raster
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_figures_test.cpp
#include "shooters_edge/q3/client/q3_hud_figures.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <utility>

#include "shooter/vec.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/q3_figure_files.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"

namespace shooters_edge::client {

namespace {

namespace sh = ge::shooter;
namespace content = ge::classic::content;

constexpr std::string_view kPlayers = "models/players/";
constexpr float kHeadFills = 0.7F, kOtherFills = 0.5F;
constexpr float kBright = 1.7F;  // the drawer's light is behind the figure: its front lifted
constexpr float kFar = 1.0e6F;   // where a point behind the eye is put

bool is_head(std::string_view model) {
  return model.starts_with(kPlayers) && model.ends_with("/head.md3");
}

// The skin file beside a head for the skin its flat picture names; "" for anything else.
std::string head_skin_file(std::string_view model, std::string_view flat) {
  const size_t icon = flat.rfind("/icon_");
  if (!is_head(model) || icon == std::string_view::npos) return {};
  std::string name(model.substr(0, model.size() - std::string_view("head.md3").size()));
  name += "head_";
  name += flat.substr(icon + 6);
  name += ".skin";
  return name;
}

// One side of a blend for a channel: the factor the script names, from the colour laid (`src`)
// and the colour under it (`dst`), 0..1 each.
float factor(ge::brush::Factor f, const float* src, const float* dst, int channel) {
  using F = ge::brush::Factor;
  switch (f) {
    case F::zero:
      return 0;
    case F::dst_colour:
      return dst[channel];
    case F::one_minus_dst_colour:
      return 1 - dst[channel];
    case F::src_colour:
      return src[channel];
    case F::one_minus_src_colour:
      return 1 - src[channel];
    case F::src_alpha:
      return src[3];
    case F::one_minus_src_alpha:
      return 1 - src[3];
    case F::dst_alpha:
      return dst[3];
    case F::one_minus_dst_alpha:
      return 1 - dst[3];
    case F::unset:
    case F::one:
    case F::src_alpha_saturate:
      break;
  }
  return 1;
}

// The stages of a material that have a picture file the packs hold.
struct Laid {
  const ge::brush::Stage* stage;
  const ge::ui::Image* image;
  bool mirrored;  // laid by what the surface mirrors, not by its own coordinates
};

}  // namespace

ge::ui::Image q3_paint_material(const ge::brush::Material& m, const Q3FigurePicture& picture) {
  std::vector<Laid> laid;
  const ge::ui::Image* canvas = nullptr;  // the first picture laid by the surface's coordinates
  for (const ge::brush::Stage& stage : m.stages) {
    const ge::brush::Layer& layer = stage.layers[0];
    if (!stage.active) break;
    if (layer.frames.empty() || layer.lightmap ||
        layer.frames[0].kind != ge::brush::PictureKind::file) {
      continue;
    }
    const ge::ui::Image* image = picture(layer.frames[0].name);
    if (image == nullptr || image->empty()) continue;
    const bool mirrored = layer.coords == ge::brush::CoordsFrom::environment;
    if (!mirrored && canvas == nullptr) canvas = image;
    laid.push_back({&stage, image, mirrored});
  }
  ge::ui::Image out;
  if (laid.empty()) return out;
  if (canvas == nullptr) return *laid[0].image;  // mirrors only: the first as it is
  out.width = canvas->width, out.height = canvas->height;
  out.rgba.assign(canvas->rgba.size(), 0);
  // A mirrored picture stands as its mean colour: what a small figure shows of it.
  std::vector<std::array<float, 4>> mean(laid.size(), {0, 0, 0, 1});
  for (size_t s = 0; s < laid.size(); ++s) {
    if (!laid[s].mirrored) continue;
    double sum[3] = {0, 0, 0};
    const std::vector<uint8_t>& px = laid[s].image->rgba;
    for (size_t i = 0; i + 3 < px.size(); i += 4)
      for (size_t c = 0; c < 3; ++c) sum[c] += px[i + c];
    const double count = std::max(1.0, static_cast<double>(px.size()) / 4.0) * 255.0;
    for (size_t c = 0; c < 3; ++c) mean[s][c] = static_cast<float>(sum[c] / count);
  }
  const bool cut = laid[0].stage->alpha_test != ge::brush::AlphaTest::none && !laid[0].mirrored;
  for (int y = 0; y < out.height; ++y) {
    for (int x = 0; x < out.width; ++x) {
      float dst[4] = {0, 0, 0, 1};
      for (size_t s = 0; s < laid.size(); ++s) {
        float src[4] = {mean[s][0], mean[s][1], mean[s][2], 1};
        if (!laid[s].mirrored) {
          const ge::ui::Image& from = *laid[s].image;
          const size_t at = (static_cast<size_t>(y * from.height / out.height) * from.width +
                             static_cast<size_t>(x * from.width / out.width)) *
                            4;
          for (size_t c = 0; c < 4; ++c) src[c] = static_cast<float>(from.rgba[at + c]) / 255.0F;
        }
        const ge::brush::Stage& stage = *laid[s].stage;
        const bool plain = !stage.blended() || s == 0;
        float mixed[4];
        for (int c = 0; c < 4; ++c) {
          mixed[c] = plain ? src[c]
                           : src[c] * factor(stage.src, src, dst, c) +
                                 dst[c] * factor(stage.dst, src, dst, c);
        }
        for (int c = 0; c < 4; ++c) dst[c] = std::clamp(mixed[c], 0.0F, 1.0F);
      }
      uint8_t* to = &out.rgba[(static_cast<size_t>(y) * out.width + static_cast<size_t>(x)) * 4];
      for (int c = 0; c < 3; ++c) to[c] = static_cast<uint8_t>(std::lround(dst[c] * 255.0F));
      to[3] = cut ? static_cast<uint8_t>(std::lround(dst[3] * 255.0F)) : 255;
    }
  }
  return out;
}

namespace {

// The picture a material of the packs is drawn with on a figure: its script's stages painted
// into one (kept in `figures`), else the picture file of its name.
const ge::ui::Image* material_picture(Q3HudFigures& figures, Q3HudArt& art,
                                      std::string_view material) {
  if (material.empty()) return nullptr;
  const auto file = [&](std::string_view name) -> const ge::ui::Image* {
    // The file itself, never the script of the same name: a stage names a picture.
    const std::string key = "file:" + std::string(name);
    auto it = art.pictures.find(key);
    if (it == art.pictures.end()) {
      Q3HudPicture read;
      if (auto opened = content::open_picture(*art.files, name)) {
        // The enhanced skin in its place (q3_hud_draw.hpp's `cache`): a figure's uvs are shares
        // of its picture, so a finer one wraps it the same.
        ge::assets::Image big;
        if (!art.cache.empty() &&
            ge::classic::cached_skin(art.cache, name, opened->width, opened->height, &big) > 0)
          *opened = std::move(big);
        read.image.width = opened->width, read.image.height = opened->height;
        read.image.rgba = std::move(opened->rgba);
      }
      it = art.pictures.emplace(key, std::move(read)).first;
    }
    return it->second.image.empty() ? nullptr : &it->second.image;
  };
  const ge::brush::Material* m = art.materials != nullptr ? art.materials->find(material) : nullptr;
  if (m == nullptr || m->file.empty() || !m->fault.empty()) return file(material);
  // A glow (every stage added to what is under it) only lights what is behind it: the drawer
  // has no blending, so it is left out rather than drawn as a solid sheet.
  const bool glow = !m->stages.empty() &&
                    std::all_of(m->stages.begin(), m->stages.end(), [](const ge::brush::Stage& st) {
                      return st.src == ge::brush::Factor::one && st.dst == ge::brush::Factor::one;
                    });
  if (glow) return nullptr;
  auto it = figures.painted.find(material);
  if (it == figures.painted.end())
    it = figures.painted.emplace(std::string(material), q3_paint_material(*m, file)).first;
  return it->second.empty() ? nullptr : &it->second;
}

Q3HudFigures::Built build(Q3HudFigures& figures, Q3HudArt& art, std::string_view model,
                          std::string_view flat) {
  Q3HudFigures::Built out;
  if (art.files == nullptr) return out;
  content::Q3Model file;
  std::string error;
  if (!content::open_q3_model(*art.files, std::string(model), file, error)) return out;
  ge::morph::SkinFile skin;
  if (const std::string name = head_skin_file(model, flat); !name.empty()) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> text = content::find_file(*art.files, name, store);
    skin = ge::morph::read_skin_file({reinterpret_cast<const char*>(text.data()), text.size()});
  }
  out.mesh = q3_figure_mesh(file.levels[0], skin.pairs.empty() ? nullptr : &skin,
                            [&](std::string_view m) { return material_picture(figures, art, m); });
  out.box = q3_figure_box(out.mesh);
  return out;
}

}  // namespace

ge::overview::Mesh q3_figure_mesh(const ge::morph::Model& model, const ge::morph::SkinFile* skin,
                                  const Q3FigurePicture& picture) {
  ge::overview::Mesh out;
  if (model.frames.empty()) return out;
  const std::vector<float>& at = model.frames[0].positions;
  // The pictures first: each one once, one under another.
  struct Sheet {
    const ge::ui::Image* image;
    int top;
  };
  std::vector<Sheet> sheets;
  std::vector<int> sheet_of(model.surfaces.size(), -1);
  for (size_t s = 0; s < model.surfaces.size(); ++s) {
    const ge::ui::Image* image = picture(ge::morph::surface_material(model.surfaces[s], skin, 0));
    if (image == nullptr || image->empty()) continue;
    const auto same = std::find_if(sheets.begin(), sheets.end(),
                                   [&](const Sheet& sheet) { return sheet.image == image; });
    if (same == sheets.end()) {
      sheets.push_back({image, out.th});
      out.tw = std::max(out.tw, image->width);
      out.th += image->height;
      sheet_of[s] = static_cast<int>(sheets.size()) - 1;
    } else {
      sheet_of[s] = static_cast<int>(same - sheets.begin());
    }
  }
  if (sheets.empty()) return out;
  out.tex.assign(static_cast<size_t>(out.tw) * static_cast<size_t>(out.th) * 4, 0);
  for (const Sheet& sheet : sheets)
    for (int y = 0; y < sheet.image->height; ++y)
      std::copy_n(&sheet.image->rgba[static_cast<size_t>(y) * sheet.image->width * 4],
                  static_cast<size_t>(sheet.image->width) * 4,
                  &out.tex[static_cast<size_t>(sheet.top + y) * out.tw * 4]);
  for (size_t s = 0; s < model.surfaces.size(); ++s) {
    if (sheet_of[s] < 0) continue;
    const ge::morph::Surface& surface = model.surfaces[s];
    const Sheet& sheet = sheets[static_cast<size_t>(sheet_of[s])];
    const auto w = static_cast<float>(sheet.image->width);
    const auto h = static_cast<float>(sheet.image->height);
    const auto base = static_cast<uint32_t>(out.pos.size() / 3);
    for (size_t v = surface.first_vertex; v < size_t{surface.first_vertex} + surface.vertex_count;
         ++v) {
      out.pos.insert(out.pos.end(), {at[v * 3], at[v * 3 + 1], at[v * 3 + 2]});
      out.st.insert(out.st.end(),
                    {model.st[v * 2] * w, static_cast<float>(sheet.top) + model.st[v * 2 + 1] * h});
      out.rect.insert(out.rect.end(), {0, static_cast<float>(sheet.top), w, h});
    }
    for (uint32_t i = surface.first_index; i < surface.first_index + surface.index_count; ++i)
      out.idx.push_back(model.indices[i] - surface.first_vertex + base);
  }
  return out;
}

Q3FigureBox q3_figure_box(const ge::overview::Mesh& mesh) {
  Q3FigureBox box;
  for (size_t v = 0; v + 2 < mesh.pos.size(); v += 3)
    for (size_t axis = 0; axis < 3; ++axis) {
      const float p = mesh.pos[v + axis];
      box.lo[axis] = v == 0 ? p : std::min(box.lo[axis], p);
      box.hi[axis] = v == 0 ? p : std::max(box.hi[axis], p);
    }
  return box;
}

double q3_figure_view(const ge::overview::Mesh& mesh, const Q3FigureBox& box,
                      const hud::Q3HudOp& op, bool head, int size, std::vector<float>& seen) {
  // Where the model's origin stands from the eye: ahead, to the left, up.
  float ahead = op.away, left = 0, up = op.lift;
  if (ahead <= 0) {
    const float tall = box.hi[2] - box.lo[2];
    ahead = (head ? kHeadFills : kOtherFills) * tall / kQ3FigureHalfTan;
    left = 0.5F * (box.lo[1] + box.hi[1]);
    up = -0.5F * (box.lo[2] + box.hi[2]);
  }
  ahead = std::max(ahead, 1.0F);
  const sh::ViewAxes turn = sh::angle_vectors({op.pitch, op.yaw, 0});
  seen.resize(mesh.pos.size());
  for (size_t v = 0; v + 2 < mesh.pos.size(); v += 3) {
    // The point turned with the model (its axes: forward, left, up), then set before the eye.
    const float x = mesh.pos[v], y = mesh.pos[v + 1], z = mesh.pos[v + 2];
    const float depth = ahead + x * turn.forward.x - y * turn.right.x + z * turn.up.x;
    const float side = left + x * turn.forward.y - y * turn.right.y + z * turn.up.y;
    const float high = up + x * turn.forward.z - y * turn.right.z + z * turn.up.z;
    if (depth < 1) {
      seen[v] = kFar, seen[v + 1] = kFar, seen[v + 2] = kFar;
      continue;
    }
    // The eye's own narrowing with distance, worked into the point: the drawer is flat.
    const float near = ahead / depth;
    seen[v] = -side * near, seen[v + 1] = depth, seen[v + 2] = high * near;
  }
  return static_cast<double>(size) / (2.0 * static_cast<double>(ahead * kQ3FigureHalfTan));
}

const Q3HudFigures::Built* q3_figure_built(Q3HudFigures& figures, Q3HudArt& art,
                                           std::string_view model, std::string_view flat) {
  std::string key(model);
  if (is_head(model)) key += '|', key += flat;
  auto it = figures.built.find(key);
  if (it == figures.built.end())
    it = figures.built.emplace(key, build(figures, art, model, flat)).first;
  return it->second.mesh.idx.empty() ? nullptr : &it->second;
}

const menu::Q3Banner* q3_figure_glow(Q3HudFigures& figures, Q3HudArt& art, std::string_view model) {
  auto it = figures.glows.find(model);
  if (it == figures.glows.end()) {
    menu::Q3Banner glow;
    content::Q3Model file;
    std::string error;
    if (art.files != nullptr && art.materials != nullptr &&
        content::open_q3_model(*art.files, std::string(model), file, error) &&
        !file.levels.empty()) {
      glow = menu::q3_banner_of(
          file.levels[0],
          [&](std::string_view name) -> const ge::brush::Material* {
            const ge::brush::Material* m = art.materials->find(name);
            return m != nullptr && !m->file.empty() && m->fault.empty() ? m : nullptr;
          },
          [&](std::string_view path) -> std::optional<ge::ui::Image> {
            auto opened = content::open_picture(*art.files, path);
            if (!opened) return std::nullopt;
            ge::ui::Image img;
            img.width = opened->width, img.height = opened->height;
            img.rgba = std::move(opened->rgba);
            return img;
          },
          true);
    }
    it = figures.glows.emplace(std::string(model), std::move(glow)).first;
  }
  return it->second.ready() ? &it->second : nullptr;
}

bool q3_figure_bounds(Q3HudFigures& figures, Q3HudArt& art, std::string_view model,
                      ge::shooter::Vec3f& lo, ge::shooter::Vec3f& hi) {
  // A head has pictures only with a skin: its box is the same in every one.
  std::string flat;
  if (is_head(model))
    flat = std::string(model.substr(0, model.size() - std::string_view("head.md3").size())) +
           "icon_default";
  const Q3HudFigures::Built* built = q3_figure_built(figures, art, model, flat);
  if (built == nullptr) return false;
  lo = {built->box.lo[0], built->box.lo[1], built->box.lo[2]};
  hi = {built->box.hi[0], built->box.hi[1], built->box.hi[2]};
  return true;
}

const ge::ui::Image* q3_hud_figure(Q3HudFigures& figures, Q3HudArt& art, const hud::Q3HudOp& op,
                                   int place, int size) {
  if (op.name.empty() || place < 0 || size <= 0) return nullptr;
  std::string key(op.name);
  if (is_head(op.name)) key += '|', key += op.fallback;
  const Q3HudFigures::Built* found = q3_figure_built(figures, art, op.name, op.fallback);
  if (found == nullptr) return nullptr;
  const Q3HudFigures::Built& built = *found;
  while (figures.shown.size() <= static_cast<size_t>(place)) figures.shown.emplace_back();
  Q3HudFigures::Shown& shown = figures.shown[static_cast<size_t>(place)];
  if (shown.key == key && shown.size == size && shown.yaw == op.yaw && shown.pitch == op.pitch &&
      shown.away == op.away && shown.lift == op.lift) {
    return &shown.image;
  }
  ge::overview::Mesh seen;
  seen.st = built.mesh.st, seen.rect = built.mesh.rect, seen.idx = built.mesh.idx;
  seen.tex = built.mesh.tex, seen.tw = built.mesh.tw, seen.th = built.mesh.th;
  ge::overview::TurnView view;
  view.bright = kBright;
  view.width = size, view.height = size;
  view.elevation_deg = 0;
  view.px_per_unit = q3_figure_view(built.mesh, built.box, op, is_head(op.name), size, seen.pos);
  const uint64_t revision = shown.image.revision + 1;  // a GPU copy is uploaded again
  shown.image = ge::overview::draw_turned(seen, view);
  shown.image.revision = revision;
  shown.key = std::move(key);
  shown.size = size;
  shown.yaw = op.yaw, shown.pitch = op.pitch, shown.away = op.away, shown.lift = op.lift;
  ++figures.drawn;
  return &shown.image;
}

}  // namespace shooters_edge::client
