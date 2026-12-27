// ge:summary Quake III Arena's HUD figures: the models read, the pose before the eye, the cache
// ge:keywords q3 hud figure q3_hud_figure q3_figure_built q3_figure_pose turned-model cpu-raster
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_figures_test.cpp
#include "shooters_edge/q3/client/q3_hud_figures.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "morph/skin_file.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/own_icons.hpp"
#include "shooters_edge/q3/defs/q3_figure_files.hpp"

namespace shooters_edge::client {

namespace {

namespace sh = ge::shooter;
namespace content = ge::classic::content;

constexpr std::string_view kPlayers = "models/players/";
constexpr float kHeadFills = 0.7F, kOtherFills = 0.5F;
// The light where there is no world, in parts of a texel's own colour: 150 all round and 32 more
// that everything gets, and 150 from the sun, against a full light of 255.
constexpr float kAmbient = 182.0F / 255.0F, kSun = 150.0F / 255.0F;
constexpr float kFar = 1.0e6F;  // where a point of a mesh behind the eye is put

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

// The file `path` of the packs, enhanced where the player's cache has it: a figure's coordinates
// are shares of its picture, so a finer one wraps it the same.
std::optional<ge::ui::Image> picture_file(Q3HudArt& art, std::string_view path) {
  bool own = false;  // the player's: the cache holds the game's
  auto opened = content::open_picture(*art.files, path, nullptr, nullptr, &own);
  if (!opened) return std::nullopt;
  ge::assets::Image big;
  if (!own && !art.cache.empty() &&
      ge::classic::cached_skin(art.cache, path, opened->width, opened->height, &big) > 0)
    *opened = std::move(big);
  ge::ui::Image image;
  image.width = opened->width, image.height = opened->height;
  image.rgba = std::move(opened->rgba);
  return image;
}

Q3HudFigures::Built build(Q3HudArt& art, std::string_view model, std::string_view flat) {
  Q3HudFigures::Built out;
  if (art.files == nullptr) return out;
  if (art.own_things) {
    // By the model shown where a row names it (the bar's ammunition, whose flat picture is its
    // gun's), else by the flat picture.
    std::string_view ours = ge::classic::own_icon_of("q3", model);
    if (ours.empty()) ours = ge::classic::own_icon_of("q3", flat);
    if (!ours.empty()) {
      out.mesh = ge::classic::own_icon_mesh(ours, true);
      out.box = q3_figure_box(out.mesh.pos, out.mesh.idx);
      if (!out.mesh.idx.empty()) return out;
    }
  }
  content::Q3Model file;
  std::string error;
  if (!content::open_q3_model(*art.files, std::string(model), file, error) || file.levels.empty())
    return out;
  ge::morph::SkinFile skin;
  if (const std::string name = head_skin_file(model, flat); !name.empty()) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> text = content::find_file(*art.files, name, store);
    skin = ge::morph::read_skin_file({reinterpret_cast<const char*>(text.data()), text.size()});
  }
  out.model = menu::q3_banner_of(
      file.levels[0],
      [&](std::string_view name) -> const ge::brush::Material* {
        const ge::brush::Material* m =
            art.materials != nullptr ? art.materials->find(name) : nullptr;
        return m != nullptr && !m->file.empty() && m->fault.empty() ? m : nullptr;
      },
      [&](std::string_view path) { return picture_file(art, path); }, false,
      skin.pairs.empty() ? nullptr : &skin);
  // Its box is that of what covers: light over it reaches past the thing itself.
  std::vector<uint32_t> covering;
  for (const menu::Q3BannerPart& part : out.model.parts)
    if (part.covers())
      covering.insert(covering.end(), out.model.idx.begin() + part.first,
                      out.model.idx.begin() + part.first + part.count);
  out.box = q3_figure_box(out.model.pos, covering.empty() ? out.model.idx : covering);
  return out;
}

// `mesh` at `pose`, lit: the flat drawer shown its points as the eye sees them, each keeping its
// size at the thing's own distance, so its shape (and so its shading) is true.
ge::ui::Image draw_mesh(ge::overview::Mesh mesh, const menu::Q3BannerPose& pose, int width,
                        int height) {
  const double ahead = std::max(1.0, pose.origin[0]);
  // The drawer has one scale: heights are brought to the width's.
  const double squeeze = (pose.reach_w * height) / (pose.reach_h * width);
  for (size_t v = 0; v + 2 < mesh.pos.size(); v += 3) {
    double e[3];
    for (size_t k = 0; k < 3; ++k) {
      e[k] = pose.origin[k];
      for (size_t i = 0; i < 3; ++i) e[k] += static_cast<double>(mesh.pos[v + i]) * pose.axis[i][k];
    }
    const double near = ahead / e[0];
    const bool seen = e[0] >= 1;
    mesh.pos[v] = seen ? static_cast<float>(-e[1] * near) : kFar;
    mesh.pos[v + 1] = seen ? static_cast<float>(e[0]) : kFar;
    mesh.pos[v + 2] = seen ? static_cast<float>(squeeze * e[2] * near) : kFar;
  }
  // The two lights together pass a full one, which the drawer's own stops at: drawn as much
  // darker, and the picture lifted by the same afterwards.
  const float full = pose.ambient + pose.direct;
  ge::overview::TurnView view;
  view.width = width, view.height = height;
  view.elevation_deg = 0;
  view.px_per_unit = 0.5 * width / (pose.reach_w * ahead);
  view.filtered = true, view.supersample = 1;
  view.light = {.ambient = pose.ambient / full,
                .direct = pose.direct / full,
                .to_light = {-pose.to_light[1], pose.to_light[2], -pose.to_light[0]}};
  ge::ui::Image image = ge::overview::draw_turned(mesh, view);
  for (size_t i = 0; i < image.rgba.size(); ++i)
    if (i % 4 != 3)
      image.rgba[i] = static_cast<uint8_t>(
          std::lround(std::min(static_cast<float>(image.rgba[i]) * full, 255.0F)));
  return image;
}

}  // namespace

Q3FigureBox q3_figure_box(std::span<const float> pos, std::span<const uint32_t> idx) {
  Q3FigureBox box;
  bool first = true;
  for (const uint32_t v : idx) {
    if (size_t{v} * 3 + 2 >= pos.size()) continue;
    for (size_t axis = 0; axis < 3; ++axis) {
      const float p = pos[size_t{v} * 3 + axis];
      box.lo[axis] = first ? p : std::min(box.lo[axis], p);
      box.hi[axis] = first ? p : std::max(box.hi[axis], p);
    }
    first = false;
  }
  return box;
}

menu::Q3BannerPose q3_figure_pose(const Q3FigureBox& box, const hud::Q3HudOp& op, bool head) {
  float ahead = op.away, left = 0, up = op.lift;
  if (ahead <= 0) {
    const float tall = box.hi[2] - box.lo[2];
    ahead = (head ? kHeadFills : kOtherFills) * tall / kQ3FigureHalfTan;
    left = 0.5F * (box.lo[1] + box.hi[1]);
    up = -0.5F * (box.lo[2] + box.hi[2]);
  }
  const sh::ViewAxes turn = sh::angle_vectors({op.pitch, op.yaw, 0});
  const sh::Vec3f axes[3] = {turn.forward, {-turn.right.x, -turn.right.y, -turn.right.z}, turn.up};
  menu::Q3BannerPose pose;
  pose.origin[0] = std::max(ahead, 1.0F), pose.origin[1] = left, pose.origin[2] = up;
  for (size_t i = 0; i < 3; ++i)
    pose.axis[i][0] = axes[i].x, pose.axis[i][1] = axes[i].y, pose.axis[i][2] = axes[i].z;
  pose.reach_w = pose.reach_h = kQ3FigureHalfTan;
  return pose;
}

sh::Vec3f q3_figure_sun(const ge::brush::MaterialBook& book,
                        std::span<const ge::brush::Texture> textures) {
  sh::Vec3f to_sun = kQ3NoSun;
  for (const ge::brush::Texture& t : textures) {
    const ge::brush::Material* m = book.find(t.name);
    if (m == nullptr || m->refused() || !m->sun.set) continue;
    // Its heading round the map and its height over the horizon, in degrees.
    const sh::ViewAxes way = sh::angle_vectors({-m->sun.elevation, m->sun.degrees, 0});
    to_sun = way.forward;
  }
  return to_sun;
}

ge::ui::Image q3_draw_figure(const Q3HudFigures::Built& built, menu::Q3BannerPose pose,
                             const sh::Vec3f& to_sun, int width, int height, double seconds) {
  if (width <= 0 || height <= 0 || !(pose.reach_w > 0) || !(pose.reach_h > 0)) return {};
  pose.ambient = kAmbient, pose.direct = kSun;
  pose.to_light[0] = to_sun.x, pose.to_light[1] = to_sun.y, pose.to_light[2] = to_sun.z;
  if (!built.mesh.idx.empty()) return draw_mesh(built.mesh, pose, width, height);
  return menu::draw_q3_banner(built.model, pose, width, height, seconds);
}

const Q3HudFigures::Built* q3_figure_built(Q3HudFigures& figures, Q3HudArt& art,
                                           std::string_view model, std::string_view flat) {
  std::string key(model);
  if (is_head(model)) key += '|', key += flat;
  auto it = figures.built.find(key);
  if (it == figures.built.end()) it = figures.built.emplace(key, build(art, model, flat)).first;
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
      shown.away == op.away && shown.lift == op.lift && shown.to_sun == figures.to_sun &&
      (shown.seconds == art.seconds || !built.model.moves())) {
    return &shown.image;
  }
  const uint64_t revision = shown.image.revision + 1;  // a GPU copy is uploaded again
  shown.image = q3_draw_figure(built, q3_figure_pose(built.box, op, is_head(op.name)),
                               figures.to_sun, size, size, art.seconds);
  shown.image.revision = revision;
  shown.key = std::move(key);
  shown.size = size;
  shown.yaw = op.yaw, shown.pitch = op.pitch, shown.away = op.away, shown.lift = op.lift;
  shown.to_sun = figures.to_sun;
  shown.seconds = art.seconds;
  ++figures.drawn;
  return &shown.image;
}

}  // namespace shooters_edge::client
